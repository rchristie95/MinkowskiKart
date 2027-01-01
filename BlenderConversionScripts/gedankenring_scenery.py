"""Scenery of the track Gedankenring: Bern, the thought experiments and the land.
Used by generate_gedankenring.py."""

import math
import shutil

import numpy as np
from PIL import Image, ImageDraw

import trackkit as tk
from wormhole_keep import kept
from wormhole_mountains import beam, bird, fence, leafy, person, spruce, tuft_mesh

# Metres of the lap
TOWER = 42.0            # clock tower
CLOCKS = (150.0, 178.0, 206.0, 234.0, 262.0, 290.0)     # light clocks
BARN = 1272.0
LADDER = (1190.0, 1352.0)
RED = 1752.0            # red light
TRAIN = (2108.0, 2392.0)
ORDER = 2262.0          # which lightning was first
TRAIN_SIDE = -27.0      # metres beside the road
LADDER_LENGTH, BARN_LENGTH = 26.0, 18.0
TRAIN_LENGTH = 52.0


# --------------------------------------------------------------------------- #
# Pictures
# --------------------------------------------------------------------------- #
FRONTS = ((0.66, 0.67, 0.56), (0.74, 0.70, 0.58), (0.60, 0.63, 0.55), (0.72, 0.64, 0.50), (0.68, 0.70, 0.64), (0.78, 0.74, 0.62))
SHUTTERS = ((0.18, 0.36, 0.24), (0.42, 0.16, 0.12), (0.20, 0.30, 0.42), (0.16, 0.34, 0.20), (0.46, 0.30, 0.14), (0.24, 0.38, 0.30))


@kept(FRONTS, SHUTTERS)
def fronts_picture(cell=340, height=512):
    """Six houses of Bern: an arcade, three floors with shutters and geraniums."""
    k = 2
    image = Image.new("RGB", (cell * 6 * k, height * k))
    d = ImageDraw.Draw(image)
    rng = np.random.default_rng(4)
    c8 = lambda c, f=1.0: tuple(int(np.clip(x * f, 0, 1) * 255) for x in c)

    def rect(x0, y0, x1, y1, c, f=1.0):
        d.rectangle([int(x0 * k), int(y0 * k), int(x1 * k), int(y1 * k)], fill=c8(c, f))
    for i in range(6):
        x0, wall, green = i * cell, FRONTS[i], SHUTTERS[i]
        rect(x0, 0, x0 + cell, height, wall)
        for y in range(0, height, 16):              # blocks of sandstone
            for x in range(0, cell, 34):
                shift = 17 if y // 16 % 2 else 0
                rect(x0 + x + shift, y, x0 + min(x + shift + 32, cell), y + 14, wall, rng.uniform(0.93, 1.05))
        for y in (0, 126, 246, 366):                # ledges
            rect(x0, y, x0 + cell, y + 7, wall, 1.14)
            rect(x0, y + 7, x0 + cell, y + 11, wall, 0.62)
        windows = 3 if i % 2 else 4
        for floor in range(3):
            for j in range(windows):
                cx = x0 + cell * (j + 0.5) / windows
                w, h = (21, 70) if windows == 3 else (17, 66)
                y = 30 + floor * 120
                rect(cx - w - 5, y - 6, cx + w + 5, y + h + 5, wall, 1.20)
                lit = rng.random() < 0.12
                rect(cx - w, y, cx + w, y + h, (0.95, 0.80, 0.45) if lit else (0.16, 0.20, 0.25))
                if not lit:
                    d.polygon([(int(a * k), int(b * k)) for a, b in ((cx - w, y + h * 0.55), (cx + w, y + h * 0.1), (cx + w, y), (cx - w, y))], fill=c8((0.42, 0.52, 0.60)))
                rect(cx - 1.5, y, cx + 1.5, y + h, (0.92, 0.91, 0.86))
                for f in (0.33, 0.66):
                    rect(cx - w, y + h * f - 1, cx + w, y + h * f + 1, (0.92, 0.91, 0.86))
                for s in (-1, 1):                   # shutters
                    a = cx + s * (w + 5)
                    b = a + s * 14
                    rect(min(a, b), y - 2, max(a, b), y + h + 2, green)
                    for q in range(0, h, 5):
                        rect(min(a, b) + 2, y + q, max(a, b) - 2, y + q + 1.5, green, 0.6)
                for _ in range(40):                 # geraniums
                    a, b = cx + rng.uniform(-w - 3, w + 3), y + h + rng.uniform(-1, 9)
                    r = rng.uniform(1.5, 3.2)
                    d.ellipse([int((a - r) * k), int((b - r) * k), int((a + r) * k), int((b + r) * k)],
                              fill=c8((0.88, 0.10, 0.12) if rng.random() < 0.6 else (0.20, 0.46, 0.18), rng.uniform(0.8, 1.1)))
        arches = 2 if i % 2 else 3                  # arcade
        for j in range(arches):
            a = x0 + cell * j / arches + 11
            b = x0 + cell * (j + 1) / arches - 11
            r = (b - a) / 2
            top = 392
            d.ellipse([int(a * k), int(top * k), int(b * k), int((top + 2 * r * 0.75) * k)], fill=c8((0.20, 0.17, 0.14)))
            rect(a, top + r * 0.75, b, height, (0.20, 0.17, 0.14))
            rect(a + r * 0.35, top + r * 0.9, b - r * 0.35, height - 14, (0.86, 0.66, 0.36), rng.uniform(0.65, 1.0))      # shop window
            rect(a + r * 0.97, top + r * 0.9, a + r * 1.03, height - 14, (0.25, 0.18, 0.12))
    return np.asarray(image.resize((cell * 6, height), Image.LANCZOS), float) / 255


@kept()
def sandstone_picture(size=512):
    """Large blocks of the sandstone of Bern, eight rows on 4 m; returns colour and height."""
    u, v = tk.grid(size)
    row = np.floor(v * 8)
    x = u * 4 + (row % 2) * 0.5
    joint = np.minimum(np.minimum(x % 1, 1 - x % 1) * 2, np.minimum(v * 8 % 1, 1 - v * 8 % 1))
    tone = np.random.default_rng(3).uniform(0.94, 1.05, (8, 4))[row.astype(int), np.floor(x).astype(int) % 4]
    flat = np.clip(joint / 0.045, 0, 1)
    c = np.array([0.64, 0.59, 0.48]) * (tone * (0.80 + 0.20 * flat) * (0.90 + 0.20 * tk.noise(size, 9, 5, 8)))[..., None]
    return c, flat


@kept()
def office_picture(width=1536, height=640):
    """The patent office of 1905. One window on the third floor is lit."""
    k = 2
    image = Image.new("RGB", (width * k, height * k))
    d = ImageDraw.Draw(image)
    rng = np.random.default_rng(9)
    wall = (0.76, 0.72, 0.61)
    c8 = lambda c, f=1.0: tuple(int(np.clip(x * f, 0, 1) * 255) for x in c)

    def rect(x0, y0, x1, y1, c, f=1.0):
        d.rectangle([int(x0 * k), int(y0 * k), int(x1 * k), int(y1 * k)], fill=c8(c, f))
    rect(0, 0, width, height, wall)
    for y in range(0, height, 20):
        for x in range(-20, width, 46):
            low = y > 470
            a = x + (23 if y // 20 % 2 else 0)
            rect(a, y, a + 44, y + 18, wall, rng.uniform(0.80, 0.92) if low else rng.uniform(0.95, 1.04))
    for y, h in ((0, 16), (96, 10), (285, 8), (462, 12)):
        rect(0, y, width, y + h, wall, 1.18)
        rect(0, y + h, width, y + h + 5, wall, 0.55)
    count = 13
    for j in range(count):
        cx = width * (j + 0.5) / count
        if j not in (6,):
            for y, h, kind in ((128, 130, 0), (312, 128, 1), (500, 96, 2)):
                w = 25
                lit = kind == 0 and j == 9
                rect(cx - w - 9, y - 9, cx + w + 9, y + h + 9, wall, 1.18)
                rect(cx - w, y, cx + w, y + h, (1.0, 0.84, 0.42) if lit else (0.15, 0.18, 0.22))
                if not lit:
                    d.polygon([(int(a * k), int(b * k)) for a, b in ((cx - w, y + h * 0.6), (cx + w, y + h * 0.2), (cx + w, y), (cx - w, y))], fill=c8((0.44, 0.54, 0.62)))
                rect(cx - 2, y, cx + 2, y + h, (0.92, 0.91, 0.86))
                rect(cx - w, y + h * 0.35, cx + w, y + h * 0.35 + 3, (0.92, 0.91, 0.86))
                if kind == 1:
                    d.polygon([(int(a * k), int(b * k)) for a, b in ((cx - w - 14, y - 9), (cx + w + 14, y - 9), (cx, y - 27))], fill=c8(wall, 1.2))
        rect(width * j / count - 8, 100, width * j / count + 8, 462, wall, 1.10)
    cx = width / 2                                  # entrance
    rect(cx - 52, 330, cx + 52, height, wall, 1.2)
    rect(cx - 38, 372, cx + 38, height, (0.24, 0.13, 0.07))
    rect(cx - 2, 372, cx + 2, height, (0.12, 0.07, 0.04))
    rect(cx - 30, 392, cx + 30, 450, (0.70, 0.62, 0.36))
    out = np.asarray(image.resize((width, height), Image.LANCZOS), float) / 255
    out[22:90, 90:-90] = tk.text_picture("EIDGENÖSSISCHES AMT FÜR GEISTIGES EIGENTUM", width - 180, 68, (0.28, 0.22, 0.12), wall, font="title", fill=0.82)
    out[262:283, int(width * 9.5 / count) - 70:int(width * 9.5 / count) + 70] = tk.text_picture("A. EINSTEIN  III. KL.", 140, 21, (0.95, 0.9, 0.7), (0.14, 0.12, 0.10), fill=0.9)
    return np.clip(out, 0, 1)


@kept()
def dial_picture(ring, ink, size=512):
    """Clock face with the seconds of a minute."""
    u, v = tk.grid(size)
    x, y = u * 2 - 1, 1 - v * 2
    r = np.hypot(x, y)
    a = np.arctan2(x, y) / (2 * math.pi) % 1
    c = np.broadcast_to(np.array(ring), (size, size, 3)).copy()
    gold = np.array([0.96, 0.78, 0.28])
    c[(r > 0.93) | (np.abs(r - 0.66) < 0.012)] = gold
    c[r < 0.60] = np.array(ring) * 0.72
    rays = (np.abs((a * 16) % 1 - 0.5) < 0.32 * (1 - r / 0.42)) & (r < 0.42)
    c[rays] = gold * 0.85
    near = np.abs((a * 60 + 0.5) % 1 - 0.5) / 60 * 2 * math.pi * r
    c[(near < 0.007) & (r > 0.86) & (r < 0.91)] = ink
    near = np.abs((a * 12 + 0.5) % 1 - 0.5) / 12 * 2 * math.pi * r
    c[(near < 0.018) & (r > 0.83) & (r < 0.91)] = ink
    n = size // 9
    for i in range(12):
        t = i / 12 * 2 * math.pi
        px, py = size / 2 * (1 + 0.755 * math.sin(t)), size / 2 * (1 - 0.755 * math.cos(t))
        m = tk.text_mask(str(i * 5 or 60), n, int(n * 0.8), font="title", fill=0.95)
        h, w = m.shape
        p = np.s_[int(py - h / 2):int(py - h / 2) + h, int(px - w / 2):int(px - w / 2) + w]
        c[p] = tk.blend(c[p], ink, m)
    return np.dstack([c, r < 0.99])


SIGNS = (       # title, line below, colour
    ("BERN 1905", "One twin stays here. The other one drives.", (0.55, 0.10, 0.10)),
    ("LIGHT CLOCKS", "Up and down. For you it is a longer way: your clock ticks slower.", (0.10, 0.22, 0.48)),
    ("LADDER 26 m, BARN 18 m", "It fits if it is fast. Both doors close at once. For whom?", (0.44, 0.24, 0.10)),
    ("RED LIGHT", "Green? You drive at 0.2 c. Dark? Over 0.5 c: ultraviolet. Fine: 100 francs.", (0.10, 0.12, 0.16)),
    ("TRAIN AND LIGHTNING", "Both ends are struck at the same time. Do you agree?", (0.12, 0.34, 0.24)),
    ("GEDANKENRING", "START AND FINISH", (0.10, 0.12, 0.30)))


@kept(SIGNS)
def signs_picture(width=1536, row=256):
    out = []
    for title, line, back in SIGNS:
        c = np.broadcast_to(np.array(back), (row, width, 3)).copy()
        c[12:164, 20:-20] = tk.text_picture(title, width - 40, 152, (1.0, 0.95, 0.80), back, font="title", fill=0.94)
        c[164:240, 20:-20] = tk.text_picture(line, width - 40, 76, (1.0, 1.0, 1.0), back, fill=0.88, bold=0.02)
        c[:7], c[-7:], c[:, :7], c[:, -7:] = ((0.95, 0.78, 0.30),) * 4
        out.append(c)
    return np.concatenate(out)


@kept()
def spectrum_picture(width=1024, height=256):
    """Panel of the red light: a scale from 50 to 5000 nm, as in thought_experiments.cpp."""
    u, v = tk.grid(width, height)
    nm = 50 * 100 ** np.clip((u - 0.05) / 0.90, 0, 1)
    steps = ((380, (0.35, 0, 0.6)), (420, (0.45, 0, 1)), (460, (0.05, 0.15, 1)), (490, (0, 0.85, 1)), (530, (0.05, 1, 0.1)),
             (580, (1, 0.9, 0)), (610, (1, 0.42, 0)), (640, (1, 0.04, 0.02)), (780, (0.45, 0, 0)))
    x = np.array([s[0] for s in steps], float)
    light = np.stack([np.interp(nm, x, [s[1][k] for s in steps]) for k in range(3)], -1)
    dark = np.array([0.035, 0.035, 0.05])
    bar = (np.abs(v - 0.42) < 0.16) & (np.abs(u - 0.5) < 0.45)
    seen = bar & (nm > 380) & (nm < 780)
    c = np.where(seen[..., None], light * 0.75, np.where(bar[..., None], (0.10, 0.10, 0.13), dark))
    for text, a, b in (("ULTRAVIOLET", 60, 350), ("INFRARED", 850, 4600)):
        i, j = (int(width * (0.05 + 0.9 * math.log(q / 50) / math.log(100))) for q in (a, b))
        c[int(height * 0.32):int(height * 0.52), i:j] = tk.text_picture(text, j - i, int(height * 0.52) - int(height * 0.32), (0.65, 0.65, 0.72), (0.10, 0.10, 0.13), fill=0.8)
    c[int(height * 0.68):int(height * 0.94)] = tk.text_picture("YOU SEE THIS COLOUR", width, int(height * 0.94) - int(height * 0.68), (0.95, 0.95, 0.95), dark, font="title", fill=0.8)
    return c


ORDERS = ("FRONT WAS FIRST", "AT THE SAME TIME", "BACK WAS FIRST")


@kept(ORDERS)
def order_picture(width=768, row=128):
    dark = (0.05, 0.06, 0.09)
    c = np.broadcast_to(np.array(dark), (row * 4, width, 3)).copy()
    c[10:row - 10] = tk.text_picture("WHICH LIGHTNING, FOR YOU?", width, row - 20, (1, 0.9, 0.5), dark, font="title", fill=0.92)
    u, v = tk.grid(width, row)
    for i, text in enumerate(ORDERS):
        r = np.s_[row * (i + 1):row * (i + 2)]
        c[r][:, int(width * 0.22):] = tk.text_picture(text, width - int(width * 0.22), row, (0.92, 0.92, 0.92), dark, fill=0.8, bold=0.03)
        c[r][np.hypot((u - 0.11) * width, (v - 0.5) * row) < row * 0.34] = (0.14, 0.14, 0.16)
    return c


# The parts of the train in its picture: wall of a wagon, engine, dark, red, gold
def train_picture(size=512):
    u, v = tk.grid(size)
    c = np.broadcast_to(np.array([0.10, 0.30, 0.20]), (size, size, 3)).copy()
    top = v < 0.5
    w = v * 2
    x = u * 5 % 1
    window = (np.abs(x - 0.5) < 0.34) & (w > 0.24) & (w < 0.62)
    c[top & (w < 0.14)] = (0.86, 0.82, 0.70)
    c[top & (np.abs(w - 0.72) < 0.012) | top & (np.abs(w - 0.92) < 0.012)] = (0.92, 0.76, 0.32)
    c[top & (np.abs(x - 0.5) < 0.37) & (w > 0.21) & (w < 0.65)] = (0.88, 0.78, 0.50)
    c[top & window] = (0.96, 0.86, 0.58)
    c[top & window & (np.hypot((x - 0.5) * 2.4, (w - 0.60) * 2.6) < 0.42)] = (0.22, 0.16, 0.14)       # people
    for k, color in enumerate(((0.07, 0.07, 0.08), (0.62, 0.10, 0.08), (0.90, 0.72, 0.28), (0.30, 0.31, 0.33))):
        c[~top & ((u * 4).astype(int) == k)] = color
    return c


def swatch(k):
    a, b = k / 4 + 0.05, k / 4 + 0.20
    return ((a, 0.6), (b, 0.6), (b, 0.9), (a, 0.9))


def materials(t):
    t.material("fronts", fronts_picture(), jpeg=True)
    t.material("office", office_picture(), jpeg=True)
    c, flat = sandstone_picture()
    t.material("sandstone", c, normal=tk.normal_map(flat, 2), jpeg=True)
    t.material("signs", signs_picture(), glow=0.12, jpeg=True)
    t.material("dial_road", dial_picture((0.07, 0.13, 0.36), (0.98, 0.94, 0.80)), kind="cut", glow=0.10)
    t.material("dial_you", dial_picture((0.45, 0.07, 0.07), (0.98, 0.94, 0.80)), kind="cut", glow=0.10)
    t.material("gold", (0.95, 0.74, 0.26), smooth=0.6, metal=0.5, glow=0.15)
    t.material("spectrum", spectrum_picture(), glow=0.18)
    t.material("order", order_picture(), glow=0.12)
    t.material("train", train_picture(), smooth=0.4, glow=0.05)
    t.material("black", (0.05, 0.05, 0.06), smooth=0.4)
    t.material("dark", (0.10, 0.10, 0.12))
    t.material("mirror", (0.86, 0.92, 0.98), smooth=0.95, metal=0.9)
    t.material("glass", np.broadcast_to(np.array([0.70, 0.86, 1.0, 0.16]), (8, 8, 4)).copy(), kind="blend")
    t.material("yellow", (0.98, 0.76, 0.06), smooth=0.4, glow=0.10)
    u, v = tk.grid(128)
    stripe = ((u + v) * 5 % 1 < 0.5)[..., None]
    t.material("door", np.where(stripe, (0.88, 0.12, 0.08), (0.96, 0.94, 0.88)), glow=0.10)
    cross = (np.abs(u - 0.5) < 0.09) & (np.abs(v - 0.5) < 0.30) | (np.abs(v - 0.5) < 0.09) & (np.abs(u - 0.5) < 0.30)
    t.material("flag", np.where(cross[..., None], (1, 1, 1), (0.86, 0.06, 0.08)), double=True)
    n = tk.noise(256, 40, 3, 6)
    t.material("gravel", tk.blend((0.33, 0.30, 0.27), (0.62, 0.58, 0.53), n), normal=tk.normal_map(n, 6))
    t.material("hay", np.array([0.85, 0.68, 0.32]) * (0.65 + 0.5 * tk.noise(128, 24, 3, 2))[..., None])


def railway(road):
    """The ends of the railway, straight and with one slope."""
    out = []
    for s in TRAIN:
        p = road.at(s, TRAIN_SIDE)
        out.append(np.array([p[0], road.at(s)[1] + 0.6, p[2]]))
    return out


# --------------------------------------------------------------------------- #
# Things
# --------------------------------------------------------------------------- #
def house(kind, width, deep, height=13.4, back=True):
    """A house of the old town, whose front is at z = 0 and looks to -z."""
    a, b = kind / 6 + 0.002, (kind + 1) / 6 - 0.002
    m = tk.Mesh("fronts").quad((-width / 2, height, 0), (width / 2, height, 0), (width / 2, 0, 0), (-width / 2, 0, 0),
                               ((a, 0.0), (b, 0.0), (b, 1), (a, 1)), (4, 4))
    plain = tk.box((width, height + 2.5, deep), (0, -2.5, deep / 2), "sandstone", 4, "lrf" if back else "lr", max_edge=5)
    roof = tk.Mesh("roof")
    out, top, eave = 1.1, height + 0.55 * deep, height - 0.45
    for s in (0, 1):
        z0, z1 = (-out, deep / 2) if s == 0 else (deep + out, deep / 2)
        x = width / 2 + 0.05
        q = [(-x, top, z1), (x, top, z1), (x, eave, z0), (-x, eave, z0)]
        if s:
            q = [q[1], q[0], q[3], q[2]]
        roof.quad(*q, ((0, 0), (width / 4, 0), (width / 4, 2), (0, 2)), (3, 2))
    under = tk.Mesh("wood").quad((-width / 2, height - 0.02, 0), (width / 2, height - 0.02, 0), (width / 2, eave, -out), (-width / 2, eave, -out), ((0, 0), (3, 0), (3, 1), (0, 1)))
    gable = tk.Mesh("sandstone")
    for s in (-1, 1):
        x = s * width / 2
        gable.add([(x, height, 0), (x, top - 0.05, deep / 2), (x, height, deep)], [s, 0, 0], [(0, 0), (1, -1), (2, 0)], [(0, 1, 2)] if s > 0 else [(0, 2, 1)])
        gable.add([(x, height, 0), (x, top - 0.05, deep / 2), (x, height, deep)], [s, 0, 0], [(0, 0), (1, -1), (2, 0)], [(0, 2, 1)] if s > 0 else [(0, 1, 2)])
    more = [tk.box((0.9, 2.6, 0.9), (width * 0.25, top - 2.2, deep * 0.62), "sandstone", 2, "lrfbt")]
    if width > 11:          # dormer
        for x in (-width * 0.24, width * 0.12):
            more.append(tk.box((1.5, 1.7, 2.4), (x, height + 0.9, 1.9), "sandstone", 3, "lrb"))
            more.append(tk.box((0.9, 1.0, 0.1), (x, height + 1.2, 0.68), "black", 1, "b"))
            more.append(tk.box((2.0, 0.16, 3.0), (x, height + 2.6, 1.8), "roof", 3))
    return [m, plain, roof, under, gable] + more


def tower():
    """The clock tower, with an arch over the road. Its middle is the origin."""
    wide, deep, high, arch, spring = 25.0, 9.0, 27.0, 8.1, 6.2
    a = np.linspace(math.pi, 0, 17)
    curve = [(arch * math.cos(x), spring + 3.2 * math.sin(x)) for x in a]
    outline = [(-wide / 2, -3), (-wide / 2, 12), (wide / 2, 12), (wide / 2, -3), (arch, -3)] + curve[::-1] + [(-arch, -3)]
    out = [tk.extrude(outline, deep, "sandstone", 4)]
    out.append(tk.box((wide, high - 12, deep), (0, 12, 0), "sandstone", 4, "lrfb", max_edge=4))
    for y, more in ((11.6, 0.8), (high - 0.6, 1.4)):
        out.append(tk.box((wide + more, 0.7, deep + more), (0, y, 0), "sandstone", 3))
    # Roof: steep, with a small turret
    def pyramid(w0, d0, y0, w1, d1, y1, material="roof"):
        m = tk.Mesh(material)
        p = lambda x, z, w, d, y: (x * w / 2, y, z * d / 2)
        for (x0, z0), (x1, z1) in (((-1, -1), (1, -1)), ((1, -1), (1, 1)), ((1, 1), (-1, 1)), ((-1, 1), (-1, -1))):
            m.quad(p(x0, z0, w1, d1, y1), p(x1, z1, w1, d1, y1), p(x1, z1, w0, d0, y0), p(x0, z0, w0, d0, y0), ((0, 0), (4, 0), (4, 3), (0, 3)), (3, 3))
        return m
    out.append(pyramid(wide + 2.4, deep + 2.4, high, 6.5, 3.6, high + 11))
    out.append(tk.box((5.0, 3.6, 3.4), (0, high + 10.6, 0), "wood", 2, "lrfb"))
    out.append(pyramid(6.4, 4.6, high + 14.0, 0.05, 0.05, high + 23))
    out.append(tk.sphere(0.45, "gold", 10, 6).moved(tk.matrix((0, high + 23.2, 0))))
    for side in (1, -1):
        front = tk.turned((0, 0, 0), 0 if side > 0 else 180)
        for x, name, text in ((-5.9, "dial_road", 0), (5.9, "dial_you", 1)):
            q = tk.Mesh(name).quad((x - 4.6, 23.6, -deep / 2 - 0.14), (x + 4.6, 23.6, -deep / 2 - 0.14), (x + 4.6, 14.4, -deep / 2 - 0.14), (x - 4.6, 14.4, -deep / 2 - 0.14), cuts=(4, 4))
            out.append(q.moved(front))
            v0 = text * 0.5
            out.append(tk.Mesh("names").quad((x - 3.6, 14.1, -deep / 2 - 0.45), (x + 3.6, 14.1, -deep / 2 - 0.45), (x + 3.6, 12.4, -deep / 2 - 0.45), (x - 3.6, 12.4, -deep / 2 - 0.45),
                                             ((0, v0), (1, v0), (1, v0 + 0.5), (0, v0 + 0.5)), (3, 1)).moved(front))
        out.append(tk.panel(9.0, 1.4, "chequer", ((0, 0), (1, 0), (1, 1), (0, 1))).moved(front @ tk.matrix((0, 9.7, -deep / 2 - 0.12))))
    return out


def hand(length, wide):
    """Points upwards, and is seen from -z."""
    return tk.extrude([(-wide, -length * 0.18), (wide, -length * 0.18), (wide * 0.6, length * 0.75), (wide * 1.7, length * 0.75), (0, length), (-wide * 1.7, length * 0.75), (-wide * 0.6, length * 0.75)], 0.08, "gold")


def gantry(t, road, gap, s, mesh=None, sign=None, lift=7.2, high=2.6, wide=15.0, back=False):
    """Two posts, and a sign over the road."""
    half = 6 + gap[road.index(s)] + 0.9
    for side in (-1, 1):
        t.add(tk.box((0.36, lift + high + 3.4, 0.36), (0, -3, 0), "steel", 2, "lrfb").moved(road.matrix(s, side * half)))
        a, b = road.at(s, side * half, lift - 1.6), road.at(s, side * (half - 1.7), lift + 0.2)
        t.add(beam(a, b, 0.14, "steel"))
    for y in (lift - 0.15, lift + high + 0.25):
        t.add(beam(road.at(s, -half, y), road.at(s, half, y), 0.24, "steel"))
    if sign is not None:
        n = len(SIGNS)
        uv = ((0, sign / n + 0.001), (1, sign / n + 0.001), (1, (sign + 1) / n - 0.001), (0, (sign + 1) / n - 0.001))
        q = tk.panel(wide, high, "signs", uv, (8, 2))
        t.add(q.moved(road.matrix(s - 0.2, 0, lift)))
        if back:
            t.add(q.moved(road.matrix(s + 0.2, 0, lift, back=True)))
        else:
            t.add(tk.panel(wide, high, "steel", cuts=(6, 1)).moved(road.matrix(s + 0.2, 0, lift, back=True)))


def experiment(kind, children=(), **more):
    text = lambda v: tk.fmt(v) if np.ndim(v) else str(v)
    line = f'  <thought-experiment type="{kind}" ' + " ".join(f'{k.replace("_", "-")}="{text(v)}"' for k, v in more.items())
    return "\n".join([line + ">", *("    " + c for c in children), "  </thought-experiment>"]) if children else line + "/>"


# --------------------------------------------------------------------------- #
class Clear:
    """Where nothing may stand: the road, and places that are taken."""

    def __init__(self, road):
        self.p = road.p[::2, [0, 2]]
        self.taken = []

    def road(self, x, z):
        return np.hypot(self.p[:, 0] - x, self.p[:, 1] - z).min()

    def take(self, x, z, r):
        self.taken.append((x, z, r))

    def __call__(self, x, z, road, other=0.0):
        return self.road(x, z) > road and all((x - a) ** 2 + (z - b) ** 2 > (r + other) ** 2 for a, b, r in self.taken)


def far_spruce(rings, sides, seed):
    """A spruce of 10 m with few polygons. Each skirt reaches into the next one, so that its top doesn't float."""
    rng = np.random.default_rng(seed)
    m = tk.Mesh("spruce")
    a = np.linspace(0, 2 * math.pi, sides + 1) + rng.uniform(0, 1)
    ring = lambda r, y: np.stack([np.sin(a) * r, np.full(sides + 1, y), np.cos(a) * r], 1)
    out, i, n = tk.unit(ring(1.0, 0.0)), np.arange(sides), sides + 1
    tri = np.concatenate([np.stack([i, i + n + 1, i + 1], 1), np.stack([i, i + n, i + n + 1], 1)])
    for k in range(rings):
        low = 0.9 + 6.2 * k / rings
        high = 10.0 if k == rings - 1 else low + 6.2 / rings + 2.2
        u = np.linspace(0, 1.5, n) + k * 0.37
        m.add(np.concatenate([ring(0.06, high), ring(2.5 * (1 - 0.62 * k / rings), low)]),
              np.concatenate([tk.unit(out + [0, 1.2, 0]), tk.unit(out + [0, 0.5, 0])]),
              np.concatenate([np.stack([u, 0 * u], 1), np.stack([u, 0 * u + 1], 1)]), tri,
              np.concatenate([np.full((n, 3), 0.9), np.full((n, 3), 1.05)]))
    return m


def build(t, road, gap, hills, rails, fast=False):
    rng = np.random.default_rng(12)
    clear = Clear(road)
    ground = lambda x, z: float(hills(np.array([float(x)]), np.array([float(z)]))[0])
    source = tk.TRACKS / "wormhole_worlds"

    def model(name):
        """One of the models that Wormhole uses, too. Copied, with its picture."""
        file = f"wormhole_worlds_m_{name}"
        for end in (".spm", ".jpg", "_g.png"):
            if (source / (file + end)).exists():
                t.files[file + end] = lambda p, e=end: shutil.copy(source / (file + e), p)
        a = {"name": file + ".jpg", "shader": "solid", "ignore": "Y"}
        if (source / (file + "_g.png")).exists():
            a["gloss-map"] = file + "_g.png"
        t._material(a)
        return file + ".spm"

    def level(s, lateral, lift=0.0, turn=0.0):
        """Upright, next to the road at its height; turn 0 faces drivers."""
        f = road.frame(s % road.length)[1][:, 2] * [1, 0, 1]
        p = road.at(s % road.length, lateral)
        return tk.matrix((p[0], p[1] + lift, p[2]), f) @ tk.turned((0, 0, 0), turn)

    def put(parts, matrix):
        t.add(*(m.moved(matrix) for m in parts))

    bern(t, road, gap, clear, rng, level, put)
    light_clocks(t, road, gap, clear, level, put)
    ladder(t, road, gap, clear, level)
    red_light(t, road, gap)
    train(t, road, gap, rails, clear, level)
    land(t, road, gap, clear, rng, ground, model, level, fast)


def bern(t, road, gap, clear, rng, level, put):
    names = np.concatenate([tk.text_picture(x, 512, 120, (1, 0.9, 0.6), (0.12, 0.10, 0.09), font="title", fill=0.8) for x in ("BERN", "YOU")])
    t.material("names", names, glow=0.12)
    # Start line and its gantry
    line = tk.Mesh("chequer").quad(*(road.at(a % road.length, b, 0.02) for a, b in ((0.8, -5.6), (0.8, 5.6), (-0.8, 5.6), (-0.8, -5.6))), cuts=(4, 1))
    t.add(line)
    gantry(t, road, gap, road.length - 34, sign=0)
    gantry(t, road, gap, 1.5, sign=5, lift=6.6, high=2.0, wide=12.0)

    at = level(TOWER, 0)
    put(tower(), at)
    second = t.model("second", hand(4.0, 0.10))
    minute = t.model("minute", hand(2.7, 0.20), tk.cylinder(0.32, 0.16, "gold", 10).moved(tk.matrix((0, 0, 0), (0, 1, 0), (0, 0, 1))))
    for side in (1, -1):
        front = at @ tk.turned((0, 0, 0), 0 if side > 0 else 180)
        for x, shows in ((-5.9, "road"), (5.9, "driver")):
            p = front @ np.array([x, 19.0, -4.5 - 0.3, 1])
            t.scene.append(experiment("clock", xyz=p[:3], forward=front[:3, 2], second=second, minute=minute, shows=shows))

    # Street clocks, all synchronised: those far away are late, because their light is
    clock = [tk.cylinder(0.14, 5.0, "black", 8), tk.cylinder(0.3, 0.8, "black", 8)]
    for z in (-0.2, 0.2):
        q = tk.Mesh("dial_road").quad((-0.95, 7.0, z), (0.95, 7.0, z), (0.95, 5.1, z), (-0.95, 5.1, z))
        clock.append(q if z < 0 else q.moved(tk.turned((0, 0, 0), 180)))
    clock.append(tk.cylinder(1.02, 0.36, "black", 20).moved(tk.matrix((0, 6.05, -0.18), (0, 1, 0), (0, 0, 1))))
    small, short = t.model("second_s", hand(0.82, 0.035)), t.model("minute_s", hand(0.55, 0.06))
    for s, side in ((-28, -1), (14, 1), (84, -1), (122, 1), (336, 1), (700, -1), (1100, 1), (1580, -1), (1850, 1), (2050, 1), (2460, -1), (2900, -1), (3280, 1), (3440, -1)):
        lateral = side * (6 + gap[road.index(s % road.length)] + 1.4)
        m = level(s, lateral)
        put(clock, m)
        clear.take(m[0, 3], m[2, 3], 3)
        p = m @ np.array([0, 6.05, -0.26, 1])
        t.scene.append(experiment("clock", xyz=p[:3], forward=m[:3, 2], second=small, minute=short, shows="road"))

    # Houses on both sides, with their fronts to the road
    kind, built = 0, False
    for side in (-1, 1):
        s = TOWN_FROM
        while s < TOWN_TO:
            office = side > 0 and 60 < s + 21 < 125 and not built
            width = 42.0 if office else rng.uniform(9.5, 13.5)
            middle = s + width / 2
            if abs(middle - TOWER) < width / 2 + 5.5 and not office:       # the tower stands here
                s = TOWER + 5.6
                continue
            m = level(middle, side * 17.0, -0.35, 90 * side)
            if office:
                built = True
                put(patent_office(), m)
                clear.take(*(m @ np.array([0, 0, 9, 1]))[[0, 2]], 26)
            else:
                deep = rng.uniform(10, 13)
                put(house(kind % 6, width - 0.05, deep, rng.uniform(12.4, 14.6)), m)
                clear.take(*(m @ np.array([0, 0, 6, 1]))[[0, 2]], 11)
                kind += rng.integers(1, 5)
            s += width
        # Lamps with flags
        for s in np.arange(TOWN_FROM + 6, TOWN_TO, 23.0):
            if abs(s - TOWER) < 8:
                continue
            m = level(s, side * 10.6)
            put([tk.cylinder(0.09, 5.6, "black", 6), tk.box((0.08, 0.08, 2.0), (0, 5.3, -0.9), "black"),
                 tk.sphere(0.24, "gold", 8, 5).moved(tk.matrix((0, 5.8, 0))),
                 tk.Mesh("flag").quad((0, 5.25, -0.35), (0, 5.25, -1.85), (0, 3.75, -1.85), (0, 3.75, -0.35), cuts=(2, 2))], m @ tk.turned((0, 0, 0), 90 * side))
        for s in np.arange(TOWN_FROM, TOWN_TO, 0.9):
            if rng.random() < 0.5 and abs(s - TOWER) > 6:
                m = level(s, side * rng.uniform(10.6, 14.0), 0.08, 90 * side + rng.uniform(-20, 20))
                t.add(person(rng.integers(8), rng.uniform(1.7, 2.0)).moved(m))


TOWN_FROM, TOWN_TO = -58.0, 126.0


def patent_office():
    w, d, h = 42.0, 15.0, 17.5
    out = [tk.Mesh("office").quad((-w / 2, h, 0), (w / 2, h, 0), (w / 2, 0, 0), (-w / 2, 0, 0), cuts=(12, 5)),
           tk.box((w, h + 2.5, d), (0, -2.5, d / 2), "sandstone", 4, "lrf", max_edge=5),
           tk.box((w + 1.4, 0.7, d + 1.4), (0, h, d / 2), "sandstone", 3)]
    roof = tk.Mesh("roof")
    y0, y1, a = h + 0.7, h + 6.5, 5.5
    p = {k: np.array(v, float) for k, v in dict(a=(-w / 2, y0, 0), b=(w / 2, y0, 0), c=(w / 2, y0, d), d=(-w / 2, y0, d), e=(-w / 2 + a, y1, d / 2), f=(w / 2 - a, y1, d / 2)).items()}
    roof.quad(p["e"], p["f"], p["b"], p["a"], ((1, 0), (9, 0), (10, 2), (0, 2)), (10, 2))
    roof.quad(p["f"], p["e"], p["d"], p["c"], ((1, 0), (9, 0), (10, 2), (0, 2)), (10, 2))
    for q in (("f", "c", "b"), ("e", "a", "d")):
        tri = np.array([p[k] for k in q])
        n = np.cross(tri[1] - tri[0], tri[2] - tri[0])
        roof.add(tri, tk.unit(n), [(0.5, 0), (4, 2), (0, 2)], [(0, 1, 2)])
        if n[1] < 0:
            raise ValueError("roof")
    out.append(roof)
    gable = [(-6.5, 0), (6.5, 0), (0, 3.6)]
    out.append(tk.extrude(gable, 1.2, "sandstone", 3).moved(tk.matrix((0, h + 0.7, 0.2))))
    for x in (-5.4, -2.6, 2.6, 5.4):
        out.append(tk.cylinder(0.55, 11.5, "sandstone", 12, 0.46).moved(tk.matrix((x, 5.0, -1.0))))
    out.append(tk.box((13.4, 5.2, 2.0), (0, -0.2, -0.95), "sandstone", 3))
    out.append(tk.box((13.4, 1.0, 2.0), (0, 16.4, -0.95), "sandstone", 3))
    out.append(tk.box((2.6, 4.2, 0.1), (0, 0.2, -2.0), "wood", 2, "b"))
    pole = [tk.cylinder(0.08, 7.0, "steel", 6).moved(tk.matrix((0, h + 4, 0.2))),
            tk.Mesh("flag").quad((0.1, h + 10.8, 0.2), (3.1, h + 10.6, 0.5), (3.1, h + 7.6, 0.5), (0.1, h + 7.8, 0.2), cuts=(3, 2))]
    return out + pole


def light_clocks(t, road, gap, clear, level, put):
    gantry(t, road, gap, CLOCKS[0] - 14, sign=1)
    high = 6.0
    disc = lambda y, up: tk.cylinder(1.05, 0.22, "mirror", 16).moved(tk.matrix((0, y, 0)))
    parts = [tk.cylinder(1.5, 1.6, "stone", 12, 1.3, tile=2).moved(tk.matrix((0, -0.8, 0))), disc(0.8, 1), disc(0.8 + 0.22 + high, -1),
             tk.cylinder(1.12, 0.5, "gold", 16).moved(tk.matrix((0, 1.24 + high, 0))),
             tk.sphere(0.35, "gold", 10, 6).moved(tk.matrix((0, 1.9 + high, 0)))]
    for a in (0.8, 2.37, 3.94, 5.5):
        parts.append(tk.cylinder(0.05, high, "gold", 6).moved(tk.matrix((0.98 * math.sin(a), 1.02, 0.98 * math.cos(a)))))
    for i, s in enumerate(CLOCKS):
        side = -1 if i % 2 else 1
        m = level(s, side * (6 + gap[road.index(s)] + 1.8))
        put(parts, m)
        clear.take(m[0, 3], m[2, 3], 5)
        t.scene.append(experiment("light-clock", xyz=m[:3, 3] + [0, 1.02, 0], height=high))


def ladder(t, road, gap, clear, level):
    gantry(t, road, gap, LADDER[0] - 42, sign=2)
    a, b = (road.at(s) + np.array([0, 9.0, 0]) for s in LADDER)
    d = tk.unit(b - a)
    way = np.linalg.norm(b - a)
    middle = float((road.at(BARN) - a) @ d)
    centre = a + d * middle
    side = tk.unit(np.cross([0, 1, 0], d))
    up = np.cross(d, side)
    here = tk.matrix(centre, d)                 # the ladder passes through its origin
    drop = centre[1] - road.at(BARN)[1]         # the road is this far below

    # The barn: the road leads through it, and the ladder through its loft
    w, long_, floor, eave, ridge = 12.5, BARN_LENGTH, -1.6, 2.4, 7.8
    foot = -drop - 3
    wood = []
    for z, back in ((-long_ / 2, False), (long_ / 2, True)):
        wall = [tk.extrude([(-w, foot), (-9.6, foot), (-9.6, floor), (-w, floor)], 0.3, "wood", 2.5),
                tk.extrude([(9.6, foot), (w, foot), (w, floor), (9.6, floor)], 0.3, "wood", 2.5),
                tk.extrude([(-w, floor), (-1.5, floor), (-1.5, 1.3), (-w, 1.3)], 0.3, "wood", 2.5),
                tk.extrude([(1.5, floor), (w, floor), (w, 1.3), (1.5, 1.3)], 0.3, "wood", 2.5),
                tk.extrude([(-w, 1.3), (w, 1.3), (w, eave), (0, ridge), (-w, eave)], 0.3, "wood", 2.5)]
        wood += [m.moved(tk.matrix((0, 0, z))) for m in wall]
        for x in (-1.6, 1.6):
            wood.append(tk.box((0.25, 3.1, 0.5), (x, floor, z), "stone", 1))
    for x in (-w, w):
        wood.append(tk.box((0.3, eave - foot, long_), (x, foot, 0), "wood", 2.5, max_edge=4))
    wood.append(tk.box((2 * w, 0.25, long_ - 0.3), (0, floor - 0.25, 0), "wood", 2.5, "td", max_edge=3))
    for z in np.linspace(-long_ / 2 + 2, long_ / 2 - 2, 5):
        wood.append(tk.box((2 * w, 0.35, 0.3), (0, floor - 0.6, z), "bark", 2, "fbd"))
    roof = tk.Mesh("roof")
    x, z, y = w + 1.3, long_ / 2 + 1.0, eave - 0.55
    roof.quad((0, ridge + 0.2, z), (0, ridge + 0.2, -z), (-x, y, -z), (-x, y, z), ((0, 0), (5, 0), (5, 4), (0, 4)), (6, 4))
    roof.quad((0, ridge + 0.2, -z), (0, ridge + 0.2, z), (x, y, z), (x, y, -z), ((0, 0), (5, 0), (5, 4), (0, 4)), (6, 4))
    t.add(roof.moved(here), roof.flipped().using("wood").moved(here), *(m.moved(here) for m in wood))
    clear.take(centre[0], centre[2], 17)

    # Rails, trestles over the road, and a shed at both ends
    for x in (-0.75, 0.75):
        t.add(tk.sweep(tk.Path3(np.linspace(a - d * 2, b + d * 2, 60) + side * x, False, 0.2), [(1, 0, -0.42), (1, 0, -0.62), (-1, 0, -0.62), (-1, 0, -0.42), (1, 0, -0.42)][::-1], "steel", v=2, smooth=1))
    for q in np.arange(8, way - 4, 17.0):
        if abs(q - middle) < long_ / 2 + 2:
            continue
        p = a + d * q
        s = road.nearest(p[None])[0][0]
        half = 6 + gap[road.index(s)] + 0.9 + 0.4 + np.linalg.norm((p - road.at(s))[[0, 2]])
        m = tk.matrix(p, d)
        low = p[1] - road.at(s)[1]
        t.add(tk.box((2 * half, 0.35, 0.3), (0, -1.0, 0), "wood", 2).moved(m))
        for x in (-1, 1):
            t.add(tk.box((0.4, low + 2.5, 0.4), (x * half, -low - 3, 0), "wood", 2, "lrfb").moved(m), beam(*((m @ np.array([x * h, y, 0, 1]))[:3] for h, y in ((half, -3.2), (half - 2.6, -0.9))), 0.22, "wood"))
    for p, out in ((a, -1), (b, 1)):
        m = tk.matrix(p + d * out * 1.9, d)
        shed = [tk.box((3.4, 0.2, 5.0), (0, -1.0, 0), "wood", 2), tk.box((0.2, 2.6, 5.0), (-1.7, -0.9, 0), "wood", 2), tk.box((0.2, 2.6, 5.0), (1.7, -0.9, 0), "wood", 2),
                tk.box((3.4, 2.6, 0.2), (0, -0.9, out * 2.4), "wood", 2), tk.box((3.0, 2.2, 0.1), (0, -0.7, -out * 0.2), "black"), tk.box((4.2, 0.25, 5.6), (0, 1.7, 0), "roof", 2)]
        t.add(*(k.moved(m) for k in shed))
        s = road.nearest((p + d * out * 1.9)[None])[0][0]
        half = 6 + gap[road.index(s)] + 0.9
        low = p[1] - road.at(s)[1]
        t.add(tk.box((2 * half, 0.4, 0.4), (0, -1.4, 0), "wood", 2).moved(m))
        for x in (-1, 1):
            t.add(tk.box((0.5, low + 2.0, 0.5), (x * half, -low - 3, 0), "wood", 2, "lrfb").moved(m))

    # The ladder, in pieces of 2 m. It leans, so that it is seen from below and from the side
    piece = tk.Mesh("yellow")
    for x in (-0.62, 0.62):
        piece.join(tk.box((0.14, 0.20, 2.0), (x, -0.1, 0), "yellow"))
    for z in (-0.67, 0.0, 0.67):
        piece.join(tk.box((1.24, 0.10, 0.12), (0, -0.05, z), "yellow"))
    lean = np.eye(4)
    k = math.radians(24)
    lean[:2, :2] = [[math.cos(k), -math.sin(k)], [math.sin(k), math.cos(k)]]
    piece = t.model("ladder", piece.moved(lean))
    door = t.model("barn_door", tk.box((2.9, 2.85, 0.12), (0, -1.55, 0), "door"))
    n = round(LADDER_LENGTH / 2)
    parts = [f'<part model="{piece}" at="{(i - (n - 1) / 2) * 2:.2f}" length="2"/>' for i in range(n)]
    parts += [f'<door model="{door}" xyz="{tk.fmt(centre + d * z)}" drop="2.7"/>' for z in (-long_ / 2 + 0.35, long_ / 2 - 0.35)]
    t.scene.append(experiment("runner", parts, **{"from": a, "to": b}, beta=0.9, length=LADDER_LENGTH, pause=1.5, count=2))


def red_light(t, road, gap):
    gantry(t, road, gap, RED - 105, sign=3)
    gantry(t, road, gap, RED, lift=6.6, high=6.4)
    m = road.matrix(RED - 0.3, 0, 6.6)
    t.add(tk.panel(11.0, 2.75, "spectrum", cuts=(6, 2)).moved(m), tk.panel(11.0, 2.75, "steel").moved(road.matrix(RED + 0.3, 0, 6.6, back=True)))
    lamp = [tk.box((3.8, 3.7, 0.8), (0, 2.85, 0.5), "black", max_edge=2), tk.cylinder(1.45, 0.5, "black", 24).moved(tk.matrix((0, 4.7, 0.2), (0, 1, 0), (0, 0, 1))),
            tk.torus(1.45, 0.12, "gold", 24, 6).moved(tk.matrix((0, 4.7, -0.3)))]
    t.add(*(k.moved(m) for k in lamp))
    at = lambda x, y, z: (m @ np.array([x, y, z, 1]))[:3]
    t.scene.append(experiment("traffic-light", xyz=at(0, 4.7, -0.7), radius=1.3, wavelength=650,
                              scale_from=at(-4.95, 1.6, -0.15), scale_to=at(4.95, 1.6, -0.15)))
    # The speed camera of the physics police
    box = [tk.cylinder(0.12, 3.4, "steel", 8), tk.box((0.9, 0.7, 0.8), (0, 3.2, 0), "black"), tk.cylinder(0.24, 0.3, "mirror", 12).moved(tk.matrix((0, 3.55, -0.65), (0, 0, 1), (0, 1, 0)) @ tk.matrix((0, 0, 0), (0, 1, 0), (0, 0, 1)))]
    p = road.matrix(RED - 9, 6 + gap[road.index(RED - 9)] + 0.9)
    t.add(*(k.moved(p) for k in box))


def train(t, road, gap, rails, clear, level):
    gantry(t, road, gap, TRAIN[0] - 6, sign=4)
    a, b = rails
    d = tk.unit(b - a)
    way = np.linalg.norm(b - a)
    side = tk.unit(np.cross([0, 1, 0], d))
    line = tk.Path3(np.linspace(a - d * 6, b + d * 6, 140), False, 5.0)
    t.add(tk.sweep(line, [(-1, -1.8, -1.6), (-1, 0, -0.12), (1, 0, -0.12), (1, 1.8, -1.6)], "gravel", u=4, v=4))
    for x in (-0.72, 0.72):
        t.add(tk.sweep(tk.Path3(line.p + side * x, False, 0.12), [(-1, 0, -0.1), (-1, 0, 0.12), (1, 0, 0.12), (1, 0, -0.1)], "steel", v=2, smooth=1))
    t.add(tk.copies(tk.box((2.5, 0.16, 0.26), (0, -0.14, 0), "bark", 1, "tlrfb"), [tk.matrix(a + d * q, d) for q in np.arange(-5, way + 5, 0.9)]))
    for q in np.arange(-10, way + 14, 8.0):
        p = a + d * q
        clear.take(p[0], p[2], 9)
    # Tunnels at both ends
    arch = [(3.0 * math.cos(x), 3.0 + 2.6 * math.sin(x)) for x in np.linspace(math.pi, 0, 13)]
    outline = [(-7.5, -2), (-7.5, 8.2), (7.5, 8.2), (7.5, -2), (3.0, -2)] + arch[::-1] + [(-3.0, -2)]
    for p, out in ((a, -1), (b, 1)):
        m = tk.matrix(p, d)
        t.add(tk.extrude(outline, 1.6, "stone", 3).moved(m), tk.box((15.8, 0.7, 2.2), (0, 8.0, 0), "stone", 3).moved(m),
              tk.box((6.4, 6.6, 0.1), (0, -0.6, out * 5.0), "black").moved(m))
        for x in (-3.05, 3.05):
            t.add(tk.box((0.1, 6.2, 5.0), (x, -0.4, out * 2.6), "black").moved(m))
        t.add(tk.box((6.2, 0.1, 5.0), (0, 5.7, out * 2.6), "black").moved(m))

    # An engine and four wagons, measured at rest
    wheel = tk.cylinder(0.48, 0.2, "train", 12)
    wheel = tk.Mesh("train").add(*[*wheel.data[:2], np.full((len(wheel.data[0]), 2), (0.30, 0.75)), wheel.data[3]])
    def axles(m, places, r=1.0):
        for z in places:
            for x in (-0.86, 0.66):
                m.join(wheel.moved(tk.matrix((x, 0.55 * r + 0.1, z), (0, 1, 0), (1, 0, 0), r)))
    side_uv = ((0, 0.0), (1, 0.0), (1, 0.495), (0, 0.495))
    wagon = tk.Mesh("train")
    L = 9.6
    wagon.join(tk.box((2.7, 2.9, L), (0, 1.0, 0), "train", faces="lr", uv=side_uv, max_edge=2.5),
               tk.box((2.7, 2.9, L), (0, 1.0, 0), "train", faces="fb", uv=((0, 0.36), (0.2, 0.36), (0.2, 0.49), (0, 0.49))),
               tk.box((2.4, 0.4, L + 0.7), (0, 0.65, 0), "train", uv=swatch(0)), tk.box((3.0, 0.25, L + 0.4), (0, 3.9, 0), "train", uv=swatch(3)),
               tk.box((1.7, 0.35, L - 0.4), (0, 4.15, 0), "train", uv=swatch(3)))
    axles(wagon, (-3.6, -2.5, 2.5, 3.6))
    engine = tk.Mesh("train")
    def painted(m, k):
        p, n, _, tri, _ = m.data
        return tk.Mesh("train").add(p, n, np.full((len(p), 2), (k / 4 + 0.125, 0.75)), tri)
    boiler = tk.cylinder(1.05, 6.0, "train", 16)
    boiler = boiler.moved(np.array([[1, 0, 0, 0], [0, 0, -1, 2.35], [0, 1, 0, -1.2], [0, 0, 0, 1.0]]))
    engine.join(painted(boiler, 0), tk.box((2.7, 0.35, 10.4), (0, 0.95, 0), "train", uv=swatch(1)),
                tk.box((2.7, 2.6, 2.4), (0, 1.3, -2.2), "train", uv=swatch(0)), tk.box((3.0, 0.2, 3.0), (0, 3.9, -2.3), "train", uv=swatch(3)),
                tk.box((2.5, 1.7, 1.8), (0, 1.3, -4.3), "train", uv=swatch(0)),
                painted(tk.cylinder(0.32, 1.3, "train", 12, 0.45).moved(tk.matrix((0, 3.3, 3.9))), 0), painted(tk.sphere(0.5, "train", 12, 6).moved(tk.matrix((0, 3.3, 1.6))), 2),
                painted(tk.sphere(0.28, "train", 10, 6).moved(tk.matrix((0, 3.5, 4.75))), 2), tk.box((2.6, 0.5, 0.3), (0, 0.7, 5.2), "train", uv=swatch(1)))
    axles(engine, (-4.3, 3.9), 1.0)
    axles(engine, (-2.0, -0.2, 1.6), 1.5)
    engine, wagon = t.model("engine", engine), t.model("wagon", wagon)
    parts = [f'<part model="{engine}" at="{TRAIN_LENGTH / 2 - 5.3:.2f}" length="10.4"/>']
    parts += [f'<part model="{wagon}" at="{TRAIN_LENGTH / 2 - 15.9 - i * 10.4:.2f}" length="10.3"/>' for i in range(4)]
    t.scene.append(experiment("runner", parts, **{"from": a, "to": b}, beta=0.6, length=TRAIN_LENGTH, pause=1.0, strikes=7, count=2))

    # For whom which lightning was first
    s = ORDER
    m = level(s, 6 + gap[road.index(s)] + 4.6, 0, 14)
    t.add(tk.panel(7.5, 5.0, "order", cuts=(4, 4)).moved(m @ tk.matrix((0, 2.0, 0))), tk.panel(7.5, 5.0, "steel").moved(m @ tk.matrix((0, 2.0, 0.1)) @ tk.turned((0, 0, 0), 180)))
    for x in (-3, 3):
        t.add(tk.box((0.3, 9.5, 0.3), (x, -3, 0.3), "steel", 2, "lrfb").moved(m))
    clear.take(m[0, 3], m[2, 3], 6)
    lamp = lambda i: (m @ np.array([-3.75 + 7.5 * 0.11, 2.0 + 5.0 * (1 - (i + 1.5) / 4), -0.25, 1]))[:3]
    t.scene.append(experiment("order", front=lamp(0), same=lamp(1), back=lamp(2), direction=d))


def land(t, road, gap, clear, rng, ground, model, level, fast):
    length = road.length
    beside = lambda s, lateral: road.at(s % length, lateral)

    # ---- a castle, a church, farms, sheep ----
    def stand(name, s, lateral, turn=0.0, scale=1.0, sink=0.4, size=11):
        p = beside(s, lateral)
        if clear.road(p[0], p[2]) < 17:
            print(f"[gedankenring] no room for {name} at {s}")
            return
        t.place(model(name), (p[0], ground(p[0], p[2]) - sink, p[2]), (0, turn, 0), scale)
        clear.take(p[0], p[2], size)
    stand("castle", 2700, 120, 200, 1.5, 6, 42)
    stand("church", 1880, 55, 20, 1.0, 0.6, 13)
    for name, s, lateral, turn in (("house", 1850, 36, 60), ("inn", 1905, 34, 130), ("house", 1925, 62, 200), ("house", 1840, 66, 20),
                                   ("inn", 3030, -42, 140), ("house", 3060, -34, 200), ("house", 3090, -46, 160), ("house", 2990, -62, 120),
                                   ("house", 820, -44, 40), ("inn", 1440, 40, 260)):
        stand(name, s, lateral, turn)
    sheep = model("sheep")
    for s, lateral, count in ((2620, -36, 9), (2560, 34, 8), (1690, 40, 7), (3420, 42, 8), (400, 40, 8)):
        for _ in range(count):
            p = beside(s + rng.uniform(-14, 14), lateral + rng.uniform(-9, 9))
            if clear(p[0], p[2], 17, 0.5):
                t.place(sheep, (p[0], ground(p[0], p[2]), p[2]), (0, rng.uniform(0, 360), 0), rng.uniform(0.9, 1.15))
    bale = tk.cylinder(0.75, 1.3, "hay", 12).moved(tk.matrix((0, 0.72, -0.65), (0, 1, 0), (0, 0, 1)))
    places = []
    for s, lateral, count in ((2700, -40, 9), (2780, 36, 8), (3480, -40, 8), (450, -38, 8), (1330, -40, 6)):
        for _ in range(count):
            p = beside(s + rng.uniform(-22, 22), lateral + rng.uniform(-13, 13))
            if clear(p[0], p[2], 18, 1):
                places.append(tk.turned((p[0], ground(p[0], p[2]), p[2]), rng.uniform(0, 360)))
    t.add(tk.copies(bale, places))
    for a, b, lateral in ((2500, 2600, 17), (2640, 2840, -17), (1625, 1690, 18.5), (3330, 3460, 17), (350, 470, -17)):
        q = np.array([beside(s, lateral)[[0, 2]] for s in np.arange(a, b, 3.0)])
        t.add(fence(q, lambda x, z: np.array([ground(i, j) for i, j in zip(x, z)])))

    # ---- advertising, tyres, spectators at the bends ----
    tyre, stacks = tk.cylinder(0.42, 1.05, "tyres", 8), []
    people = []
    for a, b, side in ((548, 606, -1), (1000, 1050, 1), (1062, 1118, -1), (1520, 1590, -1), (1768, 1820, 1), (1975, 2060, -1), (2872, 2905, 1), (2915, 2945, -1), (3165, 3250, -1)):
        for s in np.arange(a, b, 0.86):
            stacks.append(road.matrix(s, side * (6 + gap[road.index(s)] + 0.55), -0.05))
        for s in np.arange(a, b, 1.0):
            for row in range(3):
                if rng.random() < 0.45:
                    p = beside(s, side * (6 + gap[road.index(s)] + 2.0 + 1.3 * row + rng.uniform(-0.3, 0.3)))
                    p[1] = max(ground(p[0], p[2]), road.at(s)[1] - 0.45 * (1.6 + 1.3 * row))
                    people.append(person(rng.integers(8), rng.uniform(1.75, 2.1)).moved(tk.matrix(p, road.frame(s)[1][:, 0] * [side, 0, side])))
        for i, s in enumerate(np.arange(a - 34, a - 6, 9.0)):
            kind = 1 + (int(a) // 7 + i) % 6
            q = tk.Mesh("boards").quad((-3.6, 1.3, 0), (3.6, 1.3, 0), (3.6, 0.2, 0), (-3.6, 0.2, 0),
                                       ((0, kind / 8 + 0.002), (1, kind / 8 + 0.002), (1, (kind + 1) / 8 - 0.002), (0, (kind + 1) / 8 - 0.002)), (3, 1))
            m = level(s, side * (6 + gap[road.index(s)] + 2.5), 0, 62 * side)
            t.add(q.moved(m), q.flipped().using("wood").moved(m @ tk.matrix((0, 0, 0.05))))
    t.add(tk.copies(tyre, stacks), *people)

    # ---- balloon and birds ----
    flock = [bird().moved(tk.turned((dx, 0, dz), 0, 0.9)) for dx, dz in ((0, 0), (-2, -1.8), (2, -1.9), (-4.1, -3.5), (4.2, -3.8))]
    f = t.model("birds", *flock)
    for s, lateral, high, r, period in ((230, 40, 34, 40, 26), (1700, 30, 30, 36, 24), (2640, 30, 34, 45, 29)):
        c = beside(s, lateral)
        a = np.linspace(0, 2 * math.pi, 25)
        curves = {"LocX": [(period * i / 24, c[0] + r * math.cos(x)) for i, x in enumerate(a)],
                  "LocZ": [(period * i / 24, c[2] + r * math.sin(x)) for i, x in enumerate(a)],
                  "RotY": [(0, 0), (period, -360)], "ScaleY": [(i * 0.28, 1.0 if i % 2 == 0 else -0.8) for i in range(3)]}
        t.animate(f, (c[0] + r, c[1] + high, c[2]), curves=curves)
    if fast:
        return

    # ---- woods ----
    thick = tk.noise(256, 9, 4, 21)
    near, far, crowns, trunks, stems, grid = [[], [], []], [[], [], []], [[], [], []], [], [], {}
    tints = {k: [] for k in ("n0", "n1", "n2", "f0", "f1", "f2", "c0", "c1", "c2")}
    low, high = road.p.min(0) - 130, road.p.max(0) + 130
    meadow = [(2480, 2860), (3320, 3548), (330, 480), (1620, 1960)]
    for _ in range(26000):
        x, z = rng.uniform(low[0], high[0]), rng.uniform(low[2], high[2])
        d = np.hypot(clear.p[:, 0] - x, clear.p[:, 1] - z)
        r = d.min()
        if r < 18 or r > 135:
            continue
        s = road.s[min(int(d.argmin()) * 2, len(road) - 1)]
        density = tk.smoothstep((thick[int(z * 0.35) % 256, int(x * 0.35) % 256] - 0.40) / 0.16) * 0.85 + 0.12
        if any(a < s < b for a, b in meadow):
            density *= 0.10 if r < 75 else 0.7
        elif s < 330:
            density *= 0.25 if r < 60 else 0.9
        if rng.random() > density:
            continue
        spacing = 4.2 if r < 45 else 7.0
        cell = (int(x // 8), int(z // 8))
        if any((x - a) ** 2 + (z - b) ** 2 < spacing ** 2 for i in (-1, 0, 1) for j in (-1, 0, 1) for a, b in grid.get((cell[0] + i, cell[1] + j), ())):
            continue
        if not clear(x, z, 17, 2.5):
            continue
        grid.setdefault(cell, []).append((x, z))
        y = ground(x, z) - 0.25
        if rng.random() < 0.66 or r > 60:
            place = tk.turned((x, y, z), rng.uniform(0, 360), rng.uniform(0.9, 1.8) * (1 if r < 70 else 1.2))
            tone = np.array([rng.uniform(0.85, 1.25), rng.uniform(0.95, 1.15), rng.uniform(0.75, 1.0)]) * rng.uniform(0.8, 1.1)
            k = int(rng.integers(3)) if r < 48 else int(rng.integers(2)) if r < 85 else 2
            (near if r < 48 else far)[k].append(place)
            tints[("n" if r < 48 else "f") + str(k)].append(tone)
            (trunks if r < 48 else stems).append(place)
        else:
            k = int(rng.integers(3))
            place = tk.turned((x, y, z), rng.uniform(0, 360), rng.uniform(0.85, 1.4))
            crowns[k].append(place)
            tints[f"c{k}"].append(np.array([rng.uniform(0.48, 0.85), rng.uniform(0.74, 0.92), rng.uniform(0.22, 0.38)]))
            trunks.append(place)
    for k in range(3):
        t.add(tk.copies(spruce(5, 8, k), near[k], tints[f"n{k}"]), tk.copies(leafy(14, k), crowns[k], tints[f"c{k}"]))
        t.add(tk.copies(far_spruce(3 - k // 2, 6 - k // 2, k + 5), far[k], tints[f"f{k}"]), chunk=200)
    t.add(tk.copies(tk.cylinder(0.24, 5.2, "bark", 5, 0.12), trunks))
    t.add(tk.copies(tk.cylinder(0.26, 2.6, "bark", 3, 0.20), stems), chunk=200)      # only the lowest part is visible

    # ---- grass and flowers behind the rail ----
    kinds = [tuft_mesh(k) for k in range(5)]
    spots = [[] for _ in kinds]
    for s in np.arange(130, length - 62, 1.2):
        for side in (-1, 1):
            for _ in range(2):
                off = rng.exponential(2.0) + 0.5
                p = beside(s + rng.uniform(-0.6, 0.6), side * (6 + gap[road.index(s)] + off))
                if clear.road(p[0], p[2]) < 6 + gap[road.index(s)] + 0.3:
                    continue
                p[1] = max(ground(p[0], p[2]), p[1] - 0.45 * max(off - 0.5, 0))
                k = 1 + int(s / 9) % 4 if rng.random() < 0.4 else 0
                spots[k].append(tk.turned(p, rng.uniform(0, 180), rng.uniform(0.7, 1.3)))
    for k, q in zip(kinds, spots):
        t.add(tk.copies(k, q))
    print(f"[gedankenring] {sum(map(len, near))} spruces near and {sum(map(len, far))} far, {sum(map(len, crowns))} trees with leaves, {sum(map(len, spots))} tufts, {len(people)} people")
