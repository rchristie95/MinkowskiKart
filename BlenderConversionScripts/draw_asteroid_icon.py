"""Draws the icon of the asteroid, which comes out of a wormhole (needs Pillow, numpy, git).

  python BlenderConversionScripts/draw_asteroid_icon.py [FILE]

The wormhole is drawn here. The asteroid is the one of the first icon, which is in the git history.
"""
import io
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image

REPO = Path(__file__).resolve().parents[1]
ICON = "data/gui/icons/asteroid-icon.png"
FIRST = "921d164e"              # the last commit with the asteroid alone
SIZE, S = 128, 4
CENTRE, ANGLE = (44.0, 42.0), 40.0      # of the mouth; the asteroid flies along this angle
LONG, SHORT = 41.0, 29.0


def over(top, below):
    a, b = top[..., 3:], below[..., 3:]
    alpha = a + b * (1 - a)
    return np.concatenate([(top[..., :3] * a + below[..., :3] * b * (1 - a)) /
                           np.maximum(alpha, 1e-4), alpha], -1)


def wormhole(n):
    """A mouth seen at an angle: a bright ring, the throat with its grid, and a glow."""
    y, x = (np.mgrid[:n, :n] + 0.5) * SIZE / n
    a = np.radians(ANGLE)
    along = (x - CENTRE[0]) * np.cos(a) + (y - CENTRE[1]) * np.sin(a)
    side = -(x - CENTRE[0]) * np.sin(a) + (y - CENTRE[1]) * np.cos(a)
    r = np.hypot(along / SHORT, side / LONG)
    angle = np.arctan2(along / SHORT, side / LONG)
    out = np.zeros((n, n, 4))
    out[..., :3] = (0.5, 0.3, 1.0)
    out[..., 3] = 0.8 * np.clip(1 - (r - 0.95) / 0.3, 0, 1) ** 1.6
    # The throat: rings get closer to each other towards the middle, arms turn with them
    depth = np.log(np.maximum(r, 0.03))
    ring = np.exp(-(np.sin(depth * 5.5) / 0.22) ** 2)
    arm = np.exp(-(np.sin(angle * 6 + depth * 2.2) / 0.22) ** 2)
    line = np.maximum(ring, arm) * np.clip(r * 1.3, 0, 1)
    inside = np.ones_like(out)
    deep, light = np.array((0.03, 0.03, 0.16)), np.array((0.25, 0.75, 1.0))
    inside[..., :3] = deep + (light - deep) * (0.75 * line + 0.18 * r)[..., None]
    inside[..., 3] = np.clip((1 - r) * 30, 0, 1)
    out = over(inside, out)
    rim = np.zeros_like(out)
    strength = np.exp(-((r - 0.97) / 0.085) ** 2)
    core = np.exp(-((r - 0.97) / 0.035) ** 2)[..., None]
    rim[..., :3] = np.array((0.62, 0.35, 1.0)) * (1 - core) + np.array((0.9, 0.97, 1.0)) * core
    rim[..., 3] = np.clip(strength * 1.25, 0, 1)
    return over(rim, out), along


def main():
    n = SIZE * S
    data = subprocess.run(["git", "-C", str(REPO), "show", f"{FIRST}:{ICON}"],
                          check=True, capture_output=True).stdout
    rock = Image.open(io.BytesIO(data)).convert("RGBa")     # alpha multiplied in, for no dark edge
    # Its head is at (98, 77) and its tail points to the upper left
    scale, head, goal, turn = 1.0, (98.0, 77.0), (92.0, 88.0), 10.0
    c, s = np.cos(np.radians(turn)) / scale, np.sin(np.radians(turn)) / scale
    k = 1.0 / S
    m = (c * k, s * k, head[0] - c * goal[0] - s * goal[1],
         -s * k, c * k, head[1] + s * goal[0] - c * goal[1])
    rock = rock.transform((n, n), Image.AFFINE, m, Image.BICUBIC).convert("RGBA")
    rock = np.asarray(rock).astype(float) / 255
    below, along = wormhole(n)
    rock[..., 3] *= np.clip((along + 16) / 16, 0, 1)        # its tail fades into the throat
    image = over(rock, below)
    image[..., :3] *= image[..., 3:]
    image = image.reshape(SIZE, S, SIZE, S, 4).mean((1, 3))
    image[..., :3] /= np.maximum(image[..., 3:], 1e-4)
    file = Path(sys.argv[1]) if len(sys.argv) > 1 else REPO / ICON
    Image.fromarray((image.clip(0, 1) * 255).round().astype("uint8")).save(file, optimize=True)
    print(file)


main()
