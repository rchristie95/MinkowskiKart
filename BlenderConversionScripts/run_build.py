"""Build karts in a Blender without a window, with preview pictures:

    blender-launcher --background --python run_build.py -- <kart> [...]

The output goes to kart-sources/<kart>/build.log, the pictures to
kart-sources/<kart>/preview/. The last line of the log is "finished" or the
error.
"""
import contextlib
import os
import sys
import traceback

import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_kart  # noqa: E402

VIEWS = {"front": (-0.8, 1.3, 0.55), "back": (0.55, -1.3, 0.6),
         "side": (1.5, 0.05, 0.12), "top": (0, -0.5, 1.5),
         "left": (-1.5, 0.05, 0.12), "rear": (0, -1.5, 0.3), "nose": (0, 1.5, 0.3),
         "seat": (0.5, -0.7, 0.8), "above": (0, -0.001, 1.5)}


def preview(kart, frames):
    scene = bpy.context.scene
    r = scene.render
    r.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "TEXTURE"
    scene.display.shading.show_cavity = True
    scene.display.shading.show_backface_culling = True   # like the game
    scene.view_settings.view_transform = "Standard"
    r.resolution_x = r.resolution_y = 480
    r.image_settings.file_format = "PNG"
    folder = os.path.join(build_kart.SOURCES, kart, "preview")
    os.makedirs(folder, exist_ok=True)
    camera = bpy.data.objects.new("Preview", bpy.data.cameras.new("Preview"))
    scene.collection.objects.link(camera)
    scene.camera = camera
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = 1.75
    for frame, views in frames:
        scene.frame_set(frame)
        for v in views:
            d = Vector(VIEWS[v])
            camera.location = Vector((0, 0, 0.52)) + d.normalized() * 6
            camera.rotation_euler = d.to_track_quat("Z", "Y").to_euler()
            r.resolution_x = r.resolution_y = (
                1000 if v in ("left", "rear", "nose", "above") or frame == 10
                else 480)
            r.filepath = os.path.join(folder, f"{frame:03d}-{v}.png")
            bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(camera)


for kart in sys.argv[sys.argv.index("--") + 1:]:
    log = os.path.join(build_kart.SOURCES, kart, "build.log")
    with open(log, "w", buffering=1) as f, contextlib.redirect_stdout(f):
        try:
            build_kart.build(kart)
            marks = {m.name: m.frame for m in
                     bpy.context.scene.timeline_markers}
            frames = [(marks["straight"], ("front", "back", "side", "top",
                                          "left", "rear", "nose", "above",
                                          "seat")),
                      (marks["left"], ("front", "back")),
                      (marks["right"], ("front", "back")),
                      (marks["start-winning-loop"] + 6, ("front",)),
                      (marks["start-losing-loop"], ("front",)),
                      (marks["start-jump-loop"], ("side",)),
                      (marks["selection-end"] - 25, ("front",))]
            if kart == "planck":
                start = 135
                frames += [(start + i, ("side",)) for i in range(3, 30, 4)]
                frames += [(start + 9, ("front",)), (start + 16, ("back", "front")), (115, ("front", "side"))]
            preview(kart, frames)
            print("finished")
        except Exception:
            traceback.print_exc(file=f)
