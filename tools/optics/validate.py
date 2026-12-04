"""Image-based optical checks, executed by Blender; actual Cycles rays are measured.

blender -b -t 4 --python-exit-code 1 --python tools/optics/validate.py
"""
from copy import deepcopy
import importlib.util
import json
from pathlib import Path
import sys

import numpy as np
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import scene

spec = importlib.util.spec_from_file_location('reference_optics', scene.REPO / 'docs/physical-tube-model.py')
reference = importlib.util.module_from_spec(spec)
spec.loader.exec_module(reference)


def run():
    output = HERE / 'out/validation'
    c = scene.load_config(HERE / 'configs/rod.json')
    c['display']['target'] = 'ramp'
    c['lighting'] = {'studio': False, 'world_strength': 0.0}
    c['render'].update(width=512, height=64, samples=64, glossy_bounces=0)
    c['camera']['ortho_height_mm'] = .25
    records = []

    # Keep the tube's world-Y direction upright while moving the camera. This
    # catches unintended 90/180-degree roll that a normal-view test cannot see.
    for across, elevation in [(15, 0), (30, 0), (0, 25), (-30, 25)]:
        pose = deepcopy(c)
        pose['camera'].update(across_deg=across, elevation_deg=elevation)
        scene.build(pose)
        camera = bpy.context.scene.camera
        basis = camera.rotation_euler.to_matrix()
        forward = basis @ Vector((0, 0, -1))
        expected_up = Vector((0, 1, 0))
        expected_up = (expected_up - forward * expected_up.dot(forward)).normalized()
        if (basis @ Vector((0, 1, 0))).dot(expected_up) < .99999:
            raise AssertionError(f'Unexpected camera roll at {across}, {elevation}')
    records.append({'case': 'camera-up', 'poses_checked': 4, 'passed': True})

    def measure(name, config):
        pixels, meta = scene.render(config, output / name, save_blend=False)
        profile = pixels[16:48, :, :3].mean(axis=0)
        if np.any(profile[:, 1] <= 0):
            raise AssertionError('Green reference channel must remain positive')
        # R = normalized source X; G = constant 0.5. Fresnel attenuation cancels
        # in R/G, allowing a ray's sampled display position to be recovered.
        recovered = (profile[:, 0] / profile[:, 1] * .5 - .5) * config['display']['width_mm']
        frame = meta['camera_frame_mm']
        x = np.linspace(frame['left'], frame['right'], config['render']['width'], endpoint=False)
        x += (frame['right'] - frame['left']) / (2 * len(x))
        region = np.abs(x) < .3
        fit = np.polyfit(x[region], recovered[region], 1)
        magnification = 1 / fit[0]
        return pixels, meta, x, recovered, magnification

    bare = deepcopy(c)
    bare['rod']['enabled'] = False
    bare_pixels, _, x, bare_source, bare_m = measure('bare', bare)
    if abs(bare_m - 1) > .005:
        raise AssertionError(f'Bare display magnification {bare_m}')
    records.append({'case': 'bare', 'measured_magnification': float(bare_m), 'expected': 1.0})

    identity = deepcopy(c)
    identity['rod']['ior'] = 1.0
    _, _, _, identity_source, identity_m = measure('index-one', identity)
    identity_error = float(np.max(np.abs(identity_source - bare_source)))
    if identity_error > .0001:
        raise AssertionError(f'IOR=1 changes recovered coordinates by {identity_error} mm')
    records.append({'case': 'index-one', 'measured_magnification': float(identity_m),
                    'max_source_error_mm': identity_error})

    base_pixels = None
    for diameter, gap, cover in [(8, .05, 0), (8, .5, 0), (8, 1, 0), (6, .5, 0), (8, .5, .7)]:
        case = deepcopy(c)
        case['rod'].update(diameter_mm=diameter, gap_mm=gap)
        case['cover']['thickness_mm'] = cover
        name = f'rod-{diameter}-gap-{gap}-cover-{cover}'
        pixels, meta, x, recovered, measured = measure(name, case)
        effective_gap = gap + cover / case['cover']['ior']
        predicted = reference.central_magnification(diameter / 2, effective_gap, case['rod']['ior'])
        error = abs(measured / predicted - 1)
        if error > .003:
            raise AssertionError(f'{name}: measured {measured}, expected {predicted}, relative error {error}')
        row = {'case': name, 'measured_magnification': float(measured),
               'expected': predicted, 'relative_error': float(error), 'mesh': meta['mesh']}
        if cover == 0:
            expected_source = np.array([reference.source(float(v), diameter/2, gap, case['rod']['ior']) for v in x])
            # Compare well away from cap/edge effects and numerical sample boundaries.
            region = np.abs(x) < .8
            source_error = float(np.max(np.abs(recovered[region] - expected_source[region])))
            row['max_source_error_mm'] = source_error
            if source_error > .001:
                raise AssertionError(f'{name}: exact Snell coordinate mismatch {source_error} mm')
        records.append(row)
        if (diameter, gap, cover) == (8, .5, 0):
            base_pixels = pixels
            base_source = recovered

    refined = deepcopy(c)
    refined['rod']['arc_segments'] = 512
    _, _, _, refined_source, _ = measure('refined-512', refined)
    refinement_error = float(np.max(np.abs(refined_source - base_source)))
    if refinement_error > .001:
        raise AssertionError(f'Geometry refinement moves source coordinates by {refinement_error} mm')
    records.append({'case': 'refined-512', 'max_source_change_mm': refinement_error})

    repeated, _, _, _, _ = measure('repeated-baseline', c)
    repeat_error = float(np.max(np.abs(repeated - base_pixels)))
    if repeat_error > 1e-6:
        raise AssertionError(f'Same-seed rebuild changed linear radiance by {repeat_error}')
    records.append({'case': 'repeated-baseline', 'max_linear_radiance_change': repeat_error})
    report = {'passed': True, 'method': 'CPU Cycles, linear EXR ramp R/G; reflection paths disabled for analytic comparison',
              'cases': records, 'limits': 'Near-axis normal view; no surface error, dispersion, pixel layout or liquid physics.'}
    (output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print('OPTICS_VALIDATION_PASS ' + str(output / 'report.json'), flush=True)


if __name__ == '__main__':
    run()
