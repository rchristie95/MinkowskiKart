#!/usr/bin/env python3
"""Converts the Meshy models of the track Wormhole for generate_wormhole_worlds.py.

  python BlenderConversionScripts/wormhole_models.py FOLDER_WITH_GLB_FILES

The results are in the track folder (wormhole_worlds_m_*), so this is only needed
if a model changes. The crowd on the grandstand and the banks is a picture of the
two spectators in other clothes.
"""

import math
import sys
import tempfile
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import trackkit as tk  # noqa: E402

IDENT = "wormhole_worlds"
FOLDER = tk.TRACKS / IDENT

# name: metres, along which axis, size of the picture, degrees around y, which
# parts shine: colours brighter than this (0: none)
MODELS = {
    "castle": (50, "x", 1024, 0, 0), "house": (13, "x", 512, 0, 0), "inn": (17, "x", 512, 0, 0),
    "church": (21, "y", 512, 0, 0), "sheep": (1.3, "z", 256, 0, 0), "fan1": (2.1, "y", 256, 0, 0),
    "fan2": (2.1, "y", 256, 0, 0), "tram": (13, "z", 1024, 90, 0.62), "noodle": (5.0, "x", 1024, 0, 0.55),
    "fruit": (4.6, "x", 512, 0, 0.80), "tower": (100, "y", 1024, 0, 0.42), "flats": (32, "y", 1024, 0, 0.62),
    "walker": (2.1, "y", 256, 0, 0), "robot": (1.9, "y", 512, 0, 0.75), "sampan": (6.5, "z", 512, 90, 0.8)}


# Those that stand there often, with this many triangles. Needs Blender
FEWER = {"noodle": 1350, "fruit": 1300, "walker": 400, "robot": 1000, "sheep": 380, "fan1": 480, "fan2": 480}
# Marks that look like letters or a logo: name, area of the picture (0 to 1)
PAINT = (("noodle", 0.858, 0.596, 0.914, 0.656), ("fan1", 0.925, 0.29, 0.99, 0.37))


def hue(image, turn, saturation=1.0):
    """Other colours for clothes: skin and grey stay as they are."""
    c = np.asarray(image, float)
    high, low = c.max(-1), c.min(-1)
    d = np.maximum(high - low, 1e-6)
    h = np.where(high == c[..., 0], ((c[..., 1] - c[..., 2]) / d) % 6,
                 np.where(high == c[..., 1], (c[..., 2] - c[..., 0]) / d + 2, (c[..., 0] - c[..., 1]) / d + 4)) / 6
    s = d / np.maximum(high, 1e-6)
    skin = (h < 0.105) & (s < 0.66) & (high > 0.25)
    h2, s2 = (h + turn) % 1.0, np.clip(s * saturation, 0, 1)
    k = lambda n: (n + h2 * 6) % 6
    out = np.stack([high - high * s2 * np.clip(np.minimum(k(n), 4 - k(n)), 0, 1) for n in (5, 3, 1)], -1)
    return np.where((skin | (s < 0.12))[..., None], c, out)


def figure(mesh, picture, height=256, width=128):
    """The front of a model as a picture with alpha."""
    n = 3
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        tk.write_png(d / "m.png", picture)
        tk.write_spm(d / "m.spm", tk.chunks(mesh.using("m.png"), 0))
        (d / "materials.xml").write_text('<materials><material name="m.png" shader="solid" backface-culling="N"/></materials>')
        (d / "scene.xml").write_text('<scene><track><static-object model="m.spm" xyz="0 0 0" hpr="0 0 0" scale="1 1 1"/>'
                                     '</track><sun xyz="30 60 60"/></scene>')
        image = tk.picture(d, None, [0, 1.05, 30.0], [0, 1.05, 0], width=width * n, height=height * n,
                           fov=math.degrees(2 * math.atan(2.16 * width / height / 2 / 30)))
    a = (np.abs(image - [0.55, 0.65, 0.8]).max(-1) > 1e-4) * 1.0
    small = lambda x: x.reshape(height, n, width, n, -1).mean((1, 3))
    alpha = small(a)
    color = small(image * a[..., None]) / np.maximum(alpha, 1e-3)
    body = color[alpha[..., 0] > 0.5].mean(0)
    return np.dstack([np.where(alpha > 0.05, color, body), alpha])


def main(source):
    people = []
    for name, (size, axis, pixels, turn, shine) in MODELS.items():
        mesh, picture, _ = tk.glb_to_mesh(Path(source) / f"{name}.glb", size=size, axis=axis, turn=turn,
                                          picture_size=pixels, polygons=FEWER.get(name), material=f"{IDENT}_m_{name}.jpg")
        c = picture / 255.0
        for who, a, b, x, y in PAINT:
            if who == name:
                a, x, b, y = (int(q * pixels) for q in (a, x, b, y))
                c[b:y, a:x] = np.median(c[b:y, a:x].reshape(-1, 3), 0)
        if name == "castle":            # the sandstone was orange
            grey = c.mean(-1, keepdims=True)
            c = np.clip(grey + (c - grey) * 0.62 + 0.06, 0, 1)
        if name == "flats":
            c = np.clip(c * 1.5, 0, 1)
        if name == "tower":             # its windows are weak
            c = np.clip(c * 2.1, 0, 1)
        if name.startswith("fan"):
            for k, turned in enumerate((0, 0.33, 0.58, 0.86)):
                people.append(figure(mesh, hue(c, turned, 0.7) if k else c))
        tk.write_spm(FOLDER / f"{IDENT}_m_{name}.spm", tk.chunks(mesh, 0))
        tk.write_picture(FOLDER / f"{IDENT}_m_{name}.jpg", c, 88)
        if name == "walker":            # more people with other coats and umbrellas
            for k, turned in enumerate((0.38, 0.62)):
                other = f"{IDENT}_m_walker{k + 2}"
                tk.write_picture(FOLDER / f"{other}.jpg", hue(c, turned, 0.8), 88)
                tk.write_spm(FOLDER / f"{other}.spm", tk.chunks(mesh.using(f"{other}.jpg"), 0))
        if shine:                       # blue channel of the gloss map
            warm = np.clip((c[..., 0] - shine) / 0.15, 0, 1) if name != "tower" else np.clip((c.max(-1) - shine) / 0.3, 0, 1)
            if name in ("flats", "noodle", "tram"):     # only lamps, no white or red paint
                warm = warm * (c[..., 2] < c[..., 0] * 0.80) * (c[..., 1] > c[..., 0] * 0.4)
            tk.write_png(FOLDER / f"{IDENT}_m_{name}_g.png", np.stack([0 * warm + 0.2, 0 * warm, warm * (0.9 if name == "tower" else 0.45)], -1))
        low, high = mesh.bounds()
        print(f"{name}: {mesh.triangles} triangles, {tk.fmt(high - low, 1)} m")
    tk.write_png(FOLDER / f"{IDENT}_crowd.png", np.concatenate(people, 1))
    # Holograms only need the shape
    shapes = {}
    for name in ("cat", "dancer", "koi"):
        p, _, _, tri, _ = tk.glb_to_mesh(Path(source) / f"{name}.glb", size=10, picture_size=16)[0].data
        shapes[f"{name}_p"], shapes[f"{name}_tri"] = p.astype(np.float16), tri.astype(np.uint16)
    np.savez_compressed(Path(__file__).with_name("wormhole_holograms.npz"), **shapes)


if __name__ == "__main__":
    main(sys.argv[1])
