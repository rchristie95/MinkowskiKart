"""World A of the track Wormhole: the mountain circuit in the morning. Used by
generate_wormhole_worlds.py."""

import math

import numpy as np
from PIL import Image, ImageDraw

import trackkit as tk
from wormhole_keep import kept

CASTLE = (-424.0, 124.0)        # on a hill ahead of the start straight
VILLAGE = (-340.0, 142.0)       # below the castle
KNOLL = (-190.0, 36.0)          # with a chapel, in the middle of the circuit
FARM = (-122.0, 128.0)          # behind the bend at the end of the lap
END = -62.0                     # nothing grows beyond this x, there is the mountain


# --------------------------------------------------------------------------- #
# Pictures
# --------------------------------------------------------------------------- #
def paint(width, height, draw, color=(0, 0, 0), over=2):
    """Picture with alpha, drawn larger by draw(ImageDraw, factor). Clear parts
    keep the colour, so that no dark edge appears around leaves."""
    image = Image.new("RGBA", (width * over, height * over), tuple(int(c * 255) for c in color) + (0,))
    draw(ImageDraw.Draw(image), over)
    a = np.asarray(image, float).reshape(height, over, width, over, 4)
    alpha = a[..., 3:].mean((1, 3)) / 255
    rgb = (a[..., :3] * a[..., 3:]).mean((1, 3)) / 255 / 255 / np.maximum(alpha, 1e-3)
    return np.dstack([np.where(alpha > 0.02, rgb, color), alpha])


def to8(c, alpha=1.0):
    return tuple(int(np.clip(x, 0, 1) * 255) for x in c) + (int(alpha * 255),)


@kept()
def spruce_picture(w=512, h=256, seed=2):
    """Skirt of a spruce: branches that hang down, with a ragged lower edge."""
    rng = np.random.default_rng(seed)

    def draw(d, k):
        for layer in range(4):
            for i in range(46):
                x = rng.uniform(0, w)
                tip = h * (0.42 + 0.17 * layer + rng.uniform(-0.06, 0.08))
                wide = w * rng.uniform(0.016, 0.030)
                g = 0.36 + 0.11 * layer + rng.uniform(-0.05, 0.05)
                c = np.array([0.50, 0.74, 0.46]) * g
                for shift in (-w, 0, w):
                    a = x + shift
                    d.polygon([(int(p * k), int(q * k)) for p, q in (
                        (a - wide * 0.7, -4), (a + wide * 0.7, -4), (a + wide, tip * 0.75),
                        (a + wide * 0.35, tip * 0.88), (a, tip), (a - wide * 0.4, tip * 0.86), (a - wide, tip * 0.72))], to8(c))
                    for j in range(7):          # needles, lighter at the tips
                        y = tip * (0.25 + 0.1 * j)
                        d.line([(int(a * k), int(y * k)), (int((a + wide * 1.5) * k), int((y + 11) * k))], to8(c * 1.35), k)
                        d.line([(int(a * k), int(y * k)), (int((a - wide * 1.5) * k), int((y + 11) * k))], to8(c * 1.2), k)
    return paint(w, h, draw, (0.12, 0.25, 0.13))


@kept()
def leaves_picture(size=256, seed=4):
    """A round bunch of leaves, light grey green: trees and bushes tint it."""
    rng = np.random.default_rng(seed)

    def draw(d, k):
        for i in range(620):
            a, r = rng.uniform(0, 2 * math.pi), size * 0.46 * rng.uniform(0, 1) ** 0.6
            x, y = size / 2 + r * math.cos(a), size / 2 + r * math.sin(a)
            g = 0.45 + 0.45 * i / 620 + rng.uniform(-0.10, 0.10) - 0.12 * (y / size - 0.5)
            t, l, w = rng.uniform(0, math.pi), size * 0.042, size * 0.021
            c, s = math.cos(t), math.sin(t)
            d.polygon([(int((x + p * c - q * s) * k), int((y + p * s + q * c) * k)) for p, q in
                       ((-l, 0), (-l * 0.3, w), (l * 0.5, w * 0.8), (l, 0), (l * 0.5, -w * 0.8), (-l * 0.3, -w))],
                      to8(np.array([0.92, 1.0, 0.86]) * g))
    return paint(size, size, draw, (0.5, 0.55, 0.45))


FLOWERS = ((0.98, 0.98, 0.95), (0.90, 0.16, 0.10), (0.30, 0.36, 0.92), (1.0, 0.82, 0.10))


@kept(FLOWERS)
def tufts_picture(cell=128, seed=6):
    """Five tufts next to each other: grass, and grass with four kinds of flowers."""
    rng = np.random.default_rng(seed)

    def draw(d, k):
        for n in range(5):
            for i in range(46):
                x = cell * (n + rng.uniform(0.14, 0.86))
                top = cell * rng.uniform(0.25, 0.75)
                lean = cell * rng.uniform(-0.13, 0.13)
                end = min(max(x + lean, cell * (n + 0.03)), cell * (n + 0.97))
                g = rng.uniform(0.45, 0.95)
                c = np.array([0.50, 0.72, 0.26]) * g
                d.polygon([(int((x - 2.2) * k), int(cell * k)), (int((x + 2.2) * k), int(cell * k)),
                           (int(end * k), int(top * k))], to8(c))
            for i in range(9 if n else 0):
                x, y, r = cell * (n + rng.uniform(0.12, 0.88)), cell * rng.uniform(0.12, 0.55), cell * rng.uniform(0.035, 0.055)
                d.line([(int(x * k), int(y * k)), (int((x + rng.uniform(-6, 6)) * k), int(cell * k))], to8((0.30, 0.50, 0.18)), 2 * k)
                for a in range(6):
                    p, q = x + r * math.cos(a * 1.047), y + r * 0.8 * math.sin(a * 1.047)
                    d.ellipse([int((p - r * 0.62) * k), int((q - r * 0.62) * k), int((p + r * 0.62) * k), int((q + r * 0.62) * k)],
                              to8(np.array(FLOWERS[n - 1]) * rng.uniform(0.85, 1.0)))
                d.ellipse([int((x - r * 0.4) * k), int((y - r * 0.4) * k), int((x + r * 0.4) * k), int((y + r * 0.4) * k)],
                          to8((0.98, 0.78, 0.12) if n != 4 else (0.75, 0.45, 0.05)))
    return paint(cell * 5, cell, draw, (0.35, 0.5, 0.2))


BOARDS = (("MINKOWSKI KART", (0.96, 0.96, 0.94), (0.10, 0.16, 0.42)),
          ("LORENTZ TYRES  shorter at speed", (0.98, 0.84, 0.12), (0.12, 0.12, 0.12)),
          ("NOETHER  conserving since 1918", (0.12, 0.42, 0.26), (0.98, 0.96, 0.88)),
          ("HEISENBERG NAVI  you are probably here", (0.80, 0.12, 0.10), (1.0, 1.0, 1.0)),
          ("SCHRÖDINGER CAT FOOD  open to find out", (0.98, 0.98, 0.96), (0.78, 0.14, 0.12)),
          ("GALILEI BRAKES  feel no difference", (0.12, 0.34, 0.70), (1.0, 1.0, 1.0)),
          ("DOPPLER PAINT  red when leaving", (0.95, 0.48, 0.10), (0.10, 0.10, 0.12)),
          ("TUNNEL AHEAD  probability 100 %", (0.10, 0.10, 0.12), (0.98, 0.86, 0.25)))


@kept(BOARDS)
def boards_picture(width=1024, row=128):
    out = []
    for text, back, ink in BOARDS:
        big, _, small = text.partition("  ")
        c = np.broadcast_to(np.array(back), (row, width, 3)).copy()
        k = int(width * (0.50 if small else 1.0))
        c[:, :k] = tk.text_picture(big, k, row, ink, back, font="title", fill=0.88)
        if small:
            c[:, k:] = tk.text_picture(small, width - k, row, ink, back, fill=0.86, bold=0.03)
        c[:5], c[-5:] = np.array(ink) * 0.8, np.array(ink) * 0.8
        out.append(c)
    return np.concatenate(out)


def planks(size=256, seed=8, count=8, color=(0.50, 0.33, 0.19)):
    """Wood: boards that lie across the picture."""
    u, v = tk.grid(size)
    rng = np.random.default_rng(seed)
    tone = rng.uniform(0.75, 1.15, count)[(v * count).astype(int)]
    grain = tk.noise(size, 4, 5, seed)[(np.arange(size) * 6) % size][:, (np.arange(size) // 6)]
    gap = np.abs((v * count) % 1 - 0.5) > 0.46
    c = np.asarray(color) * (tone * (0.75 + 0.5 * grain) * (1 - 0.6 * gap))[..., None]
    return np.clip(c, 0, 1)


def stones(size=256, rows=8, seed=5, color=(0.58, 0.54, 0.47)):
    """Masonry, and its heights for a normal map."""
    u, v = tk.grid(size)
    r = (v * rows).astype(int)
    x = u * rows / 1.8 + (r % 2) * 0.5
    k = max(1, round(rows / 1.8))
    x = u * k + (r % 2) * 0.5
    i = np.floor(x).astype(int) % k
    tone = np.random.default_rng(seed).uniform(0.72, 1.18, (rows, k))[r, i]
    edge = np.minimum(np.minimum(x % 1, 1 - x % 1) * size / k, np.minimum(v * rows % 1, 1 - v * rows % 1) * size / rows)
    flat = np.clip(edge / 5, 0, 1)
    n = tk.noise(size, 10, 4, seed)
    c = np.asarray(color) * (tone * (0.8 + 0.4 * n) * (0.55 + 0.45 * flat))[..., None]
    return np.clip(c, 0, 1), flat * 0.8 + n * 0.3


def balloon_picture(size=256):
    """Stripes for the envelopes, and at the bottom the basket."""
    u, v = tk.grid(size)
    s = (u * 12).astype(int) % 12
    c = np.where((s % 2 == 0)[..., None], (1.0, 1.0, 0.97), (1.0, 0.45, 0.35))
    c = np.where((np.abs(v - 0.42) < 0.035)[..., None], (1.0, 0.85, 0.35), c)
    c = np.where((v > 0.9)[..., None], np.array([0.48, 0.32, 0.16]) * (0.7 + 0.5 * ((u * 24 + (v * 40).astype(int)) % 2 > 1))[..., None], c)
    return c


# --------------------------------------------------------------------------- #
# Plants
# --------------------------------------------------------------------------- #
def spruce(rings=5, sides=8, seed=0):
    """A spruce of 10 m."""
    rng = np.random.default_rng(seed)
    m = tk.Mesh("spruce")
    a = np.linspace(0, 2 * math.pi, sides + 1) + rng.uniform(0, 1)
    for k in range(rings):
        f = k / max(rings - 1, 1)
        low, r, h = 0.9 + 6.9 * f, 2.5 * (1 - f) + 0.55 * f, 3.6 * (1 - f) + 2.0 * f
        drop = rng.uniform(-0.25, 0.25, sides)
        ring = lambda radius, y: np.stack([np.sin(a + k) * radius, np.broadcast_to(y, a.shape), np.cos(a + k) * radius], 1)
        lower = ring(r * np.append(1 + drop * 0.4, 1 + drop[0] * 0.4), low + np.append(drop, drop[0]))
        upper = ring(0.10 * r, low + h)
        out = tk.unit(ring(1.0, 0.0))
        u = np.linspace(0, 2.0 if sides > 6 else 1.5, sides + 1) + k * 0.37
        i = np.arange(sides)
        n = sides + 1
        tri = np.concatenate([np.stack([i, i + n + 1, i + 1], 1), np.stack([i, i + n, i + n + 1], 1)])
        m.add(np.concatenate([upper, lower]), np.concatenate([tk.unit(out + [0, 1.2, 0]), tk.unit(out + [0, 0.5, 0])]),
              np.concatenate([np.stack([u, 0 * u], 1), np.stack([u, 0 * u + 1], 1)]), tri,
              np.concatenate([np.full((n, 3), 0.75 + 0.25 * f), np.full((n, 3), 0.95 + 0.25 * f)]))
    if rings > 3:       # inside of the lowest skirt, or a near tree on a hill is a bare trunk from below
        p, n, uv, tri, c = m.data
        k = 2 * (sides + 1)
        m.join(tk.Mesh("spruce").add(p[:k], n[:k], uv[:k], tri[:2 * sides], 0.55 * c[:k]).flipped())
    return m


def leafy(cards=13, seed=0, size=(2.6, 2.3), middle=5.6, card=3.6, turn_up=0.5):
    """Crown of a broad-leaved tree of 8 m: bunches of leaves around its middle."""
    rng = np.random.default_rng(seed)
    m = tk.Mesh("leaves")
    c = np.array([0, middle, 0])
    for i in range(cards):
        # Evenly spread directions
        y = 1 - 2 * (i + 0.5) / cards
        a = i * 2.39996
        d = np.array([math.sqrt(1 - y * y) * math.cos(a), y, math.sqrt(1 - y * y) * math.sin(a)])
        p = c + d * [size[0], size[1], size[0]] * rng.uniform(0.55, 0.85)
        f = tk.unit(d + rng.uniform(-0.6, 0.6, 3))
        r = tk.unit(np.cross([0, 1, 0], f), (1, 0, 0))
        t = np.cross(f, r)
        a = rng.uniform(0, math.pi)
        r, t = r * math.cos(a) + t * math.sin(a), t * math.cos(a) - r * math.sin(a)
        w = card / 2 * rng.uniform(0.85, 1.15)
        q = np.array([p + (-r + t) * w, p + (r + t) * w, p + (r - t) * w, p + (-r - t) * w])
        light = np.clip(0.72 + 0.40 * (q[:, 1] - c[1]) / (size[1] + w), 0.4, 1.1)
        m.add(q, tk.unit((q - c) * [1, 1.3, 1] + [0, 0.6, 0]), [(0, 0), (1, 0), (1, 1), (0, 1)],
              [(0, 1, 2), (0, 2, 3)] if np.dot(np.cross(q[1] - q[0], q[2] - q[0]), d) > 0 else [(0, 2, 1), (0, 3, 2)],
              light[:, None] * np.ones(3))
    return m


def tuft_mesh(kind):
    """Two crossed cards of the picture tufts, 1 m wide. Red is how far the shader
    for grass moves a vertex."""
    m = tk.Mesh("tufts")
    u0, u1 = kind / 5 + 0.004, (kind + 1) / 5 - 0.004
    for a in (0.3, 1.87):
        x, z = 0.5 * math.cos(a), 0.5 * math.sin(a)
        m.add([(-x, 0.62, -z), (x, 0.62, z), (x, -0.06, z), (-x, -0.06, -z)], [0, 1, 0],
              [(u0, 0.01), (u1, 0.01), (u1, 0.99), (u0, 0.99)], [(0, 1, 2), (0, 2, 3)],
              [(0.16, 0, 0), (0.16, 0, 0), (0, 0, 0), (0, 0, 0)])
    return m


# --------------------------------------------------------------------------- #
# Buildings and things
# --------------------------------------------------------------------------- #
def rock(material="rock", seed=0, segments=9, rings=6):
    """Boulder of about 2 m."""
    rng = np.random.default_rng(seed)
    p, n, uv, tri, c = tk.sphere(1.0, material, segments, rings).data
    key = np.round(p, 3)
    _, first, back = np.unique(key, axis=0, return_index=True, return_inverse=True)
    k = rng.uniform(0.75, 1.2, len(first))[back.ravel()]
    q = p * k[:, None] * [1.15, 0.8, 0.95]
    flat = tk.unit(np.cross(q[tri[:, 1]] - q[tri[:, 0]], q[tri[:, 2]] - q[tri[:, 0]]))
    m = tk.Mesh(material)
    return m.add(q[tri].reshape(-1, 3), np.repeat(flat, 3, 0), (uv * [2, 1])[tri].reshape(-1, 2),
                 np.arange(len(tri) * 3).reshape(-1, 3))


def beam(a, b, thick, material, faces="lrtdfb", tile=2.0):
    """A straight bar from a to b."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    length = np.linalg.norm(b - a)
    thick = np.broadcast_to(thick, (2,))
    up = (0, 1, 0) if abs((b - a)[1]) < 0.99 * length else (1, 0, 0)
    m = tk.box((thick[0], thick[1], length), (0, -thick[1] / 2, 0), material, tile, faces)
    return m.moved(tk.matrix((a + b) / 2, b - a, up))


def fence(points, hills, material="wood"):
    """Wooden fence over the ground along (x, z): posts, and two bars."""
    q = np.asarray(points, float)
    y = hills(q[:, 0], q[:, 1])
    p = np.stack([q[:, 0], y, q[:, 1]], 1)
    m = tk.Mesh(material)
    for i in range(len(p)):
        m.join(tk.box((0.13, 1.35, 0.13), p[i] - [0, 0.25, 0], material, 1.0, "lrfbt"))
        if i + 1 < len(p):
            for h in (0.45, 0.88):
                m.join(beam(p[i] + [0, h, 0], p[i + 1] + [0, h, 0], (0.05, 0.13), material, faces="lrt"))
    return m


def seat_rows(length, rows=9, rise=0.48, deep=0.85):
    """Steps of a grandstand, seen from -z. Its first row is at z = 0."""
    m = tk.Mesh("wood")
    for k in range(rows):
        m.join(tk.box((length, rise * (k + 1) + 3.2, deep), (0, -2.2, deep * (k + 0.5)), "wood", 3.0, "bt", max_edge=6))
    side = [(0, -2.2), (0, rise + 1.0)]
    for k in range(rows):
        side += [(deep * k, rise * (k + 1) + 1.0), (deep * (k + 1), rise * (k + 1) + 1.0)]
    q = np.array(side[:2] + side[3:] + [(deep * rows, -2.2)])
    tri = tk.triangulate(q if tk._area(q) > 0 else q[::-1])
    q = q if tk._area(q) > 0 else q[::-1]
    for s in (-1, 1):
        p = np.stack([np.full(len(q), s * length / 2), q[:, 1], q[:, 0]], 1)
        m.add(p, [s, 0, 0], q / 3, tri[:, ::-1] if s < 0 else tri)
        m.add(p, [s, 0, 0], q / 3, tri if s < 0 else tri[:, ::-1])
    return m


def person(k, height=2.1):
    """Card of one of the eight people of the crowd, seen from -z."""
    w = height / 2
    return tk.Mesh("crowd").quad((-w / 2, height, 0), (w / 2, height, 0), (w / 2, 0, 0), (-w / 2, 0, 0),
                                 ((k / 8 + 0.002, 0.005), ((k + 1) / 8 - 0.002, 0.005), ((k + 1) / 8 - 0.002, 0.995), (k / 8 + 0.002, 0.995)))


def bird():
    """Seen from below and above: two wings with a bend."""
    m = tk.Mesh("dark")
    for s in (-1, 1):
        q = [(0, 0, 0.35), (s * 0.75, 0.22, 0.12), (s * 0.7, 0.20, -0.18), (0, 0, -0.35), (s * 1.6, 0.05, -0.25)]
        t = np.array([(0, 1, 2), (0, 2, 3), (1, 4, 2)])
        m.add(q, [0, 1, 0], (0, 0), t).add(q, [0, -1, 0], (0, 0), t[:, ::-1])
    return m


# --------------------------------------------------------------------------- #
# The world
# --------------------------------------------------------------------------- #
class Clear:
    """Where nothing may stand: the road, and places that are taken."""

    def __init__(self, road):
        self.p = road.p[:, [0, 2]][road.p[:, 0] < -40]
        self.taken = []

    def road(self, x, z):
        return np.hypot(self.p[:, 0] - x, self.p[:, 1] - z).min()

    def __call__(self, x, z, road, other=0.0):
        return self.road(x, z) > road and all((x - a) ** 2 + (z - b) ** 2 > (r + other) ** 2 for a, b, r in self.taken)


def materials(t):
    u, v = tk.grid(256)
    n = tk.noise(512, 6, 5, 3)
    fine = tk.noise(512, 64, 3, 4)
    blade = np.clip((tk.noise(512, 90, 2, 5) - 0.55) * 3, 0, 1)
    c = tk.blend((0.33, 0.41, 0.19), (0.50, 0.56, 0.28), n) * (0.72 + 0.5 * fine)[..., None]
    c = tk.blend(c, (0.60, 0.68, 0.32), blade * 0.35)
    t.material("grass", np.clip(c, 0, 1))
    t.material("verge", np.clip(c * [0.98, 1.08, 0.92], 0, 1))
    t.material("spruce", spruce_picture(), kind="cut")
    t.material("leaves", leaves_picture(), kind="cut", double=True)
    t.material("tufts", tufts_picture(), kind="cut", double=True, shader="grass")
    t.material("wood", planks())
    t.material("bark", planks(128, 3, 5, (0.32, 0.24, 0.17)))
    c, h = stones()
    t.material("stone", c, normal=tk.normal_map(h, 5))
    r = tk.noise(256, 5, 6, 7)
    t.material("rock", tk.blend((0.36, 0.35, 0.33), (0.66, 0.63, 0.57), r) * (0.8 + 0.4 * tk.noise(256, 30, 2, 3))[..., None],
               normal=tk.normal_map(r, 14))
    t.material("boards", boards_picture(), smooth=0.3)
    t.material("roof", np.clip(np.array([0.62, 0.20, 0.13]) * (0.7 + 0.5 * ((v * 16) % 1) * (0.8 + 0.4 * tk.noise(256, 16, 3, 2)))[..., None], 0, 1))
    t.material("balloon", balloon_picture())
    t.material("steel", np.array([0.66, 0.68, 0.70]) * (0.85 + 0.3 * tk.noise(128, 8, 4, 2))[..., None], smooth=0.55, metal=0.4)
    k = (v * 4).astype(int)
    tyre = np.where((k % 2 == 0)[..., None], (0.86, 0.10, 0.08), (0.92, 0.92, 0.90)) * (0.45 + 0.75 * np.sin((v * 4 % 1) * math.pi))[..., None]
    t.material("tyres", np.clip(tyre * (0.75 + 0.25 * np.abs(np.sin(u * 4 * math.pi)))[..., None], 0, 1))
    t.material("cloth", np.clip((0.8 + 0.25 * np.sin(u * 2 * math.pi * 2 + v * 3))[..., None] * np.ones(3), 0, 1), double=True)
    x = ((u * 32).astype(int) + (v * 4).astype(int)) % 2
    t.material("chequer", np.where(x[..., None] == 0, (0.08, 0.08, 0.08), (0.93, 0.93, 0.93)))
    t._material({"name": f"{t.ident}_crowd.png", "shader": "alphatest", "ignore": "Y", "backface-culling": "N"})
    t.textures["crowd"] = f"{t.ident}_crowd.png"


def build(t, road, m, hills, model):
    rng = np.random.default_rng(11)
    clear = Clear(road)
    ground = lambda x, z: float(hills(np.array([float(x)]), np.array([float(z)]))[0])
    length = road.length
    part = lambda a, b, step: np.arange(a, a + (b - a) % length, step) % length

    def beside(s, lateral):
        """Place on the ground next to the road, and the direction of the road."""
        p, _ = road.at(s, lateral), None
        return np.array([p[0], ground(p[0], p[2]), p[2]]), road.frame(s)[1][:, 2]

    # ---- castle, village, farm ----
    y = ground(*CASTLE)
    t.place(model("castle"), (CASTLE[0], y - 5.5, CASTLE[1]), (0, 122, 0), 1.3)
    clear.taken.append((*CASTLE, 34))
    t.place(model("church"), (KNOLL[0], ground(*KNOLL) - 0.5, KNOLL[1]), (0, 200, 0), 0.72)
    clear.taken.append((*KNOLL, 12))
    houses = [("church", 12, 6, 128, 1.0), ("inn", -14, -22, 118, 1.0), ("house", 14, -19, 140, 1.0), ("house", -8, 27, 130, 1.05),
              ("house", 26, 22, 122, 0.95), ("inn", -34, 12, 126, 0.95), ("house", -28, 38, 146, 1.0), ("house", 32, 4, 118, 0.9),
              ("house", -36, -30, 112, 1.0), ("house", 4, 46, 148, 1.0), ("house", 30, -36, 116, 1.0), ("house", 6, -44, 124, 1.05)]
    for name, dx, dz, turn, scale in houses:
        x, z = VILLAGE[0] + dx, VILLAGE[1] + dz
        if clear.road(x, z) > 17:
            t.place(model(name), (x, ground(x, z) - 0.3, z), (0, turn, 0), scale)
            clear.taken.append((x, z, 11))
    for dx, dz, turn, name in ((0, 0, 200, "house"), (17, 9, 225, "inn")):
        x, z = FARM[0] + dx, FARM[1] + dz
        t.place(model(name), (x, ground(x, z) - 0.3, z), (0, turn, 0))
        clear.taken.append((x, z, 12))

    # ---- start: gantry, line, grandstand ----
    start = m["start"]
    t.add(tk.Mesh("chequer").quad(*(road.at(start + a, b, 0.02) for a, b in ((0.8, -5.6), (0.8, 5.6), (-0.8, 5.6), (-0.8, -5.6))), cuts=(4, 1)))
    for side in (-1, 1):
        for q in (-0.7, 0.7):
            p = road.matrix(start + 3 + q, side * 9.6)
            t.add(tk.box((0.35, 9.6, 0.35), (0, -2, 0), "steel", 2, "lrfb").moved(p))
        for h in np.arange(0.5, 7.5, 1.4):
            a, b = road.at(start + 2.3, side * 9.6, h), road.at(start + 3.7, side * 9.6, h + 1.4)
            t.add(beam(a, b, 0.12, "steel"))
    for h in (6.2, 7.5):
        for q in (-0.7, 0.7):
            t.add(beam(road.at(start + 3 + q, -9.8, h), road.at(start + 3 + q, 9.8, h), 0.2, "steel"))
    sign = tk.Mesh("boards").quad((-8, 1.9, 0), (8, 1.9, 0), (8, 0, 0), (-8, 0, 0), ((0, 0.002), (1, 0.002), (1, 0.123), (0, 0.123)), (6, 1))
    for back in (False, True):
        t.add(sign.moved(road.matrix(start + (3.9 if back else 2.1), 0, 5.95, back=back)))
    where, facing = start + 34, 1
    long_, lateral = 52.0, 11.5
    p = road.at(where, lateral)
    base = tk.matrix(p, road.frame(where)[1][:, 0] * [1, 0, 1])      # z leads away from the road
    t.add(seat_rows(long_).moved(base))
    for x in np.linspace(-long_ / 2 + 0.3, long_ / 2 - 0.3, 6):
        t.add(tk.box((0.25, 9.0, 0.25), (x, 0, 7.9), "wood", 2, "lrfb").moved(base))
        t.add(beam((x, 8.9, 7.9), (x, 8.0, 0.2), 0.2, "wood").moved(base))
    roof = tk.Mesh("roof").quad((-long_ / 2 - 1, 9.1, 8.8), (long_ / 2 + 1, 9.1, 8.8), (long_ / 2 + 1, 8.1, -0.8), (-long_ / 2 - 1, 8.1, -0.8),
                                ((0, 0), (4, 0), (4, 1), (0, 1)), (12, 2))
    t.add(roof.moved(base), roof.flipped().using("wood").moved(base))
    t.add(tk.Mesh("boards").quad((-long_ / 2 - 1, 8.7, -0.85), (long_ / 2 + 1, 8.7, -0.85), (long_ / 2 + 1, 7.8, -0.85), (-long_ / 2 - 1, 7.8, -0.85),
                                 ((0, 0.002), (4, 0.002), (4, 0.123), (0, 0.123)), (16, 1)).moved(base))
    for row in range(9):
        for x in np.arange(-long_ / 2 + 0.6, long_ / 2 - 0.4, 0.78):
            if rng.random() < 0.84:
                t.add(person(rng.integers(8), rng.uniform(1.7, 2.0)).moved(base @ tk.turned(
                    (x + rng.uniform(-0.15, 0.15), 1.0 + 0.48 * (row + 1), 0.85 * (row + 0.45)), rng.uniform(-12, 12))))
    clear.taken.append((*p[[0, 2]], 20))
    for q in (-20, 20):
        clear.taken.append((*road.at(where + q, 15)[[0, 2]], 13))

    # ---- advertising, tyres ----
    def board(s, side, kind, lateral=10.3, width=7.0):
        place, forward = beside(s, side * lateral)
        level = road.at(s, side * 6)[1]
        a = tk.Mesh("boards").quad((-width / 2, 1.15, 0), (width / 2, 1.15, 0), (width / 2, 0.05, 0), (-width / 2, 0.05, 0),
                                   ((0, kind / 8 + 0.002), (1, kind / 8 + 0.002), (1, (kind + 1) / 8 - 0.002), (0, (kind + 1) / 8 - 0.002)), (3, 1))
        # Turned a little towards the drivers who come
        d = tk.unit(road.frame(s)[1][:, 0] * side + forward * 0.55)
        at = tk.matrix((place[0], level + 0.35, place[2]), d * [1, 0, 1])
        t.add(a.moved(at), a.flipped().using("wood").moved(at @ tk.matrix((0, 0, 0.05))))
        for x in (-width * 0.38, width * 0.38):
            t.add(tk.box((0.12, 3.2, 0.12), (x, -2.4, 0.1), "wood", 1, "lrfb").moved(at))
    for i, q in enumerate(part(start - 78, start - 12, 11.0)):
        board(q, -1, (i + 1) % 7)
    for i, q in enumerate(part(start + 8, start + 44, 12.0)):
        board(q, -1, (i + 3) % 7)
    for q, side, kind in ((m["right"] - 26, -1, 1), (m["right"] - 14, -1, 5), (m["hairpin out"] + 26, 1, 3), (m["hairpin out"] + 38, 1, 2),
                          (m["esses 1"] + 24, -1, 6), (m["esses 2"] - 4, 1, 4), (m["esses 2"] + 8, 1, 1), (m["throat 1 in"] - 40, -1, 7),
                          (m["throat 2 out"] + 30, -1, 5), (m["climb"] + 24, -1, 0), (m["straight"] - 40, 1, 2)):
        board(q, side, kind)
    tyre = tk.cylinder(0.42, 1.05, "tyres", 8)
    stacks = []
    for a, b, side in ((m["crest"] - 12, m["crest"] + 26, 1), (m["right"] - 12, m["right"] + 14, -1), (m["hairpin"] - 4, m["hairpin"] + 28, 1),
                       (m["esses 1"] - 12, m["esses 1"] + 12, -1), (m["esses 2"] - 14, m["esses 2"] + 14, 1), (m["climb"] - 8, m["climb"] + 22, -1)):
        stacks += [road.matrix(q, side * 9.75, -0.1) for q in part(a, b, 0.86)]
    t.add(tk.copies(tyre, stacks))

    # ---- hairpin: spectators on the bank, flags, tents, a tower ----
    people = []
    for q in part(m["hairpin in"] - 12, m["hairpin out"] + 12, 0.8):
        for row in range(6):
            if rng.random() < 0.62:
                p, forward = beside(q + rng.uniform(-0.3, 0.3), 11.8 + row * 1.5 + rng.uniform(-0.3, 0.3))
                if clear.road(p[0], p[2]) > 11:
                    people.append(person(rng.integers(8), rng.uniform(1.75, 2.1)).moved(tk.matrix(p, road.frame(q)[1][:, 0] * [1, 0, 1])))
    for q in np.concatenate([part(m["crest"] - 30, m["crest"] + 20, 1.1), part(m["esses 2"] - 20, m["esses 2"] + 16, 1.2),
                             part(m["climb"] + 6, m["climb"] + 44, 1.2)]):
        side = 1
        for row in range(2):
            if rng.random() < 0.6:
                p, _ = beside(q, side * (12.6 + 1.4 * row + rng.uniform(-0.3, 0.3)))
                people.append(person(rng.integers(8), rng.uniform(1.75, 2.1)).moved(tk.matrix(p, road.frame(q)[1][:, 0] * [side, 0, side])))
    t.add(*people)
    # A few whole figures next to the rail, where they are seen from the side
    for i, q in enumerate(np.concatenate([part(m["hairpin in"] - 4, m["hairpin out"], 5.2), part(start - 50, start - 14, 6.0)])):
        side = 1
        p, _ = beside(q, side * 10.8)
        h = tk.hpr(-road.frame(q)[1][:, 0] * [side, 0, side])
        t.place(model("fan1" if i % 2 else "fan2"), p, h, rng.uniform(0.86, 0.98))
    colors = ((0.95, 0.25, 0.18), (1.0, 0.82, 0.15), (0.20, 0.45, 0.95), (0.25, 0.75, 0.35), (0.95, 0.95, 0.95), (0.85, 0.35, 0.80))
    flag = tk.Mesh("cloth").quad((0, 6.0, 0), (1.9, 5.8, 0.25), (1.8, 4.7, 0.2), (0, 4.8, 0), cuts=(3, 1))
    poles, flags, tints = [], [], []
    for q in np.concatenate([part(m["hairpin in"] - 10, m["hairpin out"] + 10, 9.0), part(start + 6, start + 64, 9.5)]):
        p, forward = beside(q, 21.5)
        poles.append(tk.turned(p, 0))
        flags.append(tk.matrix(p, forward * [1, 0, 1]))
        tints.append(colors[len(tints) % 6])
    t.add(tk.copies(tk.box((0.09, 6.4, 0.09), (0, -0.3, 0), "steel", 2, "lrfb"), poles), tk.copies(flag, flags, tints))
    tent = tk.Mesh("cloth")
    for s in (-1, 1):
        tent.quad((0, 1.7, -1.6 * s), (0, 1.7, 1.6 * s), (1.5 * s, 0, 1.6 * s), (1.5 * s, 0, -1.6 * s))
        tent.add([(0, 1.7, 1.6 * s), (1.5, 0, 1.6 * s), (-1.5, 0, 1.6 * s)], [0, 0, s], (0.5, 0.5), [(0, 1, 2)])
    spots = []
    while len(spots) < 16:
        q, side = m["hairpin in"] + rng.uniform(0, (m["hairpin out"] - m["hairpin in"]) % length), rng.uniform(25, 40)
        p, _ = beside(q, side)
        if clear(p[0], p[2], 22, 2):
            spots.append(tk.turned(p - [0, 0.1, 0], rng.uniform(0, 360)))
            clear.taken.append((p[0], p[2], 2.6))
    t.add(tk.copies(tent, spots, [colors[i % 6] for i in range(len(spots))]))

    # ---- footbridge between the esses ----
    q = m["esses 1"] + 40
    bridge = tk.Mesh("wood")
    n = 14
    x = np.linspace(-14, 14, n + 1)
    high = 7.6 - 1.2 * (x / 14) ** 2
    for i in range(n):
        a, b = (x[i], high[i], 0), (x[i + 1], high[i + 1], 0)
        bridge.join(beam(a, b, (2.4, 0.25), "wood", tile=2.4))
        for z in (-1.15, 1.15):
            up = np.array([0, 1.1, z])
            bridge.join(beam(np.array(a) + up, np.array(b) + up, 0.14, "wood"), beam(np.array(a) + [0, 0, z], np.array(a) + up, 0.12, "wood"),
                        beam(np.array(a) + [0, 0.1, z], np.array(b) + up, 0.08, "wood"))
    for s in (-1, 1):
        for z in (-1.1, 1.1):
            bridge.join(beam((s * 11.2, -4, z), (s * 11.2, 6.7, z), 0.35, "wood"), beam((s * 11.2, 3.2, z), (s * 6.2, 7.2, z), 0.25, "wood"))
        for k in range(12):
            bridge.join(tk.box((0.55, 0.12, 2.3), (s * (14.2 + 0.5 * k), 6.3 - 0.55 * k, 0), "wood", 2, "tdlrb"))
    t.add(bridge.moved(road.matrix(q)))
    a = tk.Mesh("boards").quad((-4.4, 7.6, -1.32), (4.4, 7.6, -1.32), (4.4, 6.5, -1.32), (-4.4, 6.5, -1.32),
                               ((0, 0.877), (1, 0.877), (1, 0.998), (0, 0.998)), (4, 1))
    t.add(a.moved(road.matrix(q)), a.moved(road.matrix(q, back=True)))

    # ---- fences and hay, sheep ----
    for a, b, side, lateral in ((start - 90, start - 8, -1, 13.2), (start + 66, m["crest"] + 10, 1, 13.4), (m["right"] - 30, m["right"] + 30, 1, 12.6),
                                (m["hairpin out"] + 14, m["esses 1"] - 18, -1, 12.4), (m["esses 2"] + 16, m["throat 1 in"] - 40, 1, 12.8),
                                (m["esses 2"] + 10, m["throat 1 in"] - 34, -1, 12.8), (m["throat 2 out"] + 36, m["climb"] + 50, -1, 13.0)):
        q = np.array([road.at(s, side * lateral)[[0, 2]] for s in part(a, b, 3.0)])
        if len(q) > 1:
            t.add(fence(q, hills))
    bale = tk.cylinder(0.75, 1.3, "hay", 12).moved(tk.matrix((0, 0.72, -0.65), (0, 1, 0), (0, 0, 1)))
    t.material("hay", np.array([0.85, 0.68, 0.32]) * (0.65 + 0.5 * tk.noise(128, 24, 3, 2))[..., None])
    places = []
    for cx, cz, count in ((-140, -40, 6), (-120, 108, 7), (-232, 88, 5), (-262, 6, 5)):
        for _ in range(count):
            x, z = cx + rng.uniform(-14, 14), cz + rng.uniform(-14, 14)
            if clear(x, z, 14, 1):
                places.append(tk.turned((x, ground(x, z), z), rng.uniform(0, 360)))
    t.add(tk.copies(bale, places))
    for cx, cz, count in ((-137, -52, 7), (-146, 62, 7), (-240, 0, 5)):
        for _ in range(count):
            x, z = cx + rng.uniform(-11, 11), cz + rng.uniform(-11, 11)
            if clear(x, z, 13, 1):
                t.place(model("sheep"), (x, ground(x, z) - 0.03, z), (0, rng.uniform(0, 360), 0), rng.uniform(0.9, 1.15))
                clear.taken.append((x, z, 1))

    # ---- rocks on the castle hill and beside the portals ----
    kinds = [rock(seed=k) for k in range(3)]
    spots = [[], [], []]
    for i in range(70):
        a, r = rng.uniform(0, 2 * math.pi), rng.uniform(33, 48)
        x, z = CASTLE[0] + r * math.cos(a), CASTLE[1] + r * math.sin(a)
        spots[i % 3].append(tk.turned((x, ground(x, z) - 0.4, z), rng.uniform(0, 360), rng.uniform(0.8, 2.6)))
    for z0 in (-45, 45):
        for i in range(34):
            x, z = rng.uniform(-76, -62), z0 + rng.choice((-1, 1)) * rng.uniform(13.5, 27)
            if clear.road(x, z) > 12.5:
                spots[i % 3].append(tk.turned((x, ground(x, z) - 0.3, z), rng.uniform(0, 360), rng.uniform(1.0, 3.4)))
    # The rock above the portals, which also hides the flat side of the sky
    rough = tk.noise(64, 9, 3, 77)
    for s in (m["throat 1 in"], m["throat 2 out"]):
        px, pz = road.at(s)[0], road.at(s)[2]
        cliff = tk.Mesh("rock")
        gz = np.array([-46, -41, -36, -31, -26.5, -22, -18.5, -15.5, -12.6, -8.4, -4.2, 0, 4.2, 8.4, 12.6, 15.5, 18.5, 22, 26.5, 31, 36, 41, 46.0])
        gy = np.array([-1, 3, 7, 10.5, 13.2, 16, 19, 22])
        z, y = np.meshgrid(gz, gy)
        n = rough[(y * 1.7).astype(int) % 64, (z * 0.9 + 40 + s).astype(int) % 64]
        round_ = np.cos(z / 46 * 1.35)
        y = np.where(y > 13.3, 13.2 + (y - 13.2) * (0.35 + 1.0 * round_) + (n - 0.5) * 2.5, y)
        frame_ = (np.abs(z) < 13) & (y < 13.3)          # joins the wall of the portal
        out = np.where(frame_, 0.9, 1.2 + n * 4.5 * np.clip((24 - y) / 12, 0.15, 1))
        p = np.stack([np.where(y > 21, px + 0.2, px - out), y, pz + z], -1)
        for a in range(len(gy) - 1):
            for b in range(len(gz) - 1):
                if abs(gz[b] + gz[b + 1]) / 2 < 12.6 and gy[a + 1] < 13.3:
                    continue
                q = p[a:a + 2, b:b + 2].reshape(-1, 3)[[0, 2, 3, 0, 3, 1]]
                flat = np.cross(q[[1, 4]] - q[[0, 3]], q[[2, 5]] - q[[0, 3]])
                if flat[0][0] > 0:
                    q, flat = q[[0, 2, 1, 3, 5, 4]], -flat
                moss = tk.blend((1.0, 1.0, 1.0), (0.85, 1.0, 0.60), np.clip((q[:, 1] - 14) / 6, 0, 1))
                cliff.add(q, np.repeat(tk.unit(flat), 3, 0), q[:, [2, 1]] / 7 - np.floor(q[:, [2, 1]].min(0) / 7), np.arange(6).reshape(2, 3), moss)
        t.add(cliff)
        for i in range(18):         # and what stands on it
            a, b = rng.integers(4, len(gy) - 1), rng.integers(1, len(gz) - 2)
            u, v, size = rng.random(), rng.random(), rng.uniform(1.2, 2.6)
            q = (p[a, b] * (1 - u) + p[a + 1, b] * u) * (1 - v) + (p[a, b + 1] * (1 - u) + p[a + 1, b + 1] * u) * v
            # A third of it is in the cliff
            into = tk.unit(np.cross(p[a, b + 1] - p[a, b], p[a + 1, b] - p[a, b]))
            q = q + into * np.sign(into[0]) * size * 0.3
            spots[i % 3].append(tk.turned(q, rng.uniform(0, 360), size))
    for k, places in zip(kinds, spots):
        t.add(tk.copies(k, places, [np.full(3, rng.uniform(0.8, 1.1)) for _ in places]))

    # ---- forest ----
    wood = tk.noise(256, 7, 3, 21)

    def density(x, z):
        """How thick the forest is, 0 to 1."""
        k = wood[int(z * 0.42) % 256, int(x * 0.42) % 256]
        d = np.clip((k - 0.50) * 3.2, 0, 0.7)
        far = math.hypot(x + 185, z - 10)
        d += np.clip((far - 165) / 60, 0, 1) * 0.6
        esses = math.hypot(x + 205, z + 72)
        d += np.clip((95 - esses) / 40, 0, 1) * 0.9          # the esses lead through a wood
        d -= np.clip((62 - math.hypot(x - VILLAGE[0], z - VILLAGE[1])) / 15, 0, 1)
        d -= np.clip((52 - math.hypot(x - CASTLE[0], z - CASTLE[1])) / 8, 0, 1) * 0.9
        d -= np.clip((36 - math.hypot(x - KNOLL[0], z - KNOLL[1])) / 8, 0, 1)
        return d
    near = [[], [], []]
    far, crowns, trunks = [[], [], []], [[], [], []], []          # near, far, and very far
    tints = {k: [] for k in ("n0", "n1", "n2", "f0", "f1", "f2", "c0", "c1", "c2")}
    grid = {}
    tries = 0
    while tries < 9000:
        tries += 1
        x, z = rng.uniform(-515, -64), rng.uniform(-300, 320)
        r = clear.road(x, z)
        if r < 13.5 or rng.random() > density(x, z) or math.hypot(x + 185, z - 10) > 325:
            continue
        gap = 3.6 if r < 45 else 6.5
        cell = (int(x // 8), int(z // 8))
        if any((x - a) ** 2 + (z - b) ** 2 < gap * gap for i in (-1, 0, 1) for j in (-1, 0, 1) for a, b in grid.get((cell[0] + i, cell[1] + j), ())):
            continue
        if not clear(x, z, 13.5, 2.5):
            continue
        grid.setdefault(cell, []).append((x, z))
        y = ground(x, z) - 0.25
        if rng.random() < 0.70 or r > 70:
            place = tk.turned((x, y, z), rng.uniform(0, 360), rng.uniform(0.85, 1.75) * (1 if r < 70 else 1.2))
            tone = np.array([rng.uniform(0.85, 1.25), rng.uniform(0.95, 1.15), rng.uniform(0.75, 1.0)]) * rng.uniform(0.8, 1.1)
            if r < 55:
                k = rng.integers(3)
                near[k].append(place)
                tints[f"n{k}"].append(tone)
                trunks.append(place)
            else:
                k = rng.integers(2) if r < 105 else 2
                far[k].append(place)
                tints[f"f{k}"].append(tone)
        else:
            k = rng.integers(3)
            place = tk.turned((x, y, z), rng.uniform(0, 360), rng.uniform(0.75, 1.35))
            crowns[k].append(place)
            tints[f"c{k}"].append(np.array([rng.uniform(0.48, 0.85), rng.uniform(0.74, 0.92), rng.uniform(0.22, 0.38)]))
            trunks.append(place)
    # Fruit trees in blossom, at the farm and in the village
    for cx, cz, count, size in ((FARM[0] - 4, FARM[1] - 16, 11, 24), (VILLAGE[0] + 34, VILLAGE[1] - 4, 16, 42), (-128, 78, 7, 13), (-262, 88, 6, 15)):
        for _ in range(count):
            x, z = cx + rng.uniform(-size, size), cz + rng.uniform(-size, size)
            if clear(x, z, 13.5, 3):
                k = rng.integers(3)
                place = tk.turned((x, ground(x, z) - 0.2, z), rng.uniform(0, 360), rng.uniform(0.55, 0.8))
                crowns[k].append(place)
                tints[f"c{k}"].append(np.array([1.0, 0.68, 0.80]) if rng.random() < 0.6 else np.array([1.0, 0.94, 0.96]))
                trunks.append(place)
                clear.taken.append((x, z, 3))
    for k in range(3):
        t.add(tk.copies(spruce(5, 8, k), near[k], tints[f"n{k}"]))
        t.add(tk.copies(leafy(14, k), crowns[k], tints[f"c{k}"]))
    for k in range(3):
        t.add(tk.copies(spruce(3 - k // 2, 6 - k // 2, k + 5), far[k], tints[f"f{k}"]), chunk=200)
    t.add(tk.copies(tk.cylinder(0.24, 5.2, "bark", 5, 0.12), trunks))

    # ---- bushes, grass and flowers near the road ----
    bush, places, tones = leafy(5, 9, (0.7, 0.45), 0.55, 1.5), [], []
    kinds = [tuft_mesh(k) for k in range(5)]
    spots = [[] for _ in kinds]
    for q in np.arange(0, length, 1.0):
        if road.at(q)[0] > END:
            continue
        kind = 1 + int(tk.noise(64, 6, 2, 9)[int(q / 7) % 64, 5] * 3.99)
        for side in (-1, 1):
            for _ in range(3):
                lateral = 9.7 + rng.exponential(2.6)
                p, _ = beside(q + rng.uniform(-0.5, 0.5), side * lateral)
                if lateral < 24 and clear(p[0], p[2], 9.6, 0):
                    # The bank next to the rail lies above the ground
                    bank = road.at(q, side * lateral, (9.6 - lateral) * 0.48)[1]
                    p[1] = max(p[1], bank if lateral < 14.5 else -99)
                    k = kind if rng.random() < 0.42 else 0
                    spots[k].append(tk.turned(p, rng.uniform(0, 180), rng.uniform(0.7, 1.3)))
            if rng.random() < 0.10:
                lateral = rng.uniform(13.5, 20)
                p, _ = beside(q, side * lateral)
                if clear(p[0], p[2], 13, 1):
                    places.append(tk.turned(p - [0, 0.1, 0], rng.uniform(0, 360), rng.uniform(0.8, 1.7)))
                    tones.append(np.array([rng.uniform(0.45, 0.7), rng.uniform(0.7, 0.88), 0.32]))
    t.add(tk.copies(bush, places, tones))
    for k, s in zip(kinds, spots):
        if s:
            t.add(tk.copies(k, s))

    # ---- balloons and birds ----
    a = np.linspace(-math.pi / 2, math.pi / 2, 13)
    skin = [(0.9, -7.6)] + [(6 * math.cos(x) * (1 if x > 0 else 1 - 0.18 * math.sin(-x)), 6.4 * math.sin(x) - (0.8 * math.sin(-x) if x < 0 else 0)) for x in a[1:-1]] + [(0, 6.4)]
    envelope = tk.lathe(skin, "balloon", 18, 1, 0.88)
    basket = tk.box((1.5, 1.2, 1.5), (0, -11.2, 0), "balloon", uv=((0, 0.91), (1, 0.91), (1, 0.99), (0, 0.99)))
    ropes = [beam((x * 0.7, -10, z * 0.7), (x * 0.9, -7.4, z * 0.9), 0.05, "dark", faces="lrtd") for x in (-1, 1) for z in (-1, 1)]
    tones = ((1.0, 0.95, 0.9), (0.45, 0.75, 1.0), (1.0, 1.0, 0.40), (0.65, 1.0, 0.6))
    for k, (x, y, z, period) in enumerate(((-300, 62, 60, 37), (-112, 50, -4, 31), (-250, 74, -128, 43), (-395, 58, 30, 41))):
        b = t.model(f"balloon{k}", envelope.tinted(tones[k]), basket, *ropes)
        t.animate(b, (x, y, z), curves={"LocY": [(0, y), (period / 2, y + 7), (period, y)], "RotY": [(0, 0), (period * 3, 360)]}, smooth=False)
    flock = [bird().moved(tk.turned((dx, 0, dz), 0, 0.9)) for dx, dz in ((0, 0), (-2, -1.8), (2, -1.9), (-4.1, -3.5), (4.2, -3.8), (-6, -5.7), (6.3, -5.2))]
    f = t.model("birds", *flock)
    for k, (cx, y, cz, r, period) in enumerate(((-300, 48, 128, 38, 26), (-290, 34, 90, 45, 31), (-190, 30, -60, 40, 29))):
        a = np.linspace(0, 2 * math.pi, 25)
        curves = {"LocX": [(period * i / 24, cx + r * math.cos(x)) for i, x in enumerate(a)],
                  "LocZ": [(period * i / 24, cz + r * math.sin(x)) for i, x in enumerate(a)],
                  "RotY": [(0, 0), (period, -360)],
                  "ScaleY": [(i * 0.28, 1.0 if i % 2 == 0 else -0.8) for i in range(3)]}
        t.animate(f, (cx + r, y, cz), curves=curves)
    print(f"mountains: {sum(map(len, near))} spruces near and {sum(map(len, far))} far, {sum(map(len, crowns))} trees with leaves, "
          f"{sum(map(len, spots))} tufts, {len(people)} people as pictures")

