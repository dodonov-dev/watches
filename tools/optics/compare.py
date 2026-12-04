"""Render phase-one comparison sheets. Run with system Python (Pillow required)."""
import argparse
from copy import deepcopy
import json
from pathlib import Path
import subprocess
import time

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]


def sheet(cases, out, filename, title, subtitle):
    panel_w, panel_h = 288, 720
    header, caption = 100, 72
    columns = 3
    rows = (len(cases) + columns - 1) // columns
    canvas = Image.new('RGB', (columns * panel_w, header + rows * (panel_h + caption)), '#161d24')
    draw = ImageDraw.Draw(canvas)
    font_path = '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
    font = ImageFont.truetype(font_path, 15)
    small = ImageFont.truetype(font_path, 12)
    big = ImageFont.truetype(font_path, 24)
    draw.text((20, 15), title, font=big, fill='#eef1ed')
    draw.text((20, 52), subtitle, font=small, fill='#b9c9d1')
    draw.text((20, 73), 'Nominal geometry / linear emission / Standard view / no denoising / no dispersion', font=small, fill='#b9c9d1')
    for index, (name, label, details, _) in enumerate(cases):
        x, y = index % columns * panel_w, header + index // columns * (panel_h + caption)
        with Image.open(out / name / 'render.png') as source:
            canvas.paste(source.convert('RGB').resize((panel_w, panel_h), Image.Resampling.LANCZOS), (x, y))
        draw.text((x + 12, y + panel_h + 8), label, font=font, fill='#eef1ed')
        draw.text((x + 12, y + panel_h + 34), details, font=small, fill='#b9c9d1')
    canvas.save(out / filename)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--blender', default='/usr/bin/blender')
    parser.add_argument('--out', type=Path, default=HERE / 'out/phase1')
    parser.add_argument('--samples', type=int, default=96)
    parser.add_argument('--threads', type=int, default=4)
    parser.add_argument('--group', choices=('all', 'geometry', 'angles', 'image'), default='all')
    args = parser.parse_args()
    if args.samples <= 0 or args.threads <= 0:
        parser.error('samples and threads must be positive')
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    base = json.loads((HERE / 'configs/rod.json').read_text())
    base['render']['samples'] = args.samples

    def case(name, label, details, **groups):
        c = deepcopy(base)
        c['name'] = label
        for group, values in groups.items():
            c[group].update(values)
        return name, label, details, c

    geometry = [
        case('bare', 'Bare display', 'Same target, without a rod', rod={'enabled': False}),
        case('rod6', '6 mm acrylic', 'Air gap 0.50 mm / n = 1.49', rod={'diameter_mm': 6}),
        case('rod8', '8 mm acrylic', 'Air gap 0.50 mm / n = 1.49'),
        case('gap005', '8 mm / near contact', 'Air gap 0.05 mm', rod={'gap_mm': .05}),
        case('gap1', '8 mm / larger gap', 'Air gap 1.00 mm', rod={'gap_mm': 1}),
        case('cover07', '8 mm / cover glass', '0.70 mm cover + 0.50 mm air', cover={'thickness_mm': .7}),
    ]
    angles = [
        geometry[2],
        case('across15', 'Side view 15 degrees', 'Camera moves across the rod', camera={'across_deg': 15}),
        case('across30', 'Side view 30 degrees', 'Camera moves across the rod', camera={'across_deg': 30}),
        case('above25', 'View from above 25 deg', 'Assembly upright', camera={'elevation_deg': 25}),
        case('desk15', 'Desk pose', 'View above 25 deg / stand back 15', camera={'elevation_deg': 25}, pose={'stand_tilt_deg': -15}),
        case('mask7', 'Masked display', '7 mm opening beneath 8 mm rod', mask={'enabled': True, 'opening_mm': 7}),
    ]
    image_settings = {'target': 'image', 'image_path': str(REPO / 'images/reference-liquid.jpg'),
                      'width_mm': 18, 'height_mm': 36}
    images = [
        case('image-bare', '2D reference image', 'Image plane / no physical liquid', display=image_settings, rod={'enabled': False}),
        case('image-rod', 'Image behind the rod', 'Same image + 8 mm PMMA', display=image_settings),
        case('image-angle', 'Image viewed from side', 'Same image + rod / 25 degrees', display=image_settings, camera={'across_deg': 25}),
    ]
    groups = {'geometry': geometry, 'angles': angles, 'image': images}
    selected = list(groups) if args.group == 'all' else [args.group]
    rendered = set()
    for name, label, _, c in [case for group in selected for case in groups[group]]:
        if name in rendered:
            continue
        rendered.add(name)
        destination = out / name
        destination.mkdir(exist_ok=True)
        config_path = destination / 'input.json'
        config_path.write_text(json.dumps(c, indent=2) + '\n')
        started = time.monotonic()
        with (destination / 'blender.log').open('w') as log:
            result = subprocess.run([args.blender, '--background', '--factory-startup', '-noaudio',
                                     '--threads', str(args.threads), '--python-exit-code', '1',
                                     '--python', str(HERE / 'scene.py'), '--',
                                     '--config', str(config_path), '--out', str(destination)],
                                    cwd=REPO, stdout=log, stderr=subprocess.STDOUT)
        if result.returncode:
            raise RuntimeError(f'{label} failed; see {destination / "blender.log"}')
        print(f'{label}: {time.monotonic() - started:.1f}s', flush=True)
    if 'geometry' in selected:
        sheet(geometry, out, 'geometry.png', 'Acrylic over a display',
              'Same 1 mm grid and digits / normal view / compare diameter, gap and cover thickness')
    if 'angles' in selected:
        sheet(angles, out, 'angles.png', 'Viewing angle and assembly tilt',
              '8 mm PMMA / 0.50 mm air gap / camera and stand angles are independent')
    if 'image' in selected:
        sheet(images, out, 'image.png', 'An existing 2D image behind acrylic',
              'Project reference picture on an emitting plane / this is NOT a simulated liquid volume')
    print(f'Comparison sheets and editable scenes: {out}', flush=True)


if __name__ == '__main__':
    main()
