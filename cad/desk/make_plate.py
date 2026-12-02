#!/usr/bin/env python3
"""Bambu Studio project (.3mf) from to-print STLs, print settings copied from a template plate (TPL).
Shells (enf=true, or the pebble's scale) get a support-enforcer part over the pebble's two slot top end walls (the middle 6 mm of each); with
SUP: tree(manual) supports from the build plate only, branch angle 10 deg (the trees cannot escape out of the front
opening: the face leans 15 deg), 0.7 xy distance. enf = "file.stl": that enforcer instead (to-print, the parts' frame). Lids are flipped (inner face down).
An optional 7th entry names a seam route (to-print CSV of x,y,z in the STL's frame, optionally + polyline id and strip
half width): the triangles within SEAM_R (or the given half width) of it get a painted seam (Bambu's seam enforcer),
so the slicer starts the outer wall of every loop that touches the strip on that line (with seam = aligned).
Multi-material: the file may be a list of parts [["file.stl", extruder(, "part name")], ...], all normal parts of one object
(meshes in one frame: they must not overlap), each with its own extruder (Bambu: <metadata key="extruder"> in the <part>;
the object's own is the first part's). PLATE_FILAMENTS (optional) grows the template's one filament to a list: every
per-filament array of project_settings.config (BambuStudio's filament options + the "filament_*" project keys, one block per
filament: one value, or one per extruder variant) is repeated per filament, then each filament's settings id, id, colour and
`set` values put in; inherits_group / different_settings_to_system get an empty entry per filament; the flush matrix comes
from the colours (Bambu's colour formula, FlushVolCalc.cpp, nozzle volume as the minimum).
    PLATE_OUT=_N_name.3mf PLATE_OBJECTS='[["name","file.stl",{per-object settings},x,y,enf(,"route.csv")], ...]' \\
        [PLATE_FILAMENTS='[{"settings_id":"Bambu PLA Matte @BBL X1C","filament_id":"GFA01","colour":"#FFFFFF","set":{}}, ...]'] \\
        ~/.venvs/cad/bin/python cad/desk/make_plate.py
"""
import os, sys, uuid, zipfile, json, colorsys, numpy as np, pyvista as pv
from xml.sax.saxutils import escape
TP = os.path.join(os.path.dirname(os.path.abspath(__file__)), "to-print") + "/"
TPL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "to-print", "_7_plate_roly_poly_pebble.3mf")
SUP = {"enable_support": "1", "support_type": "tree(manual)", "support_on_build_plate_only": "1", "enable_overhang_speed": "0,0",
       "tree_support_branch_angle": "10", "support_object_xy_distance": "0.7"}   # 10 deg: trees cannot escape out of the front opening (face leans 15)
NOSUP = {"enable_overhang_speed": "0,0"}
SEAM_R = 0.4                           # half width of the painted seam strip: the seam lands in its middle (seam = aligned)
import os; OUT = os.environ.get("PLATE_OUT", None)

def enforcer(k=1.0):
    """body frame box over the top end walls (plane s 91.55, |x| 2.27..14.98, t 0.01..3.39), kept 0.14 off the inner face;
    k: the pebble's scale (enf = a number: the small AMOLED pebble is the big one x 0.75, slots and all)"""
    bs = [pv.Box(bounds=(sx * 9.0 - 3.0, sx * 9.0 + 3.0, -0.8, 3.25, 90.9, 92.0), level=0).triangulate() for sx in (-1, 1)]
    return pv.merge(bs).scale(k, inplace=False).rotate_x(-15, point=(0, 0, 0))   # the middle 6 of each 8.1 end wall; body -> world

def seam_mask(m, route):
    """triangles of m whose centre is within the half width of a route polyline (each densified to 0.02 mm)"""
    from scipy.spatial import cKDTree
    A = np.loadtxt(TP + route, delimiter=","); C = m.points[m.faces.reshape(-1, 4)[:, 1:]].mean(1); out = np.zeros(len(C), bool)
    if A.shape[1] == 3: A = np.c_[A, np.zeros(len(A)), np.full(len(A), SEAM_R)]
    for pid in np.unique(A[:, 3]):
        R = A[A[:, 3] == pid]; L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(R[:, :3], axis=0), axis=1))]
        t = np.arange(0, L[-1], 0.02); D = np.c_[[np.interp(t, L, R[:, k]) for k in range(3)]].T
        out |= cKDTree(D).query(C)[0] < R[0, 4]
    return out

# BambuStudio src/libslic3r/Preset.cpp s_Preset_filament_options (master, 2026-11-30): per-filament config keys
FILAMENT_OPTIONS = set("""default_filament_colour required_nozzle_HRC filament_diameter volumetric_speed_coefficients filament_type
filament_soluble filament_is_support filament_printable filament_extruder_compatibility filament_scarf_seam_type filament_scarf_height
filament_scarf_gap filament_scarf_length filament_max_volumetric_speed impact_strength_z filament_ramming_volumetric_speed
filament_ramming_volumetric_speed_nc filament_adaptive_volumetric_speed filament_prime_tower_speed_factor_curve filament_flow_ratio
filament_density filament_adhesiveness_category filament_metal_stickiness filament_cost filament_minimal_purge_on_wipe_tower
nozzle_temperature nozzle_temperature_initial_layer cool_plate_temp eng_plate_temp hot_plate_temp textured_plate_temp
cool_plate_temp_initial_layer eng_plate_temp_initial_layer hot_plate_temp_initial_layer textured_plate_temp_initial_layer
supertack_plate_temp_initial_layer supertack_plate_temp effect_plate_temp_initial_layer effect_plate_temp circle_compensation_speed
counter_coef_1 counter_coef_2 counter_coef_3 hole_coef_1 hole_coef_2 hole_coef_3 counter_limit_min counter_limit_max hole_limit_min
hole_limit_max diameter_limit temperature_vitrification reduce_fan_stop_start_freq slow_down_for_layer_cooling
no_slow_down_for_cooling_on_outwalls cooling_slowdown_logic cooling_perimeter_transition_distance fan_min_speed
filament_ramming_travel_time filament_pre_cooling_temperature filament_ramming_travel_time_nc filament_pre_cooling_temperature_nc
fan_max_speed enable_overhang_bridge_fan overhang_fan_speed ironing_fan_speed pre_start_fan_time overhang_fan_threshold
overhang_threshold_participating_cooling close_fan_the_first_x_layers first_x_layer_part_fan_speed close_additional_fan_first_x_layers
close_optional_fan_first_x_layers first_x_layer_fan_speed first_x_layer_optional_fan_speed full_fan_speed_layer
additional_fan_full_speed_layer optional_fan_full_speed_layer fan_cooling_layer_time slow_down_layer_time slow_down_min_speed
filament_start_gcode filament_end_gcode activate_air_filtration during_print_exhaust_fan_speed complete_print_exhaust_fan_speed
filament_retraction_length filament_z_hop filament_z_hop_types filament_retraction_speed filament_deretraction_speed
filament_retract_length_nc filament_retract_length_toolchange filament_retract_restart_extra_toolchange filament_retract_restart_extra
filament_retraction_minimum_travel filament_retract_when_changing_layer filament_wipe filament_retract_before_wipe filament_vendor
compatible_prints compatible_prints_condition compatible_printers compatible_printers_condition inherits filament_wipe_distance
additional_cooling_fan_speed optional_cooling_fan_speed nozzle_temperature_range_low nozzle_temperature_range_high
filament_extruder_variant enable_pressure_advance pressure_advance chamber_temperatures fins_extrude_safe_temp filament_notes
filament_long_retractions_when_cut filament_retraction_distances_when_cut filament_shrink filament_velocity_adaptation_factor
filament_change_length filament_change_length_nc filament_idle_travel_cooling_enabled filament_prime_volume filament_prime_volume_nc
filament_flush_volumetric_speed filament_flush_temp filament_flush_temp_fast long_retractions_when_ec retraction_distances_when_ec
filament_enable_overhang_speed filament_bridge_speed filament_overhang_1_4_speed filament_overhang_2_4_speed filament_overhang_3_4_speed
filament_overhang_4_4_speed filament_overhang_totally_speed override_process_overhang_speed filament_pre_heating_enabled
filament_preheat_temperature_delta filament_cooling_before_tower filament_tower_interface_pre_extrusion_dist
filament_tower_interface_pre_extrusion_length filament_tower_ironing_area filament_tower_interface_purge_volume
filament_tower_interface_print_temp min_temperature_when_ec filament_dev_ams_drying_ams_limitations filament_dev_ams_drying_temperature
filament_dev_ams_drying_time filament_dev_ams_drying_heat_distortion_temperature filament_dev_chamber_drying_bed_temperature
filament_dev_chamber_drying_time filament_dev_drying_softening_temperature filament_dev_drying_cooling_temperature""".split())
MAX_FLUSH = 900                        # Bambu's g_max_flush_volume

def flush_vol(src, dst, vmin):
    """Bambu's colour-based purge volume (FlushVolCalc.cpp calc_flush_vol_rgb + min, capped; no measured data)."""
    a, b = [np.array([int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]) for h in (src, dst)]
    (h1, s1, v1), (h2, s2, v2) = colorsys.rgb_to_hsv(*a), colorsys.rgb_to_hsv(*b)
    h1, h2 = np.radians(h1 * 360), np.radians(h2 * 360)
    dxy = min(1.2, float(np.hypot(np.cos(h1) * s1 * v1 - np.cos(h2) * s2 * v2, np.sin(h1) * s1 * v1 - np.sin(h2) * s2 * v2)))
    lum = lambda c: c[0] * 0.3 + c[1] * 0.59 + c[2] * 0.11
    fl, tl = lum(a), lum(b)
    if tl >= fl:
        lf = (tl - fl) ** 0.7 * 560
    else:
        lf = (fl - tl) * 80
        dxy = min(0.67 * v2 + 0.33 * v1, dxy)
    hf = 230 * dxy
    f = max(np.sqrt(hf * hf + lf * lf - 2 * hf * lf * np.cos(np.radians(120))), 60)
    return min(int(f + vmin), MAX_FLUSH)

def grow_filaments(d, fil):
    """project_settings.config (dict) with the template's one filament grown to len(fil); see the module doc."""
    n, n0 = len(fil), len(d["filament_settings_id"])
    assert n0 == 1, f"template has {n0} filaments"
    per = [k for k, v in d.items() if isinstance(v, list) and (k in FILAMENT_OPTIONS or k.startswith("filament_"))]
    nv = len(d["filament_extruder_variant"])
    for k in per:
        blk = d[k]
        d[k] = blk * n
        for i, f in enumerate(fil):
            if k in f.get("set", {}):
                v = f["set"][k]
                assert len(v) == len(blk), f"{k}: {len(v)} values, the template has {len(blk)} per filament"
                d[k][i * len(blk):(i + 1) * len(blk)] = v
    d["filament_self_index"] = [str(i + 1) for i in range(n) for _ in range(nv)]
    for i, f in enumerate(fil):
        d["filament_settings_id"][i] = f["settings_id"]
        d["filament_ids"][i] = f["filament_id"]
        d["filament_colour"][i] = d["filament_multi_colour"][i] = f["colour"]
    for k in ("inherits_group", "different_settings_to_system"):     # [print, filament..., printer]
        v = d[k]
        assert len(v) == n0 + 2, k
        d[k] = [v[0]] + [v[1]] + [""] * (n - 1) + [v[-1]]
    d["flush_volumes_vector"] = d["flush_volumes_vector"][:2] * n
    vmin = int(float(d["nozzle_volume"][0]))
    d["flush_volumes_matrix"] = [str(0 if i == j else flush_vol(fil[i]["colour"], fil[j]["colour"], vmin)) for i in range(n) for j in range(n)]
    print("filaments", n, "per-filament keys grown", len(per), "flush matrix", d["flush_volumes_matrix"])
    return d

def obj_xml(parts):
    body = []
    for pid, m, c, seam in parts:
        p = m.points - c; f = m.faces.reshape(-1, 4)[:, 1:]; sm = seam if seam is not None else np.zeros(len(f), bool)
        v = "\n".join(f'     <vertex x="{a:.5f}" y="{b:.5f}" z="{z:.5f}"/>' for a, b, z in p)
        t = "\n".join(f'     <triangle v1="{a}" v2="{b}" v3="{z}"' + (' paint_seam="4"/>' if k else '/>') for (a, b, z), k in zip(f, sm))
        body.append(f'  <object id="{pid}" p:UUID="{uuid.uuid4()}" type="model">\n   <mesh>\n    <vertices>\n{v}\n    </vertices>\n'
                    f'    <triangles>\n{t}\n    </triangles>\n   </mesh>\n  </object>')
    return ('<?xml version="1.0" encoding="UTF-8"?>\n<model unit="millimeter" xml:lang="en-US" '
            'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02" xmlns:BambuStudio="http://schemas.bambulab.com/package/2021" '
            'xmlns:p="http://schemas.microsoft.com/3dmanufacturing/production/2015/06" requiredextensions="p">\n'
            ' <metadata name="BambuStudio:3mfVersion">1</metadata>\n <resources>\n' + "\n".join(body) + '\n </resources>\n <build/>\n</model>\n')

def main():
    global OBJECTS, OUT
    import json; OBJECTS = [tuple(o) for o in json.loads(os.environ["PLATE_OBJECTS"])]; OUT = TP + os.environ["PLATE_OUT"]
    zt = zipfile.ZipFile(TPL); res, build, settings, inst, rels, files = [], [], [], [], [], {}
    nid = 1
    for i, (name, stl, cfg, x, y, enf, *route) in enumerate(OBJECTS):
        specs = [(stl, None, name)] if isinstance(stl, str) else [(p[0], int(p[1]), p[2] if len(p) > 2 else f"{name} {j + 1}") for j, p in enumerate(stl)]
        ms = []
        for f, _, _ in specs:
            m = pv.read(TP + f).triangulate().clean()
            if 'lid' in f: m = m.rotate_x(180, point=(0, 0, 0))   # lids print flipped: inner face down (as the oval lid on plate 3)
            ms.append(m)
        bd = pv.merge(ms).bounds if len(ms) > 1 else ms[0].bounds
        c = np.array([(bd[0] + bd[1]) / 2, (bd[2] + bd[3]) / 2, (bd[4] + bd[5]) / 2]); hz = (bd[5] - bd[4]) / 2
        seam = seam_mask(ms[0], route[0]) if route else None
        parts = []
        for j, m in enumerate(ms):
            parts.append((nid, m, c, seam if j == 0 else None)); nid += 1
        if enf:                                                  # True / a scale: the pebble's slot box; a file name: an
            em = pv.read(TP + enf).triangulate().clean() if isinstance(enf, str) else enforcer(1.0 if enf is True else float(enf))
            parts.append((nid, em, c, None)); nid += 1          # enforcer STL in the frame of the object's parts
        oid = nid; nid += 1; k = i + 1
        files[f"3D/Objects/object_{k}.model"] = obj_xml(parts)
        rels.append(f' <Relationship Target="/3D/Objects/object_{k}.model" Id="rel-{k}" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>')
        comps = "\n".join(f'    <component p:path="/3D/Objects/object_{k}.model" objectid="{pid}" p:UUID="{uuid.uuid4()}" transform="1 0 0 0 1 0 0 0 1 0 0 0"/>' for pid, *_ in parts)
        res.append(f'  <object id="{oid}" p:UUID="{uuid.uuid4()}" type="model">\n   <components>\n{comps}\n   </components>\n  </object>')
        build.append(f'  <item objectid="{oid}" p:UUID="{uuid.uuid4()}" transform="1 0 0 0 1 0 0 0 1 {x} {y} {hz:.5f}" printable="1"/>')
        md = "\n".join(f'    <metadata key="{kk}" value="{escape(vv)}"/>' for kk, vv in cfg.items())
        ps = []
        for j, (pid, pm, *_) in enumerate(parts):
            if j < len(specs):
                sub, pn, src, ex = "normal_part", (name if isinstance(stl, str) else specs[j][2]), specs[j][0], specs[j][1]
            else:
                sub, pn, src, ex = "support_enforcer", "support enforcer: slot top end walls", specs[0][0], None
            ps.append(f'    <part id="{pid}" subtype="{sub}">\n      <metadata key="name" value="{escape(pn)}"/>\n'
                      '      <metadata key="matrix" value="1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"/>\n'
                      f'      <metadata key="source_file" value="{escape(src)}"/>\n      <metadata key="source_object_id" value="0"/>\n'
                      f'      <metadata key="source_volume_id" value="{j}"/>\n' + (f'      <metadata key="extruder" value="{ex}"/>\n' if ex else '') + '    </part>')
        settings.append(f'  <object id="{oid}">\n    <metadata key="name" value="{escape(name)}"/>\n' + (md + "\n" if md else "") +
                        f'    <metadata key="extruder" value="{specs[0][1] or 1}"/>\n    <metadata face_count="{sum(pm.n_cells for _, pm, *_ in parts)}"/>\n' + "\n".join(ps) + '\n  </object>')
        inst.append(f'    <model_instance>\n      <metadata key="object_id" value="{oid}"/>\n      <metadata key="instance_id" value="0"/>\n'
                    f'      <metadata key="identify_id" value="{100 + i}"/>\n    </model_instance>')
        print(name, "parts", len(parts), "height", round(2 * hz, 2), *(("seam triangles", int(seam.sum())) if route else ()))
    head = zt.read("3D/3dmodel.model").decode().split("<resources>")[0]
    files["3D/3dmodel.model"] = (head + "<resources>\n" + "\n".join(res) + "\n </resources>\n" f' <build p:UUID="{uuid.uuid4()}">\n' + "\n".join(build) + "\n </build>\n</model>\n")
    files["3D/_rels/3dmodel.model.rels"] = ('<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">\n' + "\n".join(rels) + "\n</Relationships>\n")
    files["Metadata/model_settings.config"] = ('<?xml version="1.0" encoding="UTF-8"?>\n<config>\n' + "\n".join(settings) +
        '\n  <plate>\n    <metadata key="plater_id" value="1"/>\n    <metadata key="plater_name" value=""/>\n    <metadata key="locked" value="false"/>\n'
        '    <metadata key="filament_map_mode" value="Auto For Flush"/>\n' + "\n".join(inst) + "\n  </plate>\n</config>\n")
    for n in ("[Content_Types].xml", "_rels/.rels", "Metadata/project_settings.config", "Metadata/filament_sequence.json", "Metadata/slice_info.config"):
        files[n] = zt.read(n)
    if os.environ.get("PLATE_FILAMENTS"):
        d = grow_filaments(json.loads(files["Metadata/project_settings.config"]), json.loads(os.environ["PLATE_FILAMENTS"]))
        files["Metadata/project_settings.config"] = json.dumps(d, indent=4) + "\n"
    with zipfile.ZipFile(OUT, "w", zipfile.ZIP_DEFLATED) as z:
        for n, d in files.items(): z.writestr(n, d)
    print(OUT)

main()
