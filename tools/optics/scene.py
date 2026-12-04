"""Reproducible rod/display optical bench. Execute with Blender 4.0+ Python.

World: X across the rod, Y along it, Z towards the viewer. One unit = one metre.
Display emitting plane is Z=0; gap is from cover top to rod flat base.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess
import sys
import time

import bmesh
import bpy
from mathutils import Matrix, Vector
import numpy as np

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
MM = 0.001


def load_config(path):
    path = Path(path).resolve()
    config = json.loads(path.read_text())
    if config["display"]["image_path"]:
        asset = Path(config["display"]["image_path"])
        config["display"]["image_path"] = str((path.parent / asset).resolve())
    validate(config)
    return config


def validate(c):
    template = json.loads((HERE / "configs/rod.json").read_text())

    def structure(value, model, key="config"):
        if isinstance(model, dict):
            if not isinstance(value, dict) or set(value) != set(model):
                raise ValueError(f"{key}: expected keys {sorted(model)}")
            for name in model:
                structure(value[name], model[name], key + "." + name)
        elif isinstance(model, bool):
            if not isinstance(value, bool):
                raise ValueError(f"{key}: expected boolean")
        elif isinstance(model, (int, float)):
            if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value):
                raise ValueError(f"{key}: expected finite number")
            if isinstance(model, int) and not isinstance(value, int):
                raise ValueError(f"{key}: expected integer")
        elif not isinstance(value, str):
            raise ValueError(f"{key}: expected string")
    structure(c, template)
    for group, keys in {
        "rod": ("diameter_mm", "length_mm", "ior"),
        "cover": ("ior",),
        "display": ("width_mm", "height_mm", "emission"),
        "mask": ("opening_mm",),
        "camera": ("ortho_height_mm", "distance_mm"),
        "render": ("width", "height", "samples", "max_bounces", "transmission_bounces"),
    }.items():
        for key in keys:
            if c[group][key] <= 0:
                raise ValueError(f"{group}.{key} must be positive")
    if c["rod"]["gap_mm"] < 0 or c["cover"]["thickness_mm"] < 0:
        raise ValueError("Gap and cover thickness must be nonnegative")
    if c["rod"]["enabled"] and c["rod"]["gap_mm"] == 0:
        raise ValueError("Use a positive air gap; exact rod/substrate contact is outside this phase")
    if c["cover"]["thickness_mm"] and c["rod"]["gap_mm"] <= 0:
        raise ValueError("A cover touching the rod needs explicit shared-medium handling; use a positive air gap")
    if not 0 <= c["rod"]["roughness"] <= 1:
        raise ValueError("Roughness must be in [0, 1]")
    if not 32 <= c["rod"]["arc_segments"] <= 4096:
        raise ValueError("arc_segments must be in [32, 4096]")
    if c["lighting"]["world_strength"] < 0 or c["render"]["glossy_bounces"] < 0 or c["render"]["seed"] < 0:
        raise ValueError("World strength, glossy bounces and seed must be nonnegative")
    for angle in (c["camera"]["across_deg"], c["camera"]["elevation_deg"], c["pose"]["stand_tilt_deg"]):
        if abs(angle) >= 80:
            raise ValueError("This bench supports angles strictly between -80 and 80 degrees")
    if c["display"]["target"] not in ("diagnostic", "ramp", "image"):
        raise ValueError("Target must be diagnostic, ramp or image")
    if c["display"]["target"] == "image" and not Path(c["display"]["image_path"]).is_file():
        raise ValueError("Image target requires an existing image_path")


def material(name, shader):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    m.node_tree.nodes.clear()
    node = m.node_tree.nodes.new(shader)
    out = m.node_tree.nodes.new("ShaderNodeOutputMaterial")
    m.node_tree.links.new(node.outputs[0], out.inputs["Surface"])
    return m, node


def glass(name, ior, roughness=0):
    m, node = material(name, "ShaderNodeBsdfGlass")
    node.inputs["IOR"].default_value = ior
    node.inputs["Roughness"].default_value = roughness
    node.inputs["Color"].default_value = (1, 1, 1, 1)
    return m


def mesh_object(name, vertices, faces, mat, parent=None):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat)
    obj.parent = parent
    return obj


def rod_mesh(c, parent):
    r = c["rod"]["diameter_mm"] * MM / 2
    length = c["rod"]["length_mm"] * MM
    bottom = (c["rod"]["gap_mm"] + c["cover"]["thickness_mm"]) * MM
    segments = c["rod"]["arc_segments"]
    angles = np.linspace(0, math.pi, segments + 1)
    n = len(angles)
    vertices = [(r * math.cos(a), y, bottom + r * math.sin(a))
                for y in (-length / 2, length / 2) for a in angles]
    faces = [(i, i + n, (i + 1) % n + n, (i + 1) % n) for i in range(n)]
    faces.extend([tuple(range(n)), tuple(reversed(range(n, 2 * n)))])
    obj = mesh_object("PMMA half-round", vertices, faces,
                      glass("PMMA", c["rod"]["ior"], c["rod"]["roughness"]), parent)
    # Explicit radial shading normals preserve the circular optical surface and
    # keep the flat base and end caps sharp; no averaged normals at those seams.
    obj.data.use_auto_smooth = True
    normals = []
    for face in obj.data.polygons:
        face.use_smooth = face.index < segments
        for loop_index in face.loop_indices:
            if face.use_smooth:
                a = angles[obj.data.loops[loop_index].vertex_index % n]
                normals.append((math.cos(a), 0, math.sin(a)))
            else:
                normals.append(tuple(face.normal))
    obj.data.normals_split_custom_set(normals)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    manifold = all(edge.is_manifold for edge in bm.edges)
    volume = bm.calc_volume(signed=True)
    bm.free()
    if not manifold or volume <= 0:
        raise RuntimeError("Rod must be closed with outward normals")
    expected = math.pi * r * r * length / 2
    return {"manifold": manifold, "volume_mm3": volume / MM**3,
            "ideal_volume_mm3": expected / MM**3,
            "relative_volume_error": abs(volume / expected - 1)}


DIGITS = {
    "0": ["111", "101", "101", "101", "111"],
    "1": ["010", "110", "010", "010", "111"],
    "2": ["111", "001", "111", "100", "111"],
    "3": ["111", "001", "111", "001", "111"],
    "4": ["101", "101", "111", "001", "001"],
    "5": ["111", "100", "111", "001", "111"],
    "6": ["111", "100", "111", "101", "111"],
    "7": ["111", "001", "010", "010", "010"],
    "8": ["111", "101", "111", "101", "111"],
    "9": ["111", "101", "111", "001", "111"],
}


def diagnostic_image(width_mm, height_mm):
    # Linear-light texture, 100 texels/mm. Pixels are ordered bottom to top for bpy.
    w, h = round(width_mm * 100), round(height_mm * 100)
    x = (np.arange(w) + .5) / w * width_mm - width_mm / 2
    y = (np.arange(h) + .5) / h * height_mm - height_mm / 2
    xx, yy = np.meshgrid(x, y)
    pixels = np.ones((h, w, 4), dtype=np.float32)
    pixels[:, :, :3] = (0.025, 0.04, 0.055)
    grid = (np.abs(xx - np.round(xx)) < .025) | (np.abs(yy - np.round(yy)) < .025)
    pixels[grid, :3] = (0.18, 0.22, 0.26)
    # 1 mm squares above centre, fine 0.25 mm stripes below centre.
    checker = ((np.floor(xx) + np.floor(yy)).astype(int) % 2).astype(bool)
    upper = yy > 12
    pixels[upper & checker, :3] = (0.65, 0.65, 0.65)
    pixels[upper & ~checker, :3] = (0.015, 0.015, 0.015)
    bottom = yy < -13
    stripes = (np.floor(xx / .25).astype(int) % 2).astype(bool)
    pixels[bottom & stripes, :3] = (0.45, 0.65, 0.55)
    pixels[bottom & ~stripes, :3] = (0.015, 0.02, 0.02)
    # Narrow coloured reference lines expose image stretching/folding (not dispersion).
    for position, colour in [(-2, (0.9, .18, .04)), (0, (.05, .6, .9)), (2, (.7, .8, .12))]:
        select = (np.abs(xx - position) < .035) & (np.abs(yy) < 12)
        pixels[select, :3] = colour
    for text, centre_y in [("12", 8), ("34", 2), ("56", -4), ("78", -10)]:
        pitch = .6
        start = -7 * pitch / 2
        for digit_index, digit in enumerate(text):
            for row, pattern in enumerate(DIGITS[digit]):
                for col, bit in enumerate(pattern):
                    if bit == "1":
                        left = start + (digit_index * 4 + col) * pitch
                        top = centre_y + 2.5 * pitch - row * pitch
                        select = (xx >= left) & (xx < left + pitch * .86) & (yy <= top) & (yy > top - pitch * .86)
                        pixels[select, :3] = (.88, .8, .61)
    image = bpy.data.images.new("Diagnostic target (linear)", width=w, height=h, alpha=True, float_buffer=True)
    image.colorspace_settings.name = "Non-Color"
    image.pixels.foreach_set(pixels.ravel())
    image.pack()
    return image


def display(c, parent):
    w, h = c["display"]["width_mm"] * MM, c["display"]["height_mm"] * MM
    m, emission = material("Display emission", "ShaderNodeEmission")
    emission.inputs["Strength"].default_value = c["display"]["emission"]
    nodes, links = m.node_tree.nodes, m.node_tree.links
    uv = nodes.new("ShaderNodeTexCoord")
    target = c["display"]["target"]
    if target == "ramp":
        separate = nodes.new("ShaderNodeSeparateXYZ")
        combine = nodes.new("ShaderNodeCombineXYZ")
        combine.inputs["Y"].default_value = .5
        links.new(uv.outputs["UV"], separate.inputs["Vector"])
        links.new(separate.outputs["X"], combine.inputs["X"])
        links.new(combine.outputs[0], emission.inputs["Color"])
    else:
        texture = nodes.new("ShaderNodeTexImage")
        texture.interpolation = "Linear"
        texture.extension = "CLIP"
        if target == "image":
            texture.image = bpy.data.images.load(c["display"]["image_path"], check_existing=False)
            texture.image.pack()
        else:
            texture.image = diagnostic_image(c["display"]["width_mm"], c["display"]["height_mm"])
        links.new(uv.outputs["UV"], texture.inputs["Vector"])
        links.new(texture.outputs["Color"], emission.inputs["Color"])
    thickness = c["cover"]["thickness_mm"]
    if thickness:
        # The cover's bottom face IS the emitting substrate: one boundary, not
        # a coincident display mesh and dielectric exit face. Light terminates here.
        obj = box("Cover with emitting substrate", (0, 0, thickness/2),
                  (c["display"]["width_mm"], c["display"]["height_mm"], thickness),
                  glass("Cover glass", c["cover"]["ior"]), parent)
        obj.data.materials.append(m)
        layer = obj.data.uv_layers.new()
        layer.active_render = True
        for face in obj.data.polygons:
            if face.normal.z < -.5:
                face.material_index = 1
            for index in face.loop_indices:
                vertex = obj.data.vertices[obj.data.loops[index].vertex_index].co
                layer.data[index].uv = (vertex.x / w + .5, vertex.y / h + .5)
        return
    obj = mesh_object("Emitting plane", [(-w/2, -h/2, 0), (w/2, -h/2, 0), (w/2, h/2, 0), (-w/2, h/2, 0)],
                      [(0, 1, 2, 3)], m, parent)
    layer = obj.data.uv_layers.new()
    layer.active_render = True
    for loop, coord in zip(layer.data, [(0, 0), (1, 0), (1, 1), (0, 1)]):
        loop.uv = coord


def box(name, centre, size, mat, parent=None):
    bpy.ops.mesh.primitive_cube_add(size=1, location=tuple(v * MM for v in centre))
    obj = bpy.context.object
    obj.name = name
    obj.dimensions = tuple(v * MM for v in size)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.data.materials.append(mat)
    obj.parent = parent
    return obj


def point_at(obj, target=(0, 0, 0)):
    forward = (Vector(target) - obj.location).normalized()
    # Keep world +Y (the tube axis) upright. to_track_quat's automatic up
    # convention rolls side views when the optical axis approaches world Z.
    right = forward.cross(Vector((0, 1, 0))).normalized()
    up = right.cross(forward).normalized()
    obj.rotation_euler = Matrix((right, up, -forward)).transposed().to_euler()


def build(c):
    validate(c)
    if not (4, 0, 0) <= bpy.app.version < (4, 1, 0):
        raise RuntimeError("This first bench targets Blender 4.0.x; port and validate before using another API")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    assembly = bpy.data.objects.new("Assembly (rotate to tilt)", None)
    bpy.context.collection.objects.link(assembly)
    assembly.rotation_euler.x = math.radians(c["pose"]["stand_tilt_deg"])
    display(c, assembly)
    mesh_report = rod_mesh(c, assembly) if c["rod"]["enabled"] else None
    thickness = c["cover"]["thickness_mm"]
    if c["mask"]["enabled"]:
        matte, diffuse = material("Matte mask", "ShaderNodeBsdfDiffuse")
        diffuse.inputs["Color"].default_value = (.008, .008, .008, 1)
        opening = c["mask"]["opening_mm"]
        for sign in (-1, 1):
            box("Side mask", (sign*(opening/2 + 3), 0, thickness + .05),
                (6, c["display"]["height_mm"], .1), matte, assembly)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 1
    scene.unit_settings.length_unit = "MILLIMETERS"
    world = bpy.data.worlds.new("Controlled neutral environment")
    world.use_nodes = True
    world.node_tree.nodes.get("Background").inputs["Color"].default_value = (.16, .19, .23, 1)
    world.node_tree.nodes.get("Background").inputs["Strength"].default_value = c["lighting"]["world_strength"]
    scene.world = world
    if c["lighting"]["studio"]:
        for name, position, power, size, length in [
            ("Left softbox", (-30, 0, 35), .002, .008, .06),
            ("Right softbox", (25, 12, 45), .001, .005, .04),
        ]:
            lamp = bpy.data.lights.new(name, "AREA")
            lamp.energy, lamp.shape, lamp.size, lamp.size_y = power, "RECTANGLE", size, length
            obj = bpy.data.objects.new(name, lamp)
            bpy.context.collection.objects.link(obj)
            obj.location = Vector(position) * MM
            point_at(obj)
    camera = bpy.data.cameras.new("Orthographic inspection camera")
    camera.type = 'ORTHO'
    camera.sensor_fit = 'VERTICAL'
    camera.ortho_scale = c["camera"]["ortho_height_mm"] * MM
    camera.clip_start, camera.clip_end = .00001, 10
    obj = bpy.data.objects.new("Camera", camera)
    bpy.context.collection.objects.link(obj)
    across, elevation = (math.radians(c["camera"][k]) for k in ("across_deg", "elevation_deg"))
    obj.location = Vector((math.sin(across)*math.cos(elevation), math.sin(elevation),
                           math.cos(across)*math.cos(elevation))) * (c["camera"]["distance_mm"] * MM)
    point_at(obj)
    scene.camera = obj
    scene.render.engine = 'CYCLES'
    scene.cycles.device = 'CPU'
    for key in ("samples", "seed", "max_bounces", "transmission_bounces", "glossy_bounces"):
        setattr(scene.cycles, key, c["render"][key])
    scene.cycles.use_denoising = c["render"]["denoise"]
    scene.cycles.use_adaptive_sampling = False
    scene.cycles.use_light_tree = True
    scene.render.resolution_x, scene.render.resolution_y = c["render"]["width"], c["render"]["height"]
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = False
    scene.render.image_settings.color_mode = 'RGBA'
    scene.view_settings.view_transform = 'Standard'
    scene.view_settings.look = 'None'
    scene.view_settings.exposure = c["render"]["exposure"]
    scene.view_settings.gamma = 1
    scene.render.use_file_extension = True
    # Prefer the camera view when the .blend is opened interactively.
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type == 'VIEW_3D':
                area.spaces.active.region_3d.view_perspective = 'CAMERA'
    return mesh_report


def render(c, output, save_blend=True):
    output = Path(output).resolve()
    output.mkdir(parents=True, exist_ok=True)
    started = time.monotonic()
    mesh_report = build(c)
    scene = bpy.context.scene
    scene.render.image_settings.file_format = 'PNG'
    scene.render.image_settings.color_depth = '8'
    scene.render.filepath = str(output / "render.png")
    if save_blend:
        bpy.ops.wm.save_as_mainfile(filepath=str(output / "scene.blend"))
    bpy.ops.render.render(write_still=True)
    scene.render.image_settings.file_format = 'OPEN_EXR'
    scene.render.image_settings.color_depth = '32'
    scene.render.image_settings.exr_codec = 'ZIP'
    bpy.data.images['Render Result'].save_render(str(output / "render.exr"), scene=scene)
    raw = bpy.data.images.load(str(output / "render.exr"), check_existing=False)
    pixels = np.empty(len(raw.pixels), dtype=np.float32)
    raw.pixels.foreach_get(pixels)
    pixels = pixels.reshape(c["render"]["height"], c["render"]["width"], 4)
    bpy.data.images.remove(raw)
    if not np.isfinite(pixels).all() or pixels[:, :, :3].max() <= 0:
        raise RuntimeError("Render must contain finite, nonblack radiance")
    revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=REPO, text=True).strip()
    dirty = bool(subprocess.check_output(['git', 'status', '--porcelain'], cwd=REPO, text=True).strip())
    frame = scene.camera.data.view_frame(scene=scene)
    metadata = {"config": c, "blender": bpy.app.version_string, "device": 'CPU',
                "camera_frame_mm": {"left": min(v.x for v in frame)/MM,
                                    "right": max(v.x for v in frame)/MM,
                                    "bottom": min(v.y for v in frame)/MM,
                                    "top": max(v.y for v in frame)/MM},
                "colour_transform": "Standard / None / gamma 1; EXR is scene-linear",
                "source_revision": revision, "source_dirty": dirty,
                "scene_script_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                "mesh": mesh_report, "elapsed_seconds": time.monotonic() - started}
    if c['display']['target'] == 'image':
        metadata['image_sha256'] = hashlib.sha256(Path(c['display']['image_path']).read_bytes()).hexdigest()
    (output / "run.json").write_text(json.dumps(metadata, indent=2) + '\n')
    (output / "config.json").write_text(json.dumps(c, indent=2) + '\n')
    print(f"OPTICS_RENDER {output} ({metadata['elapsed_seconds']:.2f}s)", flush=True)
    return pixels, metadata


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--config', required=True)
    parser.add_argument('--out', required=True)
    args = parser.parse_args(sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else [])
    render(load_config(args.config), args.out)


if __name__ == '__main__':
    main()
