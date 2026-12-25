"""Collect the exported parts of a kart in a .blend file for inspection.

    blender --background --python kart_parts_to_blend.py -- <kart folder> <file.blend>
"""
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from split_kart_wheels import read_spm  # noqa: E402

folder, target = (Path(a).resolve() for a in sys.argv[sys.argv.index("--") + 1:])
bpy.ops.wm.read_factory_settings(use_empty=True)
kart = ET.parse(folder / "kart.xml").getroot()
material = bpy.data.materials.new(folder.name)
material.use_nodes = True


def add(path, position):
    corners, texture = read_spm(path)
    flat = corners.reshape(-1, 8)
    # Game (x, y, z) is Blender (x, z, y), with the winding reversed.
    vertices = [(p[0], p[2], p[1]) for p in flat[:, :3]]
    faces = [(i + 2, i + 1, i) for i in range(0, len(flat), 3)]
    mesh = bpy.data.meshes.new(path.stem)
    mesh.from_pydata(vertices, [], faces)
    uv = mesh.uv_layers.new(name="UVMap")
    for loop in mesh.loops:
        u, v = flat[loop.vertex_index, 6:]
        uv.data[loop.index].uv = (u, 1.0 - v)
    mesh.materials.append(material)
    obj = bpy.data.objects.new(path.stem, mesh)
    obj.location = (position[0], position[2], position[1])
    bpy.context.collection.objects.link(obj)
    return texture


name = add(folder / kart.get("model-file"), (0, 0, 0))
for wheel in kart.find("wheels"):
    add(folder / wheel.get("model"), [float(v) for v in wheel.get("position").split()])

nodes = material.node_tree.nodes
image = nodes.new("ShaderNodeTexImage")
image.image = bpy.data.images.load(str(folder / name))
shader = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
material.node_tree.links.new(image.outputs["Color"], shader.inputs["Base Color"])
target.parent.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=str(target))
