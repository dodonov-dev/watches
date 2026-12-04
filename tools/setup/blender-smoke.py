"""Run inside Blender: check Python, Cycles CPU rendering and fluid build support.

This verifies the installation, not optical accuracy or a working fluid bake.
Outputs stay in a fresh temporary directory for inspection.
"""
import json
from pathlib import Path
import tempfile

import bpy


if bpy.app.version < (4, 0, 0):
    raise RuntimeError(f"Blender 4.0+ required, found {bpy.app.version_string}")
for feature in ("cycles", "fluid"):
    if not getattr(bpy.app.build_options, feature, False):
        raise RuntimeError(f"This Blender build lacks {feature} support")

output = Path(tempfile.mkdtemp(prefix="watches-blender-check-"))
print(f"Blender check output: {output}", flush=True)
bpy.ops.wm.read_factory_settings(use_empty=False)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = 8
scene.cycles.use_denoising = False
scene.cycles.max_bounces = 12
scene.cycles.transmission_bounces = 8
scene.render.resolution_x = 96
scene.render.resolution_y = 96
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "PNG"
scene.render.filepath = str(output / "smoke.png")

# Exercise glass and absorption nodes using the factory camera/light/cube.
material = bpy.data.materials.new("Setup glass")
material.use_nodes = True
nodes = material.node_tree.nodes
nodes.clear()
surface = nodes.new("ShaderNodeBsdfGlass")
surface.inputs["IOR"].default_value = 1.45
volume = nodes.new("ShaderNodeVolumeAbsorption")
volume.inputs["Color"].default_value = (0.2, 0.8, 0.4, 1.0)
volume.inputs["Density"].default_value = 0.2
material_output = nodes.new("ShaderNodeOutputMaterial")
material.node_tree.links.new(surface.outputs["BSDF"], material_output.inputs["Surface"])
material.node_tree.links.new(volume.outputs["Volume"], material_output.inputs["Volume"])
cube = bpy.data.objects["Cube"]
cube.data.materials.clear()
cube.data.materials.append(material)

bpy.ops.wm.save_as_mainfile(filepath=str(output / "smoke.blend"))
bpy.ops.render.render(write_still=True)
png = output / "smoke.png"
if not png.is_file() or png.stat().st_size <= 8:
    raise RuntimeError("Cycles did not produce the expected PNG")
with png.open("rb") as stream:
    if stream.read(8) != b"\x89PNG\r\n\x1a\n":
        raise RuntimeError("Render output is not a PNG")
(output / "installation.json").write_text(json.dumps({
    "blender": bpy.app.version_string,
    "binary": bpy.app.binary_path,
    "engine": scene.render.engine,
    "device": scene.cycles.device,
    "fluid_build_support": bool(bpy.app.build_options.fluid),
    "fluid_bake_tested": False,
    "render": str(png),
}, indent=2) + "\n")
print(f"PASS: Python, Cycles CPU render, glass/absorption nodes, fluid build support.\n{output}")
