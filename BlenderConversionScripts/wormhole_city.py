"""World B of the track Wormhole: the city at night. Used by
generate_wormhole_worlds.py.

A canal street at the level of the water, and above it a skyway at the edge of a
much deeper part of the city. All signs, buildings and vehicles are own designs.
"""

import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

import trackkit as tk
from wormhole_keep import kept

PINK, CYAN = np.array((1.0, 0.16, 0.55)), np.array((0.10, 0.85, 1.0))
AMBER, GREEN, RED = np.array((1.0, 0.62, 0.16)), np.array((0.25, 1.0, 0.45)), np.array((1.0, 0.14, 0.10))
VIOLET, WHITE = np.array((0.62, 0.30, 1.0)), np.array((1.0, 1.0, 1.0))
WATER, DEEP = -0.75, -62.0      # the canal, and the ground of the deep city
FLOOR, BAY, SHOP = 3.0, 3.2, 4.2    # height and width of a window with its wall, height of the ground floor
STREET = -45.0                  # z of the canal street
CORRIDOR = (102.4, 121.6)       # x of the ramp home, which stays free
EDGE = (277.5, -114.5)          # x and z where the ground ends
MOUTH_END = 74.0                # x of the front of these mouths, and a bit more
WEST = 16.0                     # x of the houses at which the street ends, behind the wormholes


# --------------------------------------------------------------------------- #
# Signs
# --------------------------------------------------------------------------- #
CREAM, INK, YELLOW = (1.0, 0.95, 0.82), (0.08, 0.07, 0.08), (1.0, 0.84, 0.18)
BRICK, TEAL, MOSS, OCHRE = (0.72, 0.09, 0.07), (0.05, 0.36, 0.38), (0.08, 0.36, 0.18), (0.88, 0.62, 0.08)
NAVY, BLACK, PLUM = (0.08, 0.20, 0.48), (0.07, 0.07, 0.09), (0.36, 0.10, 0.42)
# Large line, small line, background, colour of the letters
WIDE = (
    ("光速拉麵", "LIGHTSPEED RAMEN · served before you order", BRICK, CREAM),
    ("CATS 貓", "SCHRÖDINGER'S PET SHOP · open and closed", TEAL, CREAM),
    ("相對論裁縫", "RELATIVITY TAILOR · all lengths contracted", OCHRE, INK),
    ("量子牙科", "QUANTUM DENTIST · probably no pain", MOSS, CREAM),
    ("時空旅館", "SPACETIME HOTEL · check out before you check in", BRICK, YELLOW),
    ("暗物質咖啡", "DARK MATTER COFFEE · 85 % of all there is", BLACK, YELLOW),
    ("HEISENBERG 的士", "we know where you are OR how fast", OCHRE, INK),
    ("熵 洗衣", "ENTROPY LAUNDRY · it only gets greyer", TEAL, YELLOW),
    ("冷氣", "MAXWELL'S DEMON · hot left, cold right", NAVY, CREAM),
    ("PLANCK 便利店", "the smallest shop there can be", MOSS, YELLOW),
    ("TWINS 理髮", "PARADOX BARBER · your brother looks older", BRICK, CREAM),
    ("黑洞當舖", "BLACK HOLE PAWNSHOP · no returns", BLACK, CREAM),
    ("光子快遞", "PHOTON EXPRESS · on the way for 0 seconds", NAVY, YELLOW),
    ("BOSON 卡拉OK", "everybody in the same state", PLUM, YELLOW),
    ("牛排", "SPHERICAL COW STEAKS · in a vacuum", BRICK, CREAM),
    ("真空管", "VACUUM TUBES · nothing inside", TEAL, CREAM))
TALL = (("光速拉麵", BRICK, CREAM), ("時空旅館", TEAL, YELLOW), ("量子牙科", MOSS, CREAM), ("相對論", OCHRE, INK), ("夜市", BRICK, YELLOW),
        ("ラーメン", OCHRE, BRICK), ("點心", MOSS, YELLOW), ("藥房", NAVY, CREAM), ("金魚", BRICK, CREAM), ("電腦", TEAL, CREAM),
        ("銀河茶", MOSS, YELLOW), ("カラオケ", PLUM, YELLOW))
ADVERTS = (("時空銀行", "SPACETIME BANK\nbuy now, pay in your past", (0.05, 0.10, 0.30), (0.55, 0.95, 1.0)),
           ("光速不變", "c · it's not just a good idea, it's the law", (0.45, 0.02, 0.16), (1.0, 0.92, 0.75)),
           ("E = mc²", "YOUR MASS IS SHOWING\nask your doctor about inertia", (0.96, 0.72, 0.10), (0.15, 0.05, 0.10)),
           ("未來", "THE FUTURE · one second per second", (0.02, 0.22, 0.20), (0.50, 1.0, 0.72)))


def weight(text, latin):
    """Extra line width. Not for Chinese and Japanese, it would close the letters."""
    return 0.0 if any(ord(c) > 0x2e00 for c in text) else latin


def aged(c, seed):
    """Dirt and rain streaks on a sign, and a frame."""
    h, w = c.shape[:2]
    n = tk.noise(512, 6, 5, seed)[:h, :w]
    streak = np.clip(tk.noise(512, 40, 3, seed + 1)[7][:w] - 0.5, 0, 1)
    return c * (0.80 + 0.25 * n - 0.16 * streak * np.linspace(0, 2, h)[:, None])[..., None]


def rim(c, ink, back, a, b):
    h, w = c.shape[:2]
    u, v = tk.grid(w, h)
    d = np.minimum(np.minimum(u, 1 - u) * w, np.minimum(v, 1 - v) * h)
    c[(d > a) & (d < b)] = ink
    c[d < a / 2] = np.array(back) * 0.4
    return c


@kept(WIDE, TALL, ADVERTS, aged, rim, weight)
def signs_picture():
    """2048 x 2048: 16 wide signs in 4 columns above, then 12 tall ones and arrows,
    and 4 large adverts below."""
    out = np.zeros((2048, 2048, 3))
    for k, (big, small, back, ink) in enumerate(WIDE):
        c = np.zeros((192, 512, 3))
        c[:123] = tk.text_picture(big, 512, 123, ink, back, font="title", fill=0.80)
        c[123:] = tk.text_picture(small, 512, 69, ink, back, fill=0.84, bold=0.02)
        x, y = k % 4 * 512, k // 4 * 192
        out[y:y + 192, x:x + 512] = aged(rim(c, ink, back, 6, 10), k)
    for k, (text, back, ink) in enumerate(TALL):
        c = tk.text_picture(text, 128, 512, ink, back, vertical=True, fill=0.86, font="cjk")
        out[768:1280, k * 128:(k + 1) * 128] = aged(rim(c, ink, back, 4, 7), k + 30)
    u, v = tk.grid(512)
    out[768:1280, 1536:] = np.where((((u - np.abs(v - 0.5)) * 4) % 1 < 0.5)[..., None], (1.0, 0.82, 0.10), (0.06, 0.06, 0.07))
    u, v = tk.grid(1024, 384)
    for k, (big, small, back, ink) in enumerate(ADVERTS):
        ground = np.array(back) * (0.7 + 0.9 * np.exp(-(((u - 0.5) * 1.6) ** 2 + ((v - 0.4) * 1.8) ** 2) * 2))[..., None]
        c = np.zeros((384, 1024, 3))
        c[:240] = tk.text_picture(big, 1024, 240, ink, ground[:240], fill=0.86, bold=weight(big, 0.05), glow=0.35)
        c[240:] = tk.text_picture(small, 1024, 144, ink, ground[240:], fill=0.80, bold=0.02)
        x, y = k % 2 * 1024, 1280 + k // 2 * 384
        out[y:y + 384, x:x + 1024] = np.clip(c, 0, 1) * (0.88 + 0.12 * (np.arange(384) % 4 < 2))[:, None, None]
    return np.clip(out, 0, 1)


def area(x, y, w, h, size=2048, inset=1.5):
    """Corners of a part of a picture, as Mesh.quad needs them."""
    a, b, c, d = (x + inset) / size, (y + inset) / size, (x + w - inset) / size, (y + h - inset) / size
    return ((a, b), (c, b), (c, d), (a, d))


def wide_uv(k):
    return area(k % 4 * 512, k // 4 * 192, 512, 192)


def tall_uv(k):
    return area(k * 128, 768, 128, 512)


def advert_uv(k):
    return area(k % 2 * 1024, 1280 + k // 2 * 384, 1024, 384)


# Cells of 256 pixels in the picture of the neon signs: column, row, width, height
NEON = {"bowl": (0, 0, 1, 1), "atom": (1, 0, 1, 1), "cat": (2, 0, 1, 1), "cone": (3, 0, 1, 1), "left": (0, 1, 1, 1), "right": (1, 1, 1, 1),
        "quantum": (2, 1, 1, 1), "psi": (3, 1, 1, 1), "light": (0, 2, 2, 1), "space": (2, 2, 2, 1), "open": (0, 3, 2, 0.5),
        "market": (0, 3.5, 2, 0.5), "exit": (2, 3, 2, 0.5), "past": (2, 3.5, 2, 0.5)}


@kept(NEON)
def neon_picture():
    """Light on black, 1024 x 1024: drawn with bent tubes."""
    size, k = 1024, 2
    image = Image.new("L", (size * k, size * k))
    d = ImageDraw.Draw(image)

    def line(name, points, width=7):
        x0, y0 = NEON[name][0] * 256, NEON[name][1] * 256
        d.line([(int((x0 + x) * k), int((y0 + y) * k)) for x, y in points], 255, width * k, "curve")

    def arc(cx, cy, rx, ry, a, b, n=40):
        return [(cx + rx * math.cos(t), cy + ry * math.sin(t)) for t in np.linspace(math.radians(a), math.radians(b), n)]
    # Noodles with chopsticks and steam
    line("bowl", arc(128, 130, 88, 88, 0, 180) + [(216, 130)])
    line("bowl", [(92, 222), (164, 222)])
    for x in (86, 128, 170):
        line("bowl", [(x + 9 * math.sin(y / 9), y) for y in range(40, 104, 4)], 5)
    line("bowl", [(150, 124), (226, 40)], 5)
    line("bowl", [(166, 124), (238, 58)], 5)
    for turn in (0, 60, 120):
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        line("atom", [(128 + x * c - y * s, 128 + x * s + y * c) for x, y in arc(0, 0, 104, 38, 0, 360)], 6)
    line("atom", arc(128, 128, 9, 9, 0, 360), 9)
    line("cat", arc(128, 140, 74, 66, -52, 232) + [(70, 38), (112, 78), (144, 78), (186, 38), (174, 88)])
    for x in (98, 158):
        line("cat", arc(x, 132, 9, 13, 0, 360), 5)
    line("cat", [(128, 160), (128, 172)], 6)
    for s in (-1, 1):
        for y in (0, 14):
            line("cat", [(128 + s * 30, 168 + y), (128 + s * 96, 158 + y * 2)], 4)
    line("cone", [(40, 40), (216, 216)])
    line("cone", [(216, 40), (40, 216)])
    line("cone", arc(128, 40, 88, 20, 0, 360), 6)
    line("cone", arc(128, 216, 88, 20, 0, 360), 6)
    line("cone", [(128, 238), (118, 180), (128, 128), (142, 80), (134, 18)], 5)
    for name, f in (("left", lambda x: x), ("right", lambda x: 256 - x)):
        line(name, [(f(226), 128), (f(40), 128)], 10)
        line(name, [(f(98), 62), (f(32), 128), (f(98), 194)], 10)
        line(name, [(f(150), 78), (f(102), 128), (f(150), 178)], 7)
    tubes = np.asarray(image, float).reshape(size, k, size, k).mean((1, 3)) / 255
    for name, words, more in (("quantum", "量子\nQUANTUM", dict(font="title", fill=0.84)), ("psi", "ψ", dict(fill=0.70, bold=0.04)),
                              ("light", "光速", dict(font="cjk", fill=0.86, bold=0.01)), ("space", "時空", dict(font="cjk", fill=0.86, bold=0.01)),
                              ("open", "OPEN 24 h ± 1 h", dict(font="title", fill=0.88)), ("market", "NIGHT MARKET 夜市", dict(font="title", fill=0.9)),
                              ("exit", "出口 EXIT", dict(font="title", fill=0.88)), ("past", "過去 ← → 未來", dict(font="cjk", fill=0.9))):
        x, y, w, h = (int(q * 256) for q in NEON[name])
        tubes[y:y + h, x:x + w] = np.maximum(tubes[y:y + h, x:x + w], tk.text_mask(words, w, h, **more))

    def soft(r):
        return tk.gaussian(tk.gaussian(tubes, r, False).T, r, False).T
    c = np.clip(tubes * 0.95 + soft(5) * 0.7 + soft(16) * 0.7, 0, 1)
    return np.clip(c + np.clip(tubes - 0.6, 0, 1) * 0.5, 0, 1)[..., None] * np.ones(3)


# --------------------------------------------------------------------------- #
# Walls
# --------------------------------------------------------------------------- #
@kept()
def flats_picture(style, size=1024):
    """Four floors with four windows each, and which pixels are lit."""
    rng = np.random.default_rng(style * 7 + 1)
    base = ((0.60, 0.60, 0.53), (0.68, 0.57, 0.42), (0.46, 0.55, 0.56))[style]
    wall = np.asarray(base) * (0.66 + 0.44 * tk.noise(size, 5, 6, style + 40) + 0.14 * (tk.noise(size, 90, 2, 3) - 0.5))[..., None]
    glow = np.zeros((size, size))
    cell = size // 4
    streak = tk.noise(size, 60, 3, style + 9)[11]
    if style == 2:                  # small tiles
        u, v = tk.grid(size)
        wall = wall * np.where((u * 64 % 1 < 0.08) | (v * 64 % 1 < 0.08), 0.80, 1.0)[..., None]
    for f in range(4):
        y0 = f * cell
        wall[y0:y0 + 14] *= 0.72        # edge of the floor
        wall[y0 + 14:y0 + 18] *= 1.18
        for b in range(4):
            x0 = b * cell
            wide = rng.choice((0.52, 0.62, 0.40))
            a, z = int(x0 + cell * (0.5 - wide / 2)), int(x0 + cell * (0.5 + wide / 2))
            top, low = y0 + int(cell * 0.20), y0 + int(cell * 0.72)
            wall[top - 9:low + 9, a - 9:z + 9] = ((0.30, 0.31, 0.32), (0.34, 0.24, 0.17), (0.52, 0.55, 0.55))[style]
            u, v = tk.grid(z - a, low - top)
            if rng.random() < 0.42:     # a lit room: curtains, a lamp, a shelf
                light = np.array(((1.0, 0.74, 0.38), (1.0, 0.86, 0.62), (0.62, 0.86, 1.0), (1.0, 0.55, 0.42))[rng.integers(4)])
                shine = 0.55 + 0.55 * np.exp(-((u - rng.uniform(0.3, 0.7)) ** 2 * 5 + (v - 0.25) ** 2 * 4))
                curtain = (u < rng.uniform(0.1, 0.35)) | (u > rng.uniform(0.72, 0.95))
                shine = shine * np.where(curtain, 0.62 + 0.12 * np.sin(u * 60), 1) * np.where(v > rng.uniform(0.72, 0.9), 0.55, 1)
                pane = light * np.clip(shine, 0, 1)[..., None]
            else:                       # dark glass
                pane = np.array((0.10, 0.13, 0.16)) * (0.7 + (1 - v) * (np.sin((u + v) * 5 + b) * 0.3 + 0.7))[..., None]
                shine = 0 * u
            bars = (np.abs(u - 0.5) < 0.016) | (np.abs(v - 0.3) < 0.018)
            if rng.random() < 0.35:     # a grille in front of the window
                bars |= (u * 9 % 1 < 0.12) | (v * 5 % 1 < 0.08)
            wall[top:low, a:z] = np.where(bars[..., None], 0.16, pane)
            glow[top:low, a:z] = np.where(bars, 0, shine) * 0.42
            s = wall[low + 9:y0 + cell, a - 6:z + 6]        # water stains below
            k = np.linspace(1, 0, cell // 2)[:s.shape[0], None] * np.clip(streak[a - 6:z + 6] * 1.6 - 0.45, 0, 1)
            s *= (1 - 0.55 * k)[..., None] * [1, 0.97, 0.92]
    return np.clip(wall, 0, 1), glow


@kept(weight)
def shops_picture():
    """Eight shop fronts of BAY x SHOP, in 4 columns and 2 rows, and what is lit."""
    w, h = 256, 336
    rng = np.random.default_rng(12)
    u, v = tk.grid(w, h)
    out, glow = np.zeros((h * 2, w * 4, 3)), np.zeros((h * 2, w * 4))
    kinds = (("茶", (1.0, 0.72, 0.36), (0.60, 0.10, 0.08), CREAM), ("藥", None, (0.10, 0.42, 0.24), CREAM), ("拉麵", (1.0, 0.55, 0.28), (0.82, 0.55, 0.10), CREAM),
             ("24 h", (0.72, 0.95, 1.0), (0.92, 0.94, 0.96), (0.1, 0.1, 0.2)), ("PARTS", None, (0.12, 0.26, 0.50), CREAM), ("魚", (0.55, 0.9, 1.0), (0.06, 0.36, 0.42), CREAM),
             ("BAR", (1.0, 0.30, 0.55), (0.10, 0.05, 0.12), (1.0, 0.35, 0.65)), ("書", (1.0, 0.82, 0.55), (0.45, 0.20, 0.10), CREAM))
    inside = (u > 0.07) & (u < 0.93) & (v > 0.30)
    for k, (name, light, back, ink) in enumerate(kinds):
        c = np.array((0.30, 0.30, 0.29)) * (0.7 + 0.5 * tk.noise(512, 8, 5, k)[:h, :w])[..., None]
        g = np.zeros((h, w))
        if light is None:               # roller shutter with paint on it
            c = np.where(inside[..., None], np.array((0.42, 0.45, 0.47)) * (0.75 + 0.35 * (v * 34 % 1))[..., None], c)
            sprayed = inside & (tk.noise(512, 4, 3, k + 70)[:h, :w] > 0.62) & (v > 0.5)
            c = np.where(sprayed[..., None], c * ([1.5, 0.5, 0.9] if k == 1 else [0.4, 1.3, 1.4]), c)
        else:                           # goods on shelves in warm or cold light
            light = np.array(light)
            goods = rng.uniform(0.25, 1.0, (9, 22, 3))[(v * 9).astype(int) % 9, (u * 22).astype(int) % 22]
            shelf = (v * 9 % 1 < 0.16) | (u * 22 % 1 < 0.12)
            room = light * (0.45 + 0.65 * goods) * np.where(shelf, 0.35, 1.0)[..., None]
            somebody = (np.hypot((u - 0.62) * 1.2, (v - 0.50) * 1.6) < 0.055) | ((np.abs(u - 0.62) < 0.09) & (v > 0.56) & (v < 0.82))
            room = np.where(somebody[..., None], 0.07, room)
            room = np.where((v > 0.80)[..., None], light * 0.22 * np.where(u * 12 % 1 > 0.1, 1, 0.6)[..., None], room)
            bars = (np.abs(u - 0.5) < 0.012) | (np.abs(u - 0.07) < 0.012) | (np.abs(u - 0.93) < 0.012)
            c = np.where(inside[..., None], np.where(bars[..., None], 0.10, room), c)
            g = np.where(inside & ~bars & ~somebody, 0.42, 0)
        a, b = int(h * 0.07), int(h * 0.27)
        c[a:b] = tk.text_picture(name, w, b - a, ink, back, fill=0.74, bold=weight(name, 0.04))
        g[a:b] = 0.38
        x, y = k % 4 * w, k // 4 * h
        out[y:y + h, x:x + w], glow[y:y + h, x:x + w] = c, g
    return np.clip(out, 0, 1), glow


# Cells of the kit
(FAN, METAL, PARAPET, CAGE, AWNING_R, AWNING_G, VENDING, IRON, RUST, DARK, CRATE, BASKET, POSTER, LAMP) = \
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 15


@kept(weight)
def kit_picture():
    """Parts of the walls in 4 x 4 cells of 256 pixels, and what shines."""
    n = 256
    u, v = tk.grid(n)
    dirt = tk.noise(n, 6, 5, 50)

    def dirty(c, a=0.72, b=0.49):
        return np.asarray(c) * (a + b * dirt)[..., None]
    cells, lit = {}, {}
    c = dirty((0.74, 0.75, 0.70))
    r = np.hypot(u - 0.36, v - 0.5)
    c = np.where((r < 0.29)[..., None], 0.10 + 0.12 * (np.sin(np.arctan2(v - 0.5, u - 0.36) * 5 + r * 14) > 0.2)[..., None], c)
    c = np.where(((r < 0.30) & ((r * 26) % 1 < 0.22))[..., None], 0.55, c)
    cells[FAN] = np.where(((u > 0.74) & (u < 0.93) & (v * 14 % 1 < 0.4) & (v > 0.12) & (v < 0.88))[..., None], 0.30, c)
    cells[METAL] = dirty((0.62, 0.62, 0.57))
    cells[PARAPET] = dirty((0.58, 0.54, 0.46), 0.6, 0.6) * np.where(v < 0.08, 1.25, 1)[..., None]
    bars = (u * 14 % 1 < 0.22) | (np.abs(v - 0.06) < 0.05) | (np.abs(v - 0.94) < 0.05) | (np.abs(v - 0.5) < 0.03)
    behind = np.array((0.10, 0.11, 0.12)) * (0.6 + 1.2 * tk.noise(n, 5, 3, 4))[..., None]
    cells[CAGE] = np.where(bars[..., None], dirty((0.46, 0.27, 0.18), 0.7, 0.8), behind)
    even = ((u * 6).astype(int) % 2 == 0)[..., None]
    cells[AWNING_R] = np.where(even, (0.80, 0.12, 0.10), (0.92, 0.88, 0.80)) * (0.7 + 0.4 * dirt)[..., None]
    cells[AWNING_G] = np.where(even, (0.06, 0.42, 0.40), (0.90, 0.88, 0.80)) * (0.7 + 0.4 * dirt)[..., None]
    c = np.where((np.abs(u - 0.5) < 0.44)[..., None], (0.86, 0.10, 0.12), (0.5, 0.05, 0.06))
    can = (u > 0.12) & (u < 0.76) & (v > 0.10) & (v < 0.66)
    x, y = (u - 0.12) / 0.107, (v - 0.10) / 0.14
    tins = np.random.default_rng(3).uniform(0.3, 1, (4, 6, 3))[np.clip(y.astype(int), 0, 3), np.clip(x.astype(int), 0, 5)]
    c = np.where(can[..., None], np.where(((y % 1 < 0.25) | (x % 1 < 0.2))[..., None], (0.85, 0.95, 1.0), tins), c)
    cells[VENDING] = np.where(((u > 0.15) & (u < 0.7) & (v > 0.76) & (v < 0.88))[..., None], 0.06, c)
    lit[VENDING] = can * 0.45
    cells[IRON] = np.array((0.42, 0.42, 0.42)) * (0.75 + 0.3 * (u * 20 % 1) + 0.2 * dirt)[..., None]
    cells[RUST] = dirty((0.36, 0.21, 0.14), 0.6, 0.8)
    cells[DARK] = dirty((0.20, 0.21, 0.23), 0.75, 0.5)
    c = np.array((0.64, 0.46, 0.27)) * (0.6 + 0.6 * tk.noise(n, 20, 2, 2))[..., None] * np.where(np.abs(u - 0.5) > 0.44, 0.7, 1)[..., None]
    cells[CRATE] = np.where((v * 5 % 1 < 0.16)[..., None], 0.08, c)
    cells[BASKET] = np.array((0.10, 0.30, 0.62)) * np.where((u * 9 % 1 < 0.3) | (v * 7 % 1 < 0.3), 1.15, 0.45)[..., None]
    for k, (text, back, ink) in enumerate((("NO\nFTL", (0.90, 0.86, 0.74), (0.70, 0.08, 0.08)), ("LOST\nCAT\n50 %", (0.86, 0.86, 0.80), (0.1, 0.1, 0.12)),
                                           ("時間\n空間", (0.75, 0.12, 0.10), CREAM))):
        cells[POSTER + k] = tk.text_picture(text, n, n, ink, dirty(back, 0.75, 0.35), fill=0.78, bold=weight(text, 0.05))
    cells[LAMP] = np.array((1.0, 0.93, 0.80)) * (1.25 - 1.2 * np.abs(u - 0.5) ** 2)[..., None]
    lit[LAMP] = np.full((n, n), 0.5)
    out, glow = np.zeros((n * 4, n * 4, 3)), np.zeros((n * 4, n * 4))
    for k, c in cells.items():
        part = np.s_[k // 4 * n:k // 4 * n + n, k % 4 * n:k % 4 * n + n]
        out[part] = np.clip(c, 0, 1)
        glow[part] = lit.get(k, 0)
    return out, glow


def kit_uv(k):
    return area(k % 4 * 256, k // 4 * 256, 256, 256, 1024, 3)


@kept()
def laundry_picture(size=512):
    """Washing on a line, with alpha."""
    k = 2
    image = Image.new("RGBA", (size * k, size // 2 * k), (120, 120, 120, 0))
    d = ImageDraw.Draw(image)
    d.line([(0, 14 * k), (size * k, 14 * k)], (60, 60, 60, 255), 3 * k)
    rng = np.random.default_rng(8)
    colors = ((235, 232, 225), (190, 60, 52), (62, 98, 150), (225, 185, 80), (90, 140, 120), (240, 240, 240), (150, 90, 140))
    x, i = 12, 0
    while x < size - 60:
        c, w, h = colors[rng.integers(len(colors))], int(rng.integers(44, 74)), int(rng.integers(90, 190))
        q = ([(0, 14), (w, 14), (w + 14, 50), (w - 2, 58), (w - 6, h), (6, h), (2, 58), (-14, 50)],            # a shirt
             [(0, 14), (w * 0.8, 14), (w * 0.85, h), (w * 0.5, h), (w * 0.4, 60), (w * 0.32, h), (0, h)],      # trousers
             [(0, 14), (w, 14), (w, h * 0.8), (0, h * 0.8)])[i % 3]
        d.polygon([(int((x + a) * k), int(b * k)) for a, b in q], c + (255,))
        d.line([(int((x + w * 0.45) * k), 20 * k), (int((x + w * 0.42) * k), int(h * 0.6 * k))], tuple(int(p * 0.8) for p in c) + (255,), 3 * k)
        x += w + int(rng.integers(14, 30))
        i += 1
    return np.asarray(image, float).reshape(size // 2, k, size, k, 4).mean((1, 3)) / 255


@kept()
def tower_picture(style, size=1024):
    """A dark wall with many small windows, and which are lit."""
    rng = np.random.default_rng(style + 60)
    u, v = tk.grid(size)
    rows, columns = ((32, 40), (24, 16), (40, 28))[style]
    r, c = (v * rows).astype(int), (u * columns).astype(int)
    fu, fv = u * columns % 1, v * rows % 1
    lit = rng.random((rows, columns)) < (0.26, 0.30, 0.18)[style]
    lit |= (rng.random(rows) < 0.14)[:, None] & (rng.random((rows, columns)) < 0.85)     # whole floors of offices
    warm = np.array(((1.0, 0.78, 0.45), (1.0, 0.90, 0.72), (0.66, 0.86, 1.0), (1.0, 0.60, 0.36)))[rng.choice(4, (rows, columns), p=(0.46, 0.26, 0.2, 0.08))]
    bright = rng.uniform(0.45, 1.0, (rows, columns))[r, c]
    pane = (fu > 0.05) & (fu < 0.95) & (fv > 0.35) & (fv < 0.70) if style == 1 else (fu > 0.22) & (fu < 0.80) & (fv > 0.28) & (fv < 0.74)
    wall = np.array(((0.085, 0.095, 0.13), (0.10, 0.09, 0.12), (0.07, 0.085, 0.10))[style]) * (0.75 + 0.5 * tk.noise(size, 6, 5, style))[..., None]
    wall = np.where(((fv < 0.08) | ((c % 4 == 0) & (fu < 0.10)))[..., None], wall * 1.7, wall)
    on = pane & lit[r, c]
    dark = np.where(pane[..., None], wall * 0.55 + [0.01, 0.015, 0.03], wall)
    return np.where(on[..., None], warm[r, c] * bright[..., None], dark), on * 0.42 * bright


def wireframe_picture(size=128):
    """One triangle of a hologram: bright edges, and lines as on an old screen."""
    u, v = tk.grid(size)
    edge = np.minimum(np.minimum(u, 1 - v), np.abs(v - u) / 1.4)
    return np.clip(np.exp(-(edge / 0.055) ** 2) * 0.80 + 0.17 + 0.07 * (v * 16 % 1 < 0.5), 0, 1)[..., None] * np.ones(3)


@kept()
def streets_picture(size=1024):
    """The deep city from above: streets full of lights between dark blocks."""
    u, v = tk.grid(size)
    c = np.array((0.012, 0.014, 0.028)) * (1 + tk.noise(size, 5, 4, 80))[..., None]
    rng = np.random.default_rng(4)
    for k in range(9):
        a, b = (u, v) if k % 2 else (v, u)
        x = (a + 0.012 * np.sin(b * 2 * math.pi * (1 + k % 3)) - (k + 0.5) / 9 + 0.5) % 1 - 0.5
        dots = (rng.random(120) < 0.6)[(b * 120).astype(int) % 120]
        c = c + (np.exp(-(x / (0.006 if k % 3 else 0.012)) ** 2) * (0.22 + 0.5 * dots))[..., None] * \
            np.array(((1.0, 0.62, 0.28), (1.0, 0.75, 0.45), (0.5, 0.7, 1.0))[k % 3])
    spots = rng.random((160, 160)) < 0.05
    return np.clip(c + (spots[(v * 160).astype(int), (u * 160).astype(int)] * 0.35)[..., None] * np.array((1.0, 0.8, 0.5)), 0, 1)


@kept()
def traffic_picture(size=256):
    """Lamps of vehicles one after the other, white on the left, red on the right."""
    u, v = tk.grid(64, size)
    rng = np.random.default_rng(6)
    c = np.zeros((size, 64, 3))
    for side, color in ((0.27, (1.0, 0.95, 0.82)), (0.73, (1.0, 0.10, 0.06))):
        for y in rng.uniform(0, 1, 13):
            d = (np.abs((v - y + 0.5) % 1 - 0.5)) * size
            for o in (-0.07, 0.07):
                c = c + np.exp(-((u - side - o) * 64 / 2.0) ** 2 - (d / 2.4) ** 2)[..., None] * np.array(color)
    return np.clip(c, 0, 1)


@kept()
def water_picture(size=512):
    """Dark water with the colours of the signs, drawn out by the waves."""
    fine = tk.noise(size, 40, 3, 91)
    c = tk.blend((0.030, 0.055, 0.060), (0.075, 0.120, 0.115), tk.noise(size, 5, 5, 90))
    rng = np.random.default_rng(5)
    u, v = tk.grid(size)
    glow = np.zeros((size, size))
    for i in range(26):
        dx, dy = (np.abs((q - rng.random() + 0.5) % 1 - 0.5) for q in (u, v))
        k = np.exp(-(dy / rng.uniform(0.012, 0.03)) ** 2 - (dx / rng.uniform(0.05, 0.16)) ** 2) * np.clip((fine - 0.42) * 4, 0, 1)
        c = c + k[..., None] * (PINK, CYAN, AMBER, GREEN, RED, AMBER)[i % 6] * 0.55
        glow = glow + k * 0.3
    return np.clip(c, 0, 1), np.clip(glow, 0, 0.4)


def materials(t):
    t.material("signs", signs_picture(), kind="glow", jpeg=True)
    t.material("neon", neon_picture(), kind="add")
    for k in range(3):
        c, g = flats_picture(k)
        t.material(f"flats{k}", c, glow=g, smooth=0.12, jpeg=True)
        c, g = tower_picture(k)
        t.material(f"tower{k}", c, glow=g, smooth=0.35, jpeg=True)
    c, g = shops_picture()
    t.material("shops", c, glow=g, smooth=0.25)
    c, g = kit_picture()
    t.material("kit", c, glow=g, smooth=0.2)
    t.material("laundry", laundry_picture(), kind="cut", double=True)
    t.material("wire", wireframe_picture(), kind="add")
    t.material("streets", streets_picture(), kind="glow", jpeg=True)
    t.material("traffic", traffic_picture(), kind="add")
    c, g = water_picture()
    t.material("canal", c, glow=g, smooth=0.85)
    t.material("lamp", (1.0, 1.0, 1.0), kind="glow")
    n = tk.noise(512, 7, 6, 33)
    stain = np.clip(tk.noise(512, 40, 3, 34)[5] - 0.35, 0, 1) * np.linspace(0.2, 1.0, 512)[:, None]
    u, v = tk.grid(512)
    joint = (v * 4 % 1 < 0.012) | (u * 2 % 1 < 0.006)
    t.material("beton", np.clip(np.array((0.46, 0.45, 0.42)) * ((0.62 + 0.55 * n - 0.35 * stain) * np.where(joint, 0.55, 1))[..., None], 0, 1), smooth=0.25)
    joint = (u * 16 % 1 < 0.05) | (v * 16 % 1 < 0.05)
    t.material("pave", np.clip(np.array((0.32, 0.32, 0.34)) * ((0.6 + 0.6 * n) * np.where(joint, 0.5, 1))[..., None], 0, 1), smooth=0.45 + 0.4 * (n > 0.55))
    t.material("paint", np.clip((0.75 + 0.3 * n[::2, ::2] - 0.25 * stain[::2, ::2])[..., None] * np.ones(3), 0, 1), smooth=0.4)
    u, v = tk.grid(128)
    bar = np.exp(-(((u * 8) % 1 - 0.5) / 0.16) ** 2) * np.where(v * 32 % 1 < 0.8, 1, 0.75)
    t.material("bars", np.clip(bar + 0.02, 0, 1)[..., None] * np.ones(3), kind="glow")
    u, v = tk.grid(256, 64)
    pane = (u * 7 % 1 > 0.12) & (v > 0.22) & (v < 0.62)
    t.material("train", np.where(pane[..., None], (1.0, 0.88, 0.62), np.where((v > 0.72) & (v < 0.80), 1.0, 0.0)[..., None] * [0.8, 0.1, 0.1] + 0.22), glow=pane * 0.45, smooth=0.6)
    u, v = tk.grid(64)
    t.material("beam", (np.clip(1 - np.abs(u * 2 - 1), 0, 1) ** 2 * (1 - v) ** 1.5 * 0.5)[::-1, :, None] * np.ones(3), kind="add")


# --------------------------------------------------------------------------- #
# Parts of buildings
# --------------------------------------------------------------------------- #
def cell_box(size, center, front, side=METAL, faces="lrbd"):
    """Box whose front (-z) shows one cell of the kit, and whose sides another."""
    m = tk.box(size, center, "kit", faces="b" if "b" in faces else "", uv=kit_uv(front))
    return m.join(tk.box(size, center, "kit", faces=faces.replace("b", ""), uv=kit_uv(side)))


def bar(size, center, faces="lrfbtd", cell=DARK):
    return tk.box(size, center, "kit", faces=faces, uv=kit_uv(cell))


def plant(rng):
    """Leaves in a pot on a balcony: three cards."""
    m = tk.Mesh("leaves")
    s = rng.uniform(0.45, 0.85)
    g = np.array((rng.uniform(0.35, 0.6), rng.uniform(0.6, 0.8), rng.uniform(0.3, 0.45))) * 0.55
    for a in rng.uniform(0, math.pi, 3):
        x, z = s * math.cos(a), s * math.sin(a) * 0.6
        m.add([(-x, s * 1.3, -z), (x, s * 1.3, z), (x, -s * 0.5, z), (-x, -s * 0.5, -z)], [0, 0.6, -0.8],
              [(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 1, 2), (0, 2, 3)], g)
    return m


def facade(width, floors, rng, style, near=True, shop=True, tint=(1, 1, 1), signs=True, first=SHOP, low=0.2):
    """A front of width bays x floors. The driver sees it from -z, x goes from 0 to
    the right. first: height of the ground floor. low: how far above it the signs
    begin, which stand out from the wall. Returns meshes."""
    w, tint = width * BAY, np.asarray(tint)
    wall, kit, shops, leaves, wash, sign = (tk.Mesh(x) for x in (f"flats{style}", "kit", "shops", "leaves", "laundry", "signs"))
    du, dv = rng.integers(4) / 4, rng.integers(4) / 4
    # In pieces of a few metres, because the effects of relativity move vertices
    for f in range(0, floors, 4):
        n = min(4, floors - f)
        y1, y0 = first + (f + n) * FLOOR, first + f * FLOOR
        wall.quad((0, y1, 0), (w, y1, 0), (w, y0, 0), (0, y0, 0),
                  ((du, dv), (du + width / 4, dv), (du + width / 4, dv + n / 4), (du, dv + n / 4)),
                  (max(1, width // 2), max(1, n // 2)) if near else (1, 1), color=tint)
    if shop:
        for b in range(width):
            k = rng.integers(8)
            shops.quad((b * BAY, first, 0), ((b + 1) * BAY, first, 0), ((b + 1) * BAY, 0, 0), (b * BAY, 0, 0),
                       area(k % 4 * 0.25, k // 4 * 0.5, 0.25, 0.5, 1, 0.003), (1, 2))
            if near and rng.random() < 0.6:
                c, x0, x1 = (AWNING_R, AWNING_G)[rng.integers(2)], b * BAY + 0.1, (b + 1) * BAY - 0.1
                kit.quad((x0, first - 0.75, 0), (x1, first - 0.75, 0), (x1, first - 1.25, -1.5), (x0, first - 1.25, -1.5), kit_uv(c))
                kit.quad((x0, first - 1.25, -1.5), (x1, first - 1.25, -1.5), (x1, first - 1.55, -1.5), (x0, first - 1.55, -1.5), kit_uv(c))
                kit.quad((x1, first - 0.76, 0), (x0, first - 0.76, 0), (x0, first - 1.26, -1.5), (x1, first - 1.26, -1.5), kit_uv(DARK))
            elif near and rng.random() < 0.5:
                x0 = b * BAY + rng.uniform(-0.3, 0.3)
                kit.quad((x0, 2.1, -0.03), (x0 + 0.8, 2.1, -0.03), (x0 + 0.8, 1.3, -0.03), (x0, 1.3, -0.03), kit_uv(POSTER + rng.integers(3)))
    elif first > 0:
        kit.quad((0, first, 0), (w, first, 0), (w, 0, 0), (0, 0, 0), kit_uv(PARAPET), (max(1, width // 2), 1), color=tint * 0.8)
    if near:
        kit.join(cell_box((w, 0.28, 0.55), (w / 2, first - 0.14, -0.27), PARAPET, DARK, "lrbdt"))
        kinds = rng.choice(5, width, p=(0.22, 0.28, 0.24, 0.16, 0.10))
        for b in range(width):
            x = (b + 0.5) * BAY
            for f in range(min(floors, 9)):
                y = first + f * FLOOR
                if kinds[b] == 1 and rng.random() < 0.88:       # balcony
                    c = CAGE if rng.random() < 0.35 else PARAPET
                    kit.join(cell_box((2.5, 1.05, 1.05), (x, y + 0.05, -0.52), c, c, "lrbd").tinted(np.minimum(tint * rng.uniform(0.8, 1.1), 1)))
                    if rng.random() < 0.42:
                        leaves.join(plant(rng).moved(tk.matrix((x + rng.uniform(-0.8, 0.8), y + 1.1, -0.75))))
                    if rng.random() < 0.38:
                        wash.quad((x - 1.35, y + 2.45, -1.1), (x + 1.35, y + 2.45, -1.1), (x + 1.35, y + 1.1, -1.1), (x - 1.35, y + 1.1, -1.1))
                elif kinds[b] == 2 and rng.random() < 0.8:      # air conditioner
                    kit.join(cell_box((0.95, 0.68, 0.48), (x + rng.choice((-0.5, 0.5)), y + (0.03 if f else 0.3), -0.24), FAN, METAL, "lrbdt").tinted(np.full(3, rng.uniform(0.7, 1.0))))
                elif kinds[b] == 3 and rng.random() < 0.75:     # cage in front of the window
                    kit.join(cell_box((2.1, 1.75, 0.62), (x, y + 0.62, -0.31), CAGE, CAGE, "lrbdt"))
                    if rng.random() < 0.4:
                        leaves.join(plant(rng).moved(tk.matrix((x, y + 0.9, -0.62))))
                elif kinds[b] in (0, 4) and rng.random() < 0.14:    # washing on a pole
                    wash.quad((x - 1.3, y + 1.1, -0.9), (x + 1.3, y + 1.1, -0.9), (x + 1.3, y - 0.2, -0.9), (x - 1.3, y - 0.2, -0.9))
            if rng.random() < 0.6:                              # pipe
                kit.join(cell_box((0.16, floors * FLOOR + first - 0.4, 0.16), (b * BAY + 0.16, 0.2, -0.1), RUST if rng.random() < 0.6 else METAL, RUST, "lrb"))
    if signs:
        for b in range(width + 1):
            if rng.random() < 0.72:
                x, y = b * BAY, first + low + rng.uniform(0, 1.6)
                if rng.random() < 0.55:
                    long_, high, uv = 1.15, 4.6, tall_uv(rng.integers(12))
                else:
                    long_, high, uv = 3.2, 1.2, wide_uv(rng.integers(16))
                    y += rng.uniform(0, 3.5)
                sign.join(tk.box((0.22, high, long_), (x, y, -0.55 - long_ / 2), "signs", faces="lr", uv=uv))
                for h in (y + high, y - 0.1):
                    kit.join(bar((0.24, 0.1, long_ + 0.6), (x, h, -0.3 - long_ / 2), "lrbdt"))
    return [m for m in (wall, kit, shops, leaves, wash, sign) if m.triangles]


def front(corner, facing):
    """Matrix for a facade whose lower left corner, seen from the street, is corner
    = (x, y, z). facing: heading of its front, 0 looks to +z, 90 to +x."""
    h = math.radians(facing + 180)
    return tk.matrix(corner, (math.sin(h), 0, math.cos(h)))


def one_cell(mesh, k):
    """Another mesh with the picture of one cell of the kit."""
    p, n, uv, tri, c = mesh.data
    (a, b), _, (x, y), _ = kit_uv(k)
    uv = np.clip(np.mod(uv, 1.0001), 0, 1)
    return tk.Mesh("kit").add(p, n, np.stack([a + uv[:, 0] * (x - a), b + uv[:, 1] * (y - b)], 1), tri, c)


class City:
    def __init__(self, t, road):
        self.t, self.road = t, road
        self.rng = np.random.default_rng(21)
        self.p = road.p[road.p[:, 0] > WEST + 2]

    def add(self, *meshes, **options):
        """Leaves out what reaches into the wormholes, e.g. awnings: a camera in one of
        them would see it in front of the other world."""
        kept = []
        for mesh in meshes:
            p, n, uv, tri, c = mesh.data
            inside = (p[:, 0] < MOUTH_END) & (p[:, 1] > 1.0) & (np.hypot(p[:, 1] - 3, np.abs(p[:, 2]) - 45) < 9.0)
            if inside.any():
                mesh = tk.Mesh(mesh.material).add(p, n, uv, tri[~inside[tri].any(1)], c)
            kept.append(mesh)
        self.t.add(*kept, **options)

    def far(self, *meshes):
        """Things of the skyline are put together in larger pieces: fewer objects."""
        self.t.add(*meshes, chunk=280)

    def block(self, x0, x1, z0, z1, y0, floors, fronts, shop="", near="", signs="", first=SHOP, roof=True, low=0.2):
        """A building on x0..x1, z0..z1. fronts: sides that are seen, of n s e w.
        near: those with balconies and so on; shop, signs: those with these."""
        rng = self.rng
        style = rng.integers(3)
        tint = np.minimum(rng.uniform(0.76, 1.08) * rng.uniform(0.92, 1.04, 3), 1)
        corners = {"s": ((x0, y0, z0), x1 - x0, 180), "n": ((x1, y0, z1), x1 - x0, 0),
                   "w": ((x0, y0, z1), z1 - z0, 270), "e": ((x1, y0, z0), z1 - z0, 90)}
        for side in fronts:
            corner, wide, facing = corners[side]
            n = max(1, round(wide / BAY))
            at = front(corner, facing) @ np.diag([wide / (n * BAY), 1, 1, 1])
            self.add(*(q.moved(at) for q in facade(n, floors, rng, style, side in near, side in shop, tint, side in signs, first, low)))
        top = y0 + first + floors * FLOOR
        if roof:
            self.add(tk.box((x1 - x0, 0.9, z1 - z0), ((x0 + x1) / 2, top, (z0 + z1) / 2), "beton", 6, "lrfbt"))
            self.roof(x0, x1, z0, z1, top + 0.9)
        return top

    def roof(self, x0, x1, z0, z1, y, count=3):
        """Tanks, sheds and aerials."""
        rng = self.rng
        for k in rng.integers(4, size=count if min(x1 - x0, z1 - z0) > 5 else 0):
            x, z = rng.uniform(x0 + 2, x1 - 2), rng.uniform(z0 + 2, z1 - 2)
            if k == 0:
                self.add(one_cell(tk.cylinder(1.2, 2.0, "kit", 9), IRON).moved(tk.turned((x, y + 1.0, z))), bar((1.6, 1.0, 1.6), (x, y, z), "lrfb"))
            elif k == 1:
                self.add(bar((2.6, 2.2, 2.2), (x, y, z), "lrfbt", IRON))
            elif k == 2:
                self.add(bar((0.09, rng.uniform(4, 8), 0.09), (x, y, z), "lrfb"), bar((1.5, 0.07, 0.07), (x, y + 3.6, z)), bar((1.1, 0.07, 0.07), (x, y + 3.1, z)))
            else:
                self.add(bar((1.7, 1.2, 1.7), (x, y, z), "lrfbt", FAN))

    def tower(self, x, z, w, d, y0, top, edge=None):
        """A dark tower of the skyline. edge: colour of light along its corners."""
        rng = self.rng
        style = rng.integers(3)
        m = tk.box((w, top - y0, d), (x, y0, z), f"tower{style}", (22.0, 15.0, 26.0)[style], "lrfb", max_edge=34)
        tone = np.minimum(rng.uniform(0.7, 1.0) * rng.uniform(0.85, 1.1, 3), 1)
        self.far(m.tinted(tone), tk.box((w, 0.1, d), (x, top - 0.1, z), "dark", 8, "t"))
        if edge is not None:
            high = min(top - y0, 46)
            for a, b in ((-1, -1), (-1, 1), (1, -1), (1, 1)):
                self.far(tk.box((0.35, high, 0.35), (x + a * w / 2, top - high, z + b * d / 2), "lamp", faces="lrfb").tinted(edge))
        if rng.random() < 0.35 and top > 20:
            self.far(tk.box((0.3, 9, 0.3), (x, top, z), "dark", 4, "lrfb"), tk.box((0.7, 0.7, 0.7), (x, top + 9, z), "lamp").tinted(RED))

    def cable(self, a, b, sag=1.2, thick=0.045):
        """A cable that hangs from a to b."""
        a, b, n = np.asarray(a, float), np.asarray(b, float), 8
        k = np.linspace(0, 1, n + 1)[:, None]
        p = a + (b - a) * k - np.array([0, sag, 0]) * (4 * k * (1 - k))
        i, m = np.arange(n), tk.Mesh("dark")
        tri = np.concatenate([np.stack([i, i + 1, i + n + 2], 1), np.stack([i, i + n + 2, i + n + 1], 1)])
        for o in (tk.unit(np.cross([0, 1, 0], b - a)) * thick, np.array([0, thick, 0])):
            m.add(np.concatenate([p - o, p + o]), [0, 1, 0], (0, 0), np.concatenate([tri, tri[:, ::-1]]))
        self.add(m)

    def neon(self, name, at, width, color):
        """Tubes that shine. at: matrix, they are read by somebody who looks along +z."""
        x, y, w, h = NEON[name]
        high = width * h / w
        self.add(tk.Mesh("neon").quad((-width / 2, high, 0), (width / 2, high, 0), (width / 2, 0, 0), (-width / 2, 0, 0),
                                      area(x * 256, y * 256, w * 256, h * 256, 1024), (max(1, int(width / 3)), 2), color=color).moved(at))

    def sign(self, uv, at, width, share=0.375):
        """A box with a picture on both sides, in a frame. share: height / width."""
        high = width * share
        self.add(tk.box((width, high, 0.3), (0, 0, 0), "signs", faces="fb", uv=uv, max_edge=4).moved(at),
                 *(bar((width + 0.3, 0.16, 0.42), (0, y, 0)).moved(at) for y in (-0.16, high)),
                 *(bar((0.16, high, 0.42), (s * (width / 2 + 0.08), 0, 0), "lrfb").moved(at) for s in (-1, 1)))

    def gate(self, s, name, color, lift=6.6):
        """A frame over the road with a neon sign."""
        at = self.road.matrix(s, 0, lift)
        self.neon(name, at, 8.5, color)
        self.add(bar((16.2, 0.25, 0.25), (0, 2.9, 0.2)).moved(at), bar((16.2, 0.2, 0.2), (0, -0.2, 0.2)).moved(at),
                 *(bar((0.3, 10, 0.3), (k * 8.0, -7, 0.2), "lrfb").moved(at) for k in (-1, 1)))

    def chevrons(self, s, right):
        """Arrows on the outside of a bend."""
        a, b, c, d = area(1536, 768, 512, 512)
        uv = (b, a, d, c) if right else (a, b, c, d)
        for q in s + np.arange(-15, 18, 6.0):
            f = self.road.frame(q)[1]
            at = tk.matrix(self.road.at(q, (-1 if right else 1) * 7.35, 1.15), f[:, 2] * [1, 0, 1] + f[:, 0] * ([-0.7, 0, -0.7] if right else [0.7, 0, 0.7]))
            self.add(tk.box((1.7, 1.2, 0.12), (0, 0, 0), "signs", faces="b", uv=uv).moved(at), bar((1.8, 1.3, 0.1), (0, -0.05, 0.1), "lrfbt").moved(at))


# --------------------------------------------------------------------------- #
# Holograms
# --------------------------------------------------------------------------- #
def shape(name, size, axis):
    """One of the figures in wormhole_holograms.npz, with its foot at 0."""
    with np.load(Path(__file__).with_name("wormhole_holograms.npz")) as f:
        p, tri = f[f"{name}_p"].astype(float), f[f"{name}_tri"]
    low, high = p.min(0), p.max(0)
    k = size / (high - low)["xyz".index(axis)]
    return tk.Mesh("wire").add((p - [(low[0] + high[0]) / 2, low[1], (low[2] + high[2]) / 2]) * k, [0, 1, 0], (0, 0), tri)


def hologram(mesh, color, second=None, light=(0.4, 0.7, -0.5)):
    """Turns a mesh into light: every triangle has shining edges, and is brighter
    where it looks up. second: colour at the top."""
    p, _, _, tri, _ = mesh.data
    q = p[tri]
    flat = tk.unit(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]))
    shade = 0.35 + 0.65 * np.clip(tk.dot(flat, tk.unit(light)) * 0.5 + 0.5, 0, 1) ** 1.5
    k = ((q[..., 1] - p[:, 1].min()) / max(np.ptp(p[:, 1]), 1e-6))[..., None]
    tone = np.asarray(color) * (1 - k) + np.asarray(color if second is None else second) * k
    return tk.Mesh("wire").add(q.reshape(-1, 3), np.repeat(flat, 3, 0), np.tile([(0.0, 1.0), (1.0, 1.0), (0.0, 0.0)], (len(tri), 1)),
                               np.arange(len(tri) * 3).reshape(-1, 3), (tone * shade[:, None, None]).reshape(-1, 3))


def shining(mesh, color):
    """Even light: the picture of the holograms is bright at its lower edge."""
    p, n, _, tri, _ = mesh.data
    return tk.Mesh("wire").add(p, n, (0.5, 0.995), tri, color)


FLAT = tk.matrix((0, 0, 0), (0, 1, 0), (0, 0, 1))       # lays a ring down


def light_cone(r, h):
    """Future and past of an event, and a world line."""
    parts = [shining(tk.sphere(1.1, "wire", 12, 8), WHITE)]
    for s, color in ((1, CYAN), (-1, PINK)):
        cone = tk.lathe([(r * k, s * h * k) for k in np.linspace(0.02, 1, 7)], "wire", 24)
        parts.append(hologram(cone, color * 0.95))
        for k in (0.33, 0.66, 1.0):
            parts.append(shining(tk.torus(r * k, 0.16 + 0.10 * k, "wire", 36, 4).moved(FLAT), color).moved(tk.matrix((0, s * h * k, 0))))
    a = np.linspace(-1, 1, 25)
    line = tk.Path3(np.stack([4.5 * np.sin(a * 2.4) * np.abs(a), h * a * 1.12, 3.0 * a * np.cos(a * 3) * np.abs(a)], 1), False)
    return parts + [shining(tk.tube(line, 0.32, "wire", 5), (1.0, 0.85, 0.35))]


def orbital():
    """The cloud of an electron: two lobes and a ring."""
    a = np.linspace(0, math.pi, 12)
    lobe = tk.lathe([(5.2 * math.sin(x) * (0.75 + 0.25 * math.cos(x - 0.6)), 7.5 - 7.3 * math.cos(x)) for x in a], "wire", 16)
    return [hologram(lobe, VIOLET * 0.8, PINK * 0.8), hologram(lobe.moved(np.diag([1.0, -1, 1, 1])), GREEN * 0.8, CYAN * 0.8),
            hologram(tk.torus(8.0, 1.7, "wire", 28, 8).moved(FLAT), AMBER * 0.7)]


# --------------------------------------------------------------------------- #
# Things
# --------------------------------------------------------------------------- #
def hull(long_=15.0, wide=5.4, deck=0.75):
    """Barge that carries a tram, 0 is the water. Its bow is at +z."""
    a = np.linspace(-math.pi / 2, math.pi / 2, 9)
    side = [(-wide / 2, -long_ / 2)] + [(wide / 2 * math.sin(x), long_ / 2 - 2.4 + 2.4 * math.cos(x)) for x in a] + [(wide / 2, -long_ / 2)]
    m, kit = tk.Mesh("paint"), tk.Mesh("kit")
    for i, (x0, z0) in enumerate(side):
        x1, z1 = side[(i + 1) % len(side)]
        k = max(1, int(math.hypot(x1 - x0, z1 - z0) / 3))
        m.quad((x1, deck, z1), (x0, deck, z0), (x0 * 0.86, -0.8, z0 * 0.95), (x1 * 0.86, -0.8, z1 * 0.95), ((0, 0), (k, 0), (k, 1), (0, 1)), (k, 1), color=(0.80, 0.42, 0.08))
        m.quad((x1 * 1.05, deck + 0.25, z1 * 1.02), (x0 * 1.05, deck + 0.25, z0 * 1.02), (x0 * 1.05, deck - 0.1, z0 * 1.02), (x1 * 1.05, deck - 0.1, z1 * 1.02),
               color=(0.92, 0.88, 0.74))
    q = np.array(side)
    q = q[::-1] if tk._area(q) < 0 else q
    m.add(np.stack([q[:, 0] * 1.05, np.full(len(q), deck + 0.25), q[:, 1] * 1.02], 1), [0, 1, 0], q / 5, tk.triangulate(q)[:, ::-1], (0.35, 0.30, 0.26))
    for s in (-1, 1):
        for z in np.linspace(-5.5, 4.0, 5):             # tyres as fenders
            kit.join(one_cell(tk.torus(0.42, 0.17, "kit", 8, 4), DARK).tinted((0.4, 0.4, 0.4)).moved(tk.matrix((s * wide / 2 * 1.08, 0.35, z), (1, 0, 0))))
        kit.join(bar((0.35, 0.35, 0.2), (s * 1.3, deck + 0.3, long_ / 2 - 0.3), "lrfbt", LAMP))
    return m, kit


# --------------------------------------------------------------------------- #
# The world
# --------------------------------------------------------------------------- #
def build(t, road, m, model):
    c = City(t, road)
    rng, add = c.rng, c.add
    x0, x1 = 66.0, 203.2                # the street, from the portal to the bend
    face, quay = -33.2, -52.4           # its shop fronts, and the edge of the canal
    far = -63.4                         # the houses on the other side of the canal
    east, north = 233.6, 146.0          # the same in the second part of the street, and the end of the canal
    ahead, across_ = (0, 0, 1), (1, 0, 0)

    # ---- ground: everything but the canal, which has the shape of an L ----
    def slab(a, b, c_, d, y, material, tile=8.0, cell=12.0):
        nx, nz = max(1, round((b - a) / cell)), max(1, round((d - c_) / cell))
        q, gx, gz = tk.Mesh(material), np.linspace(a, b, nx + 1), np.linspace(c_, d, nz + 1)
        du, dv = (gx[1] - gx[0]) / tile, (gz[1] - gz[0]) / tile
        for x in gx[:-1]:
            for z in gz[:-1]:
                u, v = x / tile % 1, -z / tile % 1
                q.quad((x, y, z + dv * tile), (x + du * tile, y, z + dv * tile), (x + du * tile, y, z), (x, y, z), ((u, v - dv), (u + du, v - dv), (u + du, v), (u, v)))
        return q
    for area_ in ((-160, 222.4, quay, 330), (-160, EDGE[0], EDGE[1], far), (233, EDGE[0], far, north), (222.4, EDGE[0], north, 330)):
        add(slab(*area_, -0.12, "pave"))
    for area_ in ((WEST - 14, 233, far, quay), (222.4, 233, quay, north)):
        t.moving_picture(slab(*area_, WATER, "canal", 14, 9), dx=0.012, dy=0.006)

    def upright(a, b, y0, y1, tile=6.0):
        """A wall from a to b = (x, z), seen from the side on which a is left."""
        q, a, b = tk.Mesh("beton"), np.array(a, float), np.array(b, float)
        n = max(1, round(np.linalg.norm(b - a) / 6))
        u, v = np.linalg.norm(b - a) / n / tile, (y1 - y0) / tile
        for i in range(n):
            p, r = a + (b - a) * i / n, a + (b - a) * (i + 1) / n
            q.quad((p[0], y1, p[1]), (r[0], y1, r[1]), (r[0], y0, r[1]), (p[0], y0, p[1]), ((0, 0), (u, 0), (u, v), (0, v)), (1, max(1, round((y1 - y0) / 20))))
        add(q)
    upright((WEST - 14, quay), (222.4, quay), -2, -0.12)
    upright((222.4, quay), (222.4, north), -2, -0.12)
    upright((222.4, north), (233, north), -2, 3)
    upright((EDGE[0], EDGE[1]), (EDGE[0], 330), DEEP, -0.12, 16)       # above the deep city
    upright((-160, EDGE[1]), (EDGE[0], EDGE[1]), DEEP, -0.12, 16)
    c.far(slab(EDGE[0], 530, -360, 330, DEEP, "streets", 110, 42), slab(-160, EDGE[0], -360, EDGE[1], DEEP, "streets", 110, 42))

    # ---- canal street, left: shops with flats above, open where the ramp crosses ----
    def row(a, b, least=3, most=6):
        """Houses of whole bays from a to b, with a gap for the ramp."""
        while a < b - 0.5:
            stop = CORRIDOR[0] if a < CORRIDOR[0] < b else b
            w = rng.integers(least, most) * BAY
            if stop - a - w < 8:
                w = stop - a
            yield a, a + w
            a += w
            if abs(a - CORRIDOR[0]) < 0.3:
                a = CORRIDOR[1]
    for a, b in row(x0, x1):
        last = abs(b - x1) < 0.5
        c.block(a, b, face, face + 13, 0, int(rng.integers(5, 10) if a < CORRIDOR[0] else rng.integers(4, 8)),
                "sn" + ("e" if last or abs(b - CORRIDOR[0]) < 0.3 else "") + ("w" if abs(a - CORRIDOR[1]) < 0.3 else ""),
                shop="se" if last else "s", near="se" if last else "s", signs="se" if last else "s")
    c.block(x1 - 13, x1, face + 13, 6.4, 0, 1, "ewn", shop="e", near="e", signs="e")
    # ---- right: houses that rise from the canal, and low ones behind them ----
    for a, b in row(64, 256.6):
        c.block(a, b, far - 14, far, WATER - 0.5, int(rng.integers(6, 12)),
                "ns" + ("e" if abs(b - CORRIDOR[0]) < 0.3 or b > 256 else "") + ("w" if abs(a - CORRIDOR[1]) < 0.3 else ""),
                near="n", signs="n" if b < 222 else "", first=3.2, low=1.8)
    for a, b in row(64, 252.6, 4, 7):           # not at the bends, where the road is close
        if abs(a - CORRIDOR[1]) < 0.1:
            a += 5
        c.block(a, b, -96, -78.4, 0, int(rng.integers(1, 3)), "sew", near="s", first=3.4)
    for z in (far - 0.5, face + 0.5):       # below the ramp
        add(tk.box((CORRIDOR[1] - CORRIDOR[0], 6.6, 1.0), (sum(CORRIDOR) / 2, WATER - 0.5, z), "beton", 6, "fb", max_edge=4))
    # ---- east of the canal ----
    for a, b in ((far + 2, 6.4), (23.6, 130)):
        for z, q in row(a, b):
            c.block(east, east + (13 if a < 0 else 16), z, q, WATER - 0.5, int(rng.integers(6, 12)),
                    "w" + ("e" if a < 0 else "") + ("n" if abs(q - 6.4) < 0.3 else "s" if abs(z - 23.6) < 0.3 else ""), near="w", signs="w", first=3.2, low=1.8)
    c.block(east, east + 13, 6.4, 23.6, WATER - 0.5, 1, "w", near="w", first=3.2)
    # ---- inside of the loop ----
    z = 23.6
    for n in (4, 5, 4, 3.75):
        end = "n" if z > 60 else ""
        c.block(x1 - 13, x1, z, z + n * BAY, 0, int(rng.integers(6, 10)), "ew" + end + ("s" if z < 24 else ""), shop="e" + end, near="e" + end, signs="e")
        z += n * BAY
    for x in (162.0, 176.1):
        c.block(x, x + 14.1, 65, 77.2, 0, int(rng.integers(5, 9)), "ns" + ("w" if x < 163 else ""), shop="n", near="n", signs="n", low=2.4)
    # ---- north of the third part of the street, west of the ramp, end of the ramp home ----
    for a, b in row(128, 224):
        c.block(a, b, 99.5, 113, 0, int(rng.integers(7, 13)), "s", shop="s", near="s", signs="s", low=1.6)
    for z, n in ((24, 4), (36.8, 5), (52.8, 4), (65.6, 5), (81.6, 5)):
        c.block(CORRIDOR[1] + 0.4, 139.2, z, z + n * BAY, 0, int(rng.integers(6, 11)), "ew" + ("s" if z < 25 else ""), near="ew")
    for a, b in ((66, 80), (80, 94), (94, 107), (107, CORRIDOR[1] + 0.4)):
        c.block(a, b, 53.8, 66, 0, int(rng.integers(6, 11)), "s", shop="s", near="s" if b < 100 else "", signs="s" if b < 100 else "", low=2.4)
    c.block(66, 98.6, 24.0, 34.8, 0, 6, "nes", shop="n", near="ne", signs="n", low=2.4)
    c.block(84, CORRIDOR[0], -19.6, 24, 0, 5, "ew", near="e")

    # ---- west: the street goes on behind the wormholes, up to the houses of the next one ----
    rng_, c.rng = c.rng, np.random.default_rng(77)      # the rest stays as it is
    def parts(a, b, n):
        q = np.linspace(a, b, n + 1)
        return zip(q[:-1], q[1:])
    for a, b in parts(WEST + 6, 66, 3):
        c.block(a, b, face, face + 13, 0, int(c.rng.integers(5, 10)), "sn" + ("w" if a < WEST + 7 else ""), shop="s", near="s", signs="s")
        c.block(a, b, 53.8, 66, 0, int(c.rng.integers(6, 11)), "sn" + ("w" if a < WEST + 7 else ""), shop="s", near="s", signs="s", low=2.4)
        c.block(a, b, 23, 34.8, 0, int(c.rng.integers(5, 9)), "sn" + ("w" if a < WEST + 7 else ""), shop="n", near="n", signs="n", low=2.4)
    for a, b in parts(WEST, 64, 3):
        c.block(a, b, far - 14, far, WATER - 0.5, int(c.rng.integers(6, 12)), "ns", near="n", signs="n", first=3.2, low=1.8)
        c.block(a, b, -96, -78.4, 0, int(c.rng.integers(1, 3)), "sew", near="s", first=3.4)
    for a, b in (*parts(EDGE[1] + 4, far, 3), *parts(quay, 140, 13)):
        close = min(abs(a + b - 90), abs(a + b + 90)) < 70
        c.block(WEST - 13, WEST, a, b, 0, int(c.rng.integers(6, 13)), "ew" + ("n" if abs(b - far) < 0.1 or b > 139 else "") + ("s" if abs(a - quay) < 0.1 else ""),
                shop="e" if close else "", near="e" if close else "", signs="e" if close else "", low=1.8)
    c.rng = rng_
    for z in (-45, 45):
        add(tk.box((0.5, 1.0, 14.4), (WEST + 4, -0.1, z), "barrier", 4, "lrfbt"))

    # ---- market on the pavement of the street ----
    spots = [(x + rng.uniform(-0.5, 0.5), face - 1.9, 180) for x in np.concatenate([np.arange(72, 101, 6.3), np.arange(125, 197, 6.6)])]
    spots += [(x1 + 1.9, z, 90) for z in np.concatenate([np.arange(-24, 2, 6.5), np.arange(28, 72, 6.8)])]
    for i, (x, z, turn) in enumerate(spots):
        at = tk.turned((x, -0.1, z), turn)              # local +z leads to the road
        if i % 4 == 3:
            for j in (-1, 0, 1):
                add(cell_box((1.05, 1.95, 0.85), (0, 0, 0), VENDING, IRON, "lrbt").moved(at @ tk.turned((j * 1.15, 0, -1.0), 180)))
        else:
            t.place(model("fruit" if i % 4 == 1 else "noodle"), (x, -0.1, z), (0, turn, 0), 0.93)
        for _ in range(2):
            if rng.random() < 0.85:
                q = at @ np.array([rng.uniform(-3.4, 3.4), 0, rng.uniform(1.4, 2.0), 1])
                t.place(model("robot" if rng.random() < 0.18 else ("walker", "walker2", "walker3")[rng.integers(3)]), q[:3], (0, rng.uniform(0, 360), 0), rng.uniform(0.82, 0.95))
        if rng.random() < 0.7:
            for j in range(3):
                k = (BASKET, CRATE)[j % 2]
                add(cell_box((0.8, 0.5, 0.6), (0, 0, 0), k, k, "lrfbt").moved(at @ tk.turned((3.1, j * 0.5, -0.4), rng.uniform(-12, 12))))

    # ---- signs on beams across the street, and cables ----
    for axis, q, a, b in (("x", 82, 0, 5), ("x", 97, 6, 9), ("x", 131, 2, 14), ("x", 146, 10, 4), ("x", 162, 13, 8), ("x", 178, 1, 11), ("x", 192, 7, 3),
                          ("z", -22, 12, 6), ("z", -7, 5, 15), ("z", 34, 14, 0), ("z", 49, 9, 2), ("z", 64, 3, 13)):
        y = rng.uniform(6.8, 8.0) if q != -7 else 6.7
        if axis == "x":
            at, ends = (lambda lateral, h: tk.matrix((q, h, STREET - lateral), across_)), ((q, face), (q, far))
        else:
            at, ends = (lambda lateral, h: tk.matrix((215 + lateral, h, q), ahead)), ((x1, q), (east, q))
        (ax, az), (bx, bz) = ends
        for h in (y + 2.55, y + 3.2):
            add(bar((math.hypot(bx - ax, bz - az), 0.18, 0.18), (0, h, 0), "fbtd").moved(tk.matrix(((ax + bx) / 2, 0, (az + bz) / 2), across_ if axis == "x" else ahead)))
        c.sign(wide_uv(a), at(-3.3, y), 6.2)
        c.sign(wide_uv(b), at(4.6, y - 0.8), 5.2)
        for lateral in (-5.8, -0.8, 2.6, 6.6):
            add(bar((0.07, 1.4, 0.07), (0, 0, 0), "lrfb").moved(at(lateral, y + 1.9)))
    # Tall signs over the canal
    for q, k in ((88, 4), (139, 0), (154, 6), (171, 1), (186, 11)):
        c.sign(tall_uv(k), tk.matrix((q, 5.8, STREET - 9.4), across_), 1.7, 4)
        add(bar((0.16, 0.16, 10), (q, 12.7, far + 5)))
    for q, k in ((-30, 10), (40, 2), (56, 8), (72, 4)):
        c.sign(tall_uv(k), tk.matrix((224.6, 5.8, q), ahead), 1.7, 4)
        add(bar((10, 0.16, 0.16), (228.6, 12.7, q)))
    for _ in range(64):
        y = rng.uniform(7.5, 19)
        if rng.random() < 0.6:
            q = rng.uniform(68, 200)
            if not CORRIDOR[0] - 3 < q < CORRIDOR[1] + 3:
                c.cable((q, y, face), (q + rng.uniform(-9, 9), y + rng.uniform(-2, 3), far), rng.uniform(0.6, 2.0))
        else:
            q = rng.uniform(-26, 74)
            if not 0 < q < 30:
                c.cable((x1, y, q), (east, y + rng.uniform(-2, 3), q + rng.uniform(-6, 6)), rng.uniform(0.6, 2.0))
    for _ in range(16):
        q, y = rng.uniform(158, 198), rng.uniform(7.5, 17)
        c.cable((q, y, 78), (q + rng.uniform(-6, 6), y + rng.uniform(-1, 2), 99.5), rng.uniform(0.5, 1.4))
    for y in (4.6, 5.1, 9.5):                           # bundles along the fronts
        for q in np.arange(124, 196, 12.0):
            c.cable((q, y, face - 0.35), (q + 12, y + rng.uniform(-0.2, 0.2), face - 0.35), 0.5, 0.06)

    # ---- the canal: tram-boats go through dark gates at both ends, small boats lie still ----
    barge, tram = t.model("hull", *hull()), model("tram")
    a, b, period = 250.0, 6.0, 56.0
    for share in (0.0, 0.5):
        x, first = a + (b - a) * share, period * (1 - share)
        curve = [(0, x), (first, b)] + ([(first + 0.04, a), (period, x)] if share else [])
        for file, y in ((tram, WATER - 0.85), (barge, WATER)):
            t.animate(file, (x, y, -57.9), (0, -90, 0), curves={"LocX": curve, "LocY": [(0, y), (1.7, y + 0.08), (3.4, y)]})
    for x, facing in ((233.35, "l"), (WEST - 0.6, "r")):
        add(bar((0.3, 8.5, 10.8), (x, WATER - 0.3, -57.9), facing))
    for x, z, turn in ((93, -54.3, 84), (157, -54.2, 95), (199, -54.4, 90), (224.0, -30, 4), (224.1, 34, -5), (224.0, 60, 3)):
        t.place(model("sampan"), (x, WATER - 0.15, z), (0, turn, 0))
    t.place(tram, (228.9, WATER - 0.85, 47), (0, 0, 0))
    t.place(barge, (228.9, WATER, 47))

    # ---- a railway above the canal ----
    rail = 19.0
    for x in np.arange(29, 262, 23.0):
        if not CORRIDOR[0] - 4 < x < CORRIDOR[1] + 4:
            add(tk.box((1.4, rail, 1.4), (x, WATER - 1, -62.2), "beton", 6, "lrfb", max_edge=6), tk.box((1.6, 1.3, 5), (x, rail - 2, -60.2), "beton", 6, "lrfbd"))
    for x in np.arange(-154, 520, 12.0):
        add(tk.box((12.0, 1.4, 2.4), (x + 6, rail - 0.6, -58.4), "beton", 6, "fbtd"))
    train = [tk.box((14.0, 3.0, 2.9), (k * 14.8, 0, 0), "train", faces="lrfb", uv=((0, 0), (2, 0), (2, 1), (0, 1))) for k in range(4)]
    train += [tk.box((58, 0.4, 2.9), (22.2, 3.0, 0), "dark", 4, "tlrfb"), tk.box((58, 0.2, 3.0), (22.2, 0.2, 0), "lamp", faces="fb").tinted(CYAN)]
    t.animate(t.model("train", *train), (560, rail + 1.2, -58.4), curves={"LocX": [(0, 560), (30, -165), (30.05, 560), (36, 560)]})

    # ---- roofs and holograms in the middle, seen from the skyway ----
    c.block(CORRIDOR[1] + 0.4, x1 - 13, face + 13, 6.4, 0, 1, "nw", near="n", first=SHOP - 0.4, roof=False)
    level = SHOP - 0.4 + FLOOR
    add(slab(CORRIDOR[1] + 0.4, x1 - 13, face + 13, 6.4, level, "pave"))
    c.roof(123, 135, -19, 4, level, 5)
    c.roof(158, 188, -19, 4, level, 9)
    a = np.linspace(0, 2 * math.pi, 25)

    def swim(file, x, y, z, rx, rz, period):
        """Round and round, the head in front."""
        t.animate(file, (x + rx, y, z), curves={"LocX": [(period * i / 24, x + rx * math.cos(q)) for i, q in enumerate(a)],
                                                "LocZ": [(period * i / 24, z + rz * math.sin(q)) for i, q in enumerate(a)],
                                                "RotY": [(0, 0), (period, -360)], "LocY": [(0, y), (6, y + 3), (12, y)]})
    t.place(t.model("cat", hologram(shape("cat", 19, "x"), AMBER * 0.9, PINK * 0.95)), (147, level + 2.4, -9), (0, 0, 0))
    add(bar((20, 2.4, 15), (147, level, -9), "lrfbt"))
    c.tower(268, -166, 20, 20, DEEP, -7, CYAN)
    t.animate(t.model("dancer", hologram(shape("dancer", 58, "y"), CYAN, PINK)), (268, -7, -166), curves={"RotY": [(0, 0), (26, 360)]})
    koi = shape("koi", 24, "z")
    swim(t.model("koi", hologram(koi, RED * 0.95, AMBER)), 165, 20, -172, 46, 26, 40)
    swim(t.model("koi2", hologram(koi.moved(np.diag([0.55, 0.55, 0.55, 1])), CYAN * 0.9, VIOLET)), 84, 17, -112, 13, 11, 30)
    t.animate(t.model("lightcone", *light_cone(23, 25)), (352, 24, 15), curves={"RotY": [(0, 0), (30, 360)]})
    cloud = t.model("orbital", *orbital())
    t.animate(cloud, (330, 30, -92), (0, 0, 24), curves={"RotY": [(0, 0), (22, -360)]})
    t.animate(cloud, (180, 24, -8), (0, 0, -20), 0.75, curves={"RotY": [(0, 0), (18, 360)]})
    globe = [hologram(tk.sphere(13, "wire", 20, 12), PINK * 0.8, AMBER * 0.9)]
    globe += [shining(tk.torus(18 + 2 * k, 0.22, "wire", 40, 4).moved(tk.matrix((0, 0, 0), (0.25 * k, 1, 0.3), (0, 0, 1))), CYAN) for k in range(2)]
    t.animate(t.model("globe", *globe), (352, 38, -150), curves={"RotY": [(0, 0), (34, 360)]})

    # ---- walls of light along the skyway and the expressway ----
    c.tower(176.3, 36.6, 27, 25, 0, 58, PINK)
    add(tk.Mesh("bars").quad((163, 47, 23.9), (189.6, 47, 23.9), (189.6, 2, 23.9), (163, 2, 23.9), ((0, 0), (2.5, 0), (2.5, 4), (0, 4)), (7, 10), color=PINK * 0.85))
    c.sign(advert_uv(1), tk.matrix((176.3, 27, 23.5), ahead), 22)
    c.sign(advert_uv(0), tk.matrix((162.3, 13, 37), across_), 21)            # seen from the ramp
    c.sign(advert_uv(3), tk.matrix((162.3, 23, 37), across_), 21)
    for z, k in ((29, 3), (38, 7), (47, 1)):
        c.sign(tall_uv(k), tk.matrix((161.2, 33, z), ahead), 1.9, 4)
    c.neon("light", tk.matrix((176.3, 15.5, 23.4), ahead), 17, CYAN)
    for x, k in ((132, 2), (164, 0), (207, 3), (243, 0)):       # on the backs of the houses at the canal
        c.sign(advert_uv(k), tk.matrix((x, 17 if k % 2 else 20, far - 14.5), ahead), 17)
    for x, name, color in ((148, "atom", GREEN), (186, "cat", PINK), (226, "cone", CYAN)):
        c.neon(name, tk.matrix((x, 13, far - 14.6), ahead), 9, color)
    # ---- ahead at the end of each straight ----
    add(bar((0.3, 7.6, 14.4), (232.4, 8.2, -45), "lrtd"))
    c.neon("space", tk.matrix((232.1, 8.5, -45), across_), 14, PINK)
    c.sign(wide_uv(0), tk.matrix((213, 14.6, 97.9), ahead), 11)
    c.neon("bowl", tk.matrix((213, 6.5, 97.9), ahead), 7.5, AMBER)
    c.sign(wide_uv(3), tk.matrix((140.6, 13.0, 90), (-1, 0, 0)), 9)
    c.neon("left", tk.matrix((140.6, 6.0, 90), (-1, 0, 0)), 6, CYAN)
    c.sign(advert_uv(3), tk.matrix((112, 12, 53.3), ahead), 21)
    c.neon("left", tk.matrix((112, 5.6, 53.3), ahead), 6.2, PINK)
    for z, y, k, facing, x in ((-8, 9, 1, (1, 0, 0), CORRIDOR[1] + 0.2), (10, 7, 2, (-1, 0, 0), CORRIDOR[0] - 0.2)):       # beside the ramp home
        c.sign(advert_uv(k), tk.matrix((x, y + 3, z), facing), 15)
    for z, k in ((-14, 0), (2, 5), (16, 11), (30, 8)):      # signs that stand out over it, high enough
        c.sign(tall_uv(k), tk.matrix((CORRIDOR[0] + 1.4, 15 - z * 0.1, z), ahead), 2.0, 4)
        c.sign(tall_uv((k + 4) % 12), tk.matrix((CORRIDOR[1] - 1.2, 16 - z * 0.1, z + 7), ahead), 2.0, 4)
    c.gate(m["over 1"] + 34, "past", CYAN)
    c.gate(m["over 2"] - 44, "light", PINK)
    c.gate(m["under 1"] - 26, "market", AMBER)
    for x, z, right in ((215, STREET, 0), (215, 88, 0), (148, 88, 0), (148, 15, 0), (268, 15, 1), (268, -105, 1), (112, -105, 1), (112, 45, 0)):
        d = np.hypot(road.p[:, 0] - x, road.p[:, 2] - z)
        # The canal street is also crossed by the ramp, but nowhere near a bend
        c.chevrons(road.s[int(np.argmin(d))], right)

    # ---- the deep city around, and towers behind the houses ----
    for x, z, s in ((318, 58, 1.25), (322, -42, 1.05), (225, -200, 1.3), (118, -190, 1.12), (392, -28, 1.5), (302, -178, 0.95)):
        turn = 45 * (x % 3)
        t.place(model("tower"), (x, DEEP, z), (0, turn, 0), s)
        # Rings of light around it. They fit its shape
        for k, (h, w) in enumerate(((42, 9.6), (57, 8.4), (70, 6.9), (82, 4.4))):
            ring = tk.box((2 * w, 0.7, 2 * w), (0, h, 0), "lamp", faces="lrfb").tinted((PINK, CYAN)[(k + x) % 2])
            c.far(ring.moved(tk.turned((x, DEEP, z), turn, s)))
    for x, z, s in ((148, 137, 1.3), (196, 138, 1.45), (86, 87, 1.35)):
        t.place(model("flats"), (x, -0.5, z), (0, 180, 0), s)
    keep = ((352, 15, 32), (268, -166, 22), (165, -172, 50), (330, -92, 16), (352, -150, 26), (84, -112, 22),
            (318, 58, 18), (322, -42, 16), (225, -200, 20), (118, -190, 17), (392, -28, 22), (302, -178, 15))
    count = 0
    for gx in np.arange(-141, 520, 23.0):
        for gz in np.arange(-330, 320, 23.0):
            x, z = gx + rng.uniform(-5, 5), gz + rng.uniform(-5, 5)
            d = np.hypot(c.p[:, 0] - x, c.p[:, 2] - z).min()
            deep = x > EDGE[0] + 9 or z < EDGE[1] - 9
            behind = z > (160 if x < 240 else 140) and x < EDGE[0] - 9 or x < WEST - 26 and z > EDGE[1] + 9 and abs(z + 58.4) > 13
            if math.hypot(x - 185, z + 8) > 322 or d < 22 or not (deep or behind) or any(math.hypot(x - a, z - b) < r + 8 for a, b, r in keep):
                continue
            w, l = rng.uniform(11, 17, 2)
            top = rng.uniform(38, 88) if behind else rng.uniform(-24, 2) if d < 48 else rng.uniform(-18, 26) if d < 95 else rng.uniform(-5, 62)
            if deep and abs(z + 58.4) < 14:             # below the railway
                top = min(top, 10)
            c.tower(x, z, w, l, DEEP if deep else 0, top, None if rng.random() > 0.16 else (PINK, CYAN, VIOLET, AMBER)[rng.integers(4)])
            count += 1
            if deep and d < 95 and rng.random() < 0.5:
                c.roof(x - w / 2, x + w / 2, z - l / 2, z + l / 2, top, 2)
    # Streams of traffic: on roads in the deep city, and through the air
    for a, b, y, wide in (((300, -340), (300, 300), -30, 9), ((372, -330), (372, 300), -14, 9), ((-150, -140), (500, -140), -34, 9), ((-150, -204), (510, -204), -10, 9),
                          ((300, 34), (520, 34), 8, 6), ((-150, -232), (440, -232), 26, 6), ((332, 300), (332, -300), 44, 6), ((-150, 118), (500, 118), 52, 6)):
        a, b = np.array(a, float), np.array(b, float)
        n = int(np.linalg.norm(b - a) // 40)
        s = tk.unit(np.array([(b - a)[1], 0, -(b - a)[0]])) * wide / 2
        q, up = tk.Mesh("traffic"), np.array([0, 1.5, 0])
        for i in range(n):
            p0, p1 = (np.array([*(a + (b - a) * k / n), y])[[0, 2, 1]] for k in (i, i + 1))
            q.quad(p1 - s, p1 + s, p0 + s, p0 - s, ((0, -1), (1, -1), (1, 0), (0, 0)))
            if y > 0:                   # in the air they are also seen from the side
                q.quad(p0 + up, p1 + up, p1 - up, p0 - up, ((0, 0), (0, -1), (1, -1), (1, 0)))
            else:
                c.far(tk.box(np.abs(p1 - p0) + np.abs(s) * 2 + [0, 1.2, 0], (p0 + p1) / 2 - [0, 1.4, 0], "dark", 8, "lrfbt"))
        t.moving_picture(q, dy=0.10 if y < 0 else 0.16)
    for x, z, color in ((330, 60, CYAN), (300, -210, PINK), (120, -220, VIOLET), (420, -100, AMBER)):      # searchlights
        q = tk.Mesh("beam").quad((-22, 170, 40), (10, 170, 40), (4, 0, 0), (-4, 0, 0), cuts=(1, 4), color=color * 0.6)
        c.far(q.moved(tk.turned((x, 0, z), 20)), q.moved(tk.turned((x, 0, z), 110)))
    print(f"city: {count} towers in the distance")
