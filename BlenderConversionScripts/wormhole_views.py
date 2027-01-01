#!/usr/bin/env python3
"""Photographs what is seen from the four mouths of the wormholes of the track
Wormhole. In a passage, these pictures show the worlds at its ends (see
src/graphics/track_wormhole.hpp):

  python BlenderConversionScripts/wormhole_views.py

It needs the built game, and starts it for half a minute. The results are
BlenderConversionScripts/wormhole_views/*.jpg, which generate_wormhole_worlds.py puts
into the track, and copies in the track itself. Do this again if the worlds near the
mouths have changed: first generate_wormhole_worlds.py, then this.
"""

import math
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import numpy as np
from PIL import Image

HOME = Path(__file__).resolve().parents[1]
ROOT = Path(os.environ.get("MKT_COPY", HOME))       # another copy of the game, see PARALLEL_TESTING.md
GAME = os.environ.get("MKT_EXE", str(ROOT / "build/bin/MinkowskiKart"))
VIEWS = Path(__file__).resolve().parent / "wormhole_views"
IDENT = "wormhole_worlds"
# Their centres, see generate_wormhole_worlds.py
MOUTHS = {"a1": (-60.0, 3.0, -45.0), "b1": (60.0, 1003.0, -45.0), "b2": (60.0, 1003.0, 45.0), "a2": (-60.0, 3.0, 45.0)}
# Direction and up of the pictures, in the order of TrackWormhole::updateTestCamera
SIDES = (((0, 0, 1), (0, 1, 0)), ((1, 0, 0), (0, 1, 0)), ((0, 0, -1), (0, 1, 0)),
         ((-1, 0, 0), (0, 1, 0)), ((0, 1, 0), (0, 0, -1)), ((0, -1, 0), (0, 0, 1)))


def finished(file):
    """The picture as an array, or None if the game still writes it."""
    try:
        return np.asarray(Image.open(file).convert("RGB"), float) / 255
    except OSError:
        return None


def photograph(places, folder):
    """The six pictures of the game for each place, as arrays."""
    count = 6 * len(places)
    config = (HOME / "build/play-default/config-0.10/config.xml").read_text(encoding="utf-8")
    for a, b in ((r'((?:debug_hide_gui|artist_debug_mode) value=")\w+', r"\1true"), (r'(vk_vignette=")\d+', r"\g<1>0"), (r'(show_fps=")\w+', r"\1false"),
                 (r'(window_x=")-?\d+', r"\g<1>60"), (r'(window_y=")-?\d+', r"\g<1>60")):
        config = re.sub(a, b, config)
    (folder / "config-0.10").mkdir()
    (folder / "config-0.10/config.xml").write_text(config, encoding="utf-8")
    env = dict(os.environ, SUPERTUXKART_DATADIR=str(ROOT), SUPERTUXKART_SAVEDIR=str(folder), MK_AUTO_SHOT="1e6,1e6",
               MK_PANORAMA=",".join("%f %f %f" % place for place in places))
    tools = next((HOME / ".build-tools/llvm-mingw").glob("*/bin"), None)
    if tools:
        env["PATH"] = os.pathsep.join((str(tools), str(ROOT / "dependencies-win-x86_64/bin"), env["PATH"]))
    game = subprocess.Popen(
        [GAME, "-N", "--no-sound", "--windowed", "--screensize=1024x1024", f"--track={IDENT}",
         "--numkarts=1", "--render-driver=vulkan"], cwd=ROOT, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for _ in range(240):
            time.sleep(0.5)
            files = sorted(folder.glob("*/screenshots/*.jpg"), key=lambda f: (f.stat().st_mtime, f.name))
            if len(files) >= count or game.poll() is not None:
                break
        pictures = [finished(f) for f in files]
        for _ in range(20):
            if all(p is not None for p in pictures):
                break
            time.sleep(0.5)
            pictures = [finished(f) if p is None else p for f, p in zip(files, pictures)]
    finally:
        game.kill()
        game.wait()
    if len(files) != count or any(p is None for p in pictures):
        sys.exit(f"{len(files)} pictures instead of {count} in {folder}, or some are not finished")
    return [pictures[i:i + 6] for i in range(0, count, 6)]


def undo_colors(c):
    """The colour in a texture that the game shows as c, see convertColor() in
    constants_utils.glsl (with image-based light)."""
    x = np.linspace(0, 1, 4096) ** 2
    shown = x * (6.5 * x + 0.45) / (x * (5.0 * x + 1.75) + 0.05)
    x = np.interp(c, shown, x)
    return np.where(x < 0.0031308, x * 12.92, 1.055 * x ** (1 / 2.4) - 0.055)


def panorama(sides, width=2048, height=1024):
    """All directions in one picture."""
    u, v = np.meshgrid((np.arange(width) + 0.5) / width, (np.arange(height) + 0.5) / height)
    a, e = (u - 0.5) * 2 * math.pi, (0.5 - v) * math.pi
    d = np.stack([np.sin(a) * np.cos(e), np.sin(e), np.cos(a) * np.cos(e)], -1)
    result = np.zeros((height, width, 3))
    best = np.full((height, width), -1.0)
    for picture, (ahead, up) in zip(sides, SIDES):
        ahead, up = np.array(ahead, float), np.array(up, float)
        right = np.cross(up, ahead)
        z = d @ ahead
        here = z > best
        best = np.where(here, z, best)
        h, w = picture.shape[:2]
        z = np.maximum(z, 1e-6)
        x = np.clip((d @ right / z * 0.5 + 0.5) * w - 0.5, 0, w - 1.001)
        y = np.clip((0.5 - d @ up / z * 0.5) * h - 0.5, 0, h - 1.001)
        i, j = y.astype(int), x.astype(int)
        f, g = (y - i)[..., None], (x - j)[..., None]
        color = (picture[i, j] * (1 - g) + picture[i, j + 1] * g) * (1 - f) + (picture[i + 1, j] * (1 - g) + picture[i + 1, j + 1] * g) * f
        result[here] = color[here]
    return result


if __name__ == "__main__":
    VIEWS.mkdir(exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix="wormhole_views_"))
    for name, sides in zip(MOUTHS, photograph(list(MOUTHS.values()), work)):
        picture = undo_colors(panorama(sides))
        file = VIEWS / f"{name}.jpg"
        Image.fromarray((np.clip(picture, 0, 1) * 255 + 0.5).astype(np.uint8)).save(file, quality=90, optimize=True)
        shutil.copy(file, ROOT / f"stk-assets/tracks/{IDENT}/{IDENT}_view_{name}.jpg")
        print("written", file)
    shutil.rmtree(work)
