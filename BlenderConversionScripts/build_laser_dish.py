"""Builds the battle station with a laser dish that makes black holes, its mast
and its laser beams. Game coordinates: +X right, +Y up, +Z forward.

Usage: python build_laser_dish.py <out dir>

mk_dish.spm        ball around the origin, its dish looks to -Z
mk_dish_mast.spm   mast from the origin (top) down to y = -1
mk_dish_beams.spm  beams from the rim of the dish that meet at z = -1
mk_dish_beam.spm   the beam that they make, from the origin to z = -1. The game
                   stretches it to the black hole.
Needs numpy and Pillow."""
import sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, str(Path(__file__).parent))
from split_kart_wheels import write_spm

out = Path(sys.argv[1])
rng = np.random.default_rng(7)
RADIUS, DISH = .27, np.radians(36)
SPLIT = .75   # part of the texture for the surface, the rest is for the dish

# --- texture: armour plates with lit windows, below it the dish -------------
W, H = 1024, 1024
image = Image.new("RGB", (W, H), (112, 116, 122))
draw = ImageDraw.Draw(image)
top = int(H * SPLIT)
y = 0
while y < top:
    h, x = int(rng.integers(14, 46)), 0
    while x < W:
        w = int(rng.integers(20, 110))
        g = int(rng.integers(92, 146))
        draw.rectangle((x, y, x + w, y + h), fill=(g, g + 3, g + 8),
                       outline=(66, 69, 76))
        for _ in range(int(rng.integers(0, 5))):
            a, b = x + int(rng.integers(3, w)), y + int(rng.integers(3, h))
            draw.rectangle((a, b, a + 2, b + 1), fill=(255, 236, 170))
        x += w
    y += h
draw.rectangle((0, top // 2 - 14, W, top // 2 + 14), fill=(38, 40, 46))
draw.line((0, top // 2 - 15, W, top // 2 - 15), fill=(170, 174, 180), width=2)
draw.line((0, top // 2 + 15, W, top // 2 + 15), fill=(170, 174, 180), width=2)
for i in range(top, H):                      # from the centre to the rim
    f = (i - top) / (H - top)
    g = int(58 + 60 * f)
    draw.line((0, i, W, i), fill=(g, g + 6, g + 8))
for i in range(5):
    r = top + int((H - top) * (.15 + .2 * i))
    draw.line((0, r, W, r), fill=(44, 48, 52), width=5)
for i in range(16):
    draw.line((i * W // 16, top, i * W // 16, H), fill=(48, 52, 56), width=6)
draw.rectangle((0, top, W, top + 16), fill=(150, 255, 170))
draw.rectangle((0, H - 14, W, H), fill=(168, 172, 178))
image.resize((512, 512), Image.LANCZOS).save(out / "mk_dish.png")

triangles = []
def add(p, n, uv):
    """A triangle whose front is on the side of its normals."""
    t = np.concatenate([p, n, uv], 1)
    if np.linalg.norm(np.cross(p[1] - p[0], p[2] - p[0])) < 1e-10:
        return
    if np.dot(np.cross(p[1] - p[0], p[2] - p[0]), n.sum(0)) < 0:
        t = t[[0, 2, 1]]
    triangles.append(t)

def grid(rows, columns, point):
    """point(i, j) returns position, normal and texture coordinates."""
    for i in range(rows):
        for j in range(columns):
            q = [point(i, j), point(i + 1, j), point(i + 1, j + 1),
                 point(i, j + 1)]
            for t in ((0, 1, 2), (0, 2, 3)):
                p, n, uv = (np.array([q[k][c] for k in t], float)
                            for c in range(3))
                yield p, n, uv

# The ball, from the rim of the dish to the opposite side
def ball(i, j):
    a = DISH + (np.pi - DISH) * i / 18
    b = 2 * np.pi * j / 32
    n = np.array([np.sin(a) * np.cos(b), np.sin(a) * np.sin(b), -np.cos(a)])
    return n * RADIUS, n, [np.arctan2(n[0], n[2]) / (2 * np.pi) + .5,
                           (.5 - np.arcsin(np.clip(n[1], -1, 1)) / np.pi) * SPLIT]
for p, n, uv in grid(18, 32, ball):
    if np.ptp(uv[:, 0]) > .5:                # across the seam
        uv[uv[:, 0] < .5, 0] += 1
    add(p, n, uv)
# The dish is a part of a larger ball, and has a bright emitter in the middle
RIM, EDGE = RADIUS * np.sin(DISH), RADIUS * np.cos(DISH)
DEPTH = .085
curve = (RIM ** 2 + DEPTH ** 2) / (2 * DEPTH)
def dish(i, j):
    r = RIM * i / 8
    b = 2 * np.pi * j / 32
    c, s = np.cos(b), np.sin(b)
    z = -EDGE + DEPTH - (curve - np.sqrt(curve ** 2 - r ** 2))
    n = np.array([-r * c, -r * s, -np.sqrt(curve ** 2 - r ** 2)]) / curve
    return [r * c, r * s, z], n, [j / 32, SPLIT + .004 + (.992 - SPLIT) * i / 8]
for t in grid(8, 32, dish):
    add(*t)
print("dish", write_spm(out / "mk_dish.spm", np.array(triangles), "mk_dish.png"))

triangles = []
def mast(i, j):
    y, r = [(0, .035), (-.8, .035), (-.8, .06), (-1, .06)][i]
    b = 2 * np.pi * j / 10
    n = np.array([np.cos(b), 0, np.sin(b)])
    return n * r + [0, y, 0], n, [j / 10, .05 + .1 * i]
for t in grid(3, 10, mast):
    add(*t)
print("mast", write_spm(out / "mk_dish_mast.spm", np.array(triangles),
                        "mk_dish.png"))

# --- beams -------------------------------------------------------------------
W, H = 64, 64
u = (np.arange(W) + .5) / W
v = np.abs((np.arange(H)[:, None] + .5) / H * 2 - 1)
core, glow = np.exp(-(v / .22) ** 2), np.clip(1 - v, 0, 1) ** 1.6
rgb = np.stack([60 + 195 * core, 255 * np.ones_like(v), 90 + 165 * core], -1)
rgba = np.concatenate([rgb, 255 * np.maximum(core, .75 * glow)[..., None]], -1)
Image.fromarray(np.broadcast_to(rgba, (H, W, 4)).clip(0, 255).astype("uint8")
                ).save(out / "mk_dish_beams.png")
triangles = []
def beam(a, b, width_a, width_b):
    a, b = np.array(a, float), np.array(b, float)
    d = (b - a) / np.linalg.norm(b - a)
    side = np.cross(d, [0, 1, 0] if abs(d[1]) < .8 else [1, 0, 0])
    side /= np.linalg.norm(side)
    for k in range(3):                       # three crossed ribbons
        w = side * np.cos(k * np.pi / 3) + np.cross(d, side) * np.sin(k * np.pi / 3)
        n = np.cross(d, w)
        q = [a - w * width_a, a + w * width_a, b + w * width_b, b - w * width_b]
        c = [[.02, .02], [.02, .98], [.98, .98], [.98, .02]]
        for t in ((0, 1, 2), (0, 2, 3)):
            add(np.array([q[i] for i in t]), np.array([n] * 3),
                np.array([c[i] for i in t]))
for i in range(8):
    angle = 2 * np.pi * (i + .5) / 8
    # They meet about 0.7 in front of the dish in the game
    beam([.93 * RIM * np.cos(angle), .93 * RIM * np.sin(angle), -EDGE / .7],
         [0, 0, -1], .02, .02)
print("beams", write_spm(out / "mk_dish_beams.spm", np.array(triangles),
                         "mk_dish_beams.png"))
triangles = []
beam([0, 0, .03], [0, 0, -1], .055, .055)
print("beam", write_spm(out / "mk_dish_beam.spm", np.array(triangles),
                        "mk_dish_beams.png"))
