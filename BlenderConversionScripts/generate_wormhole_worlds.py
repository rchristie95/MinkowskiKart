#!/usr/bin/env python3
"""Generates the race track Wormhole (stk-assets/tracks/wormhole_worlds).

  python BlenderConversionScripts/generate_wormhole_worlds.py

For tests, the race can start at another place, e.g. just before the city:

  python BlenderConversionScripts/generate_wormhole_worlds.py
      --start 460 --folder ../mk-test/NAME/stk-assets/tracks/wormhole_worlds

Two worlds, connected by two tunnels ("throats"): A is a mountain circuit in the
morning (x < -PLANE), B a city at night (x > PLANE). Each has its own sky dome,
which is cut off flat on the side of the other world and only seen from inside.
So neither world is seen from the other, except through a throat. The sun, the
light of the sky, fog and rain also differ, see <light-region> in
src/tracks/light_region.hpp. What a camera sees has the light of its own place.

The scenery of the worlds is in wormhole_mountains.py and wormhole_city.py, and
wormhole_models.py converts the models that were made with Meshy.

The needed tools and the pitfalls are described in doc/track-sketches/TRACKKIT.md.
Coordinates: x right (east), y up, z forwards (north), in metres.
"""

import argparse
import math
import shutil
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import trackkit as tk  # noqa: E402
import wormhole_city as city  # noqa: E402
import wormhole_mountains as mountains  # noqa: E402
from wormhole_keep import kept  # noqa: E402

IDENT = "wormhole_worlds"
WIDTH = 12.0
# Morning, from the south. Its x is never positive: the flat side of the dome of world A
# would throw a shadow on the land before the portals
SUN = np.array([-8.0, 88.0, -80.0])
PLANE = 60.0            # the mouths of the throats, and the flat side of the domes
THROAT_Z = 45.0         # the throats are at z = -45 (to the city) and 45 (home)
DOME = 340.0            # radius of the sky domes
CENTER_A = np.array([-185.0, 0.0, 10.0])
CENTER_B = np.array([185.0, 0.0, -8.0])
SKYWAY = 9.0            # height of the upper level of the city


# --------------------------------------------------------------------------- #
# The road
# --------------------------------------------------------------------------- #
# Corners (x, z, radius) of the middle of the road, in driving order
CORNERS_A = [
    (-108, 45, 48),         # out of the throat, uphill to the right
    (-152, 122, 40),        # left, onto the start straight
    (-292, 132, 34),        # crest, then down to the left
    (-256, 42, 28),         # right
    (-330, 16, 25),         # banked hairpin, first half
    (-305, -47, 25),        # and second half
    (-222, -30, 34),        # esses through the forest: right
    (-168, -98, 32),        # left
    (-112, -45, 38),        # right, into the throat
]
CORNERS_B = [
    (215, -45, 20),         # canal street
    (215, 88, 20),
    (148, 88, 20),
    (148, 15, 20),          # up to the skyway, over the canal street
    (268, 15, 20),
    (268, -105, 20),        # expressway
    (112, -105, 20),        # over the canal street again, and down
    (112, 45, 20),
]


def rounded(corners, step=0.5):
    """Closed line of straights and arcs through corners (x, z, radius)."""
    q = np.array([c[:2] for c in corners], float)
    n, out = len(q), []
    ends = []
    for i in range(n):
        a = tk.unit(q[i] - q[i - 1], (0, 1))
        b = tk.unit(q[(i + 1) % n] - q[i], (0, 1))
        angle = math.acos(float(np.clip(a @ b, -1, 1)))
        cut = corners[i][2] * math.tan(angle / 2)
        side = np.sign(a[0] * b[1] - a[1] * b[0])
        center = q[i] - a * cut + side * corners[i][2] * np.array([-a[1], a[0]])
        first = math.atan2(*(q[i] - a * cut - center)[::-1])
        k = max(2, int(corners[i][2] * angle / step))
        t = first + side * np.linspace(0, angle, k)
        out.append(center + corners[i][2] * np.stack([np.cos(t), np.sin(t)], 1))
        ends.append(cut)
    for i in range(n):
        room = np.linalg.norm(q[(i + 1) % n] - q[i]) - ends[i] - ends[(i + 1) % n]
        if room < 0:
            raise ValueError(f"corners {i} and {(i + 1) % n} overlap by {-room:.1f} m")
    return np.concatenate(out)


def make_road():
    """The road, starting at the lap line, and the metres of its places."""
    flat = rounded(CORNERS_B + CORNERS_A)
    road = tk.Path3.through(np.stack([flat[:, 0], 0 * flat[:, 0], flat[:, 1]], 1),
                            smooth=5.0, width=WIDTH, curve=False)
    road = road.rotated(road.nearest([(-208, 0, 126)])[0][0])
    at = lambda x, z, lo=0.0, hi=1e9: _metre(road, x, z, lo, hi)
    m = {}
    m["crest"] = at(-262, 118)
    m["right"] = at(-248, 62)
    m["hairpin in"] = at(-290, 34)
    m["hairpin"] = at(-318, -20)
    m["hairpin out"] = at(-285, -56)
    m["esses 1"] = at(-222, -38)
    m["esses 2"] = at(-168, -88)
    m["throat 1 in"] = at(-PLANE, -THROAT_Z)
    m["throat 1"] = at(0, -THROAT_Z)
    m["throat 1 out"] = at(PLANE, -THROAT_Z)
    # The road is twice at the crossings: first below, then above
    m["canal end"] = at(208, 82)
    m["under 1"] = at(112, -THROAT_Z, 0, m["canal end"])
    m["under 1 end"] = at(200, -THROAT_Z)
    m["under 2"] = at(215, 15, 0, m["canal end"])
    m["over 2"] = at(215, 15, m["canal end"])
    m["expressway"] = at(190, -105)
    m["over 1"] = at(112, -THROAT_Z, m["expressway"])
    m["throat 2 in"] = at(PLANE, THROAT_Z)
    m["throat 2"] = at(0, THROAT_Z)
    m["throat 2 out"] = at(-PLANE, THROAT_Z)
    m["climb"] = at(-108, 52)
    m["straight"] = at(-160, 118)
    top = SKYWAY
    # Even slopes, rounded over about 25 m
    road.set(height=[
        (0, 10.8), (m["crest"] - 14, 14.6), (m["right"] + 8, 6.0),
        (m["hairpin"], 1.5), (m["hairpin out"], 2.0), (m["esses 1"] + 4, 8.5),
        (m["esses 2"], 4.5), (m["throat 1 in"] - 24, 0.0), (m["under 2"] + 24, 0.0),
        (m["over 2"] - 24, top), (m["over 1"] + 22, top),
        (m["throat 2 in"] - 16, 0.0), (m["throat 2 out"] + 16, 0.0),
        (m["straight"], 10.0)], smooth=False)
    road.p[:, 1] = tk.gaussian(road.p[:, 1], 9.0 / road.spacing, True)
    road.update()       # it is a bit longer now
    # The portals stand in front of the flat sides of the domes, which else hide them:
    # at the first sample of the road that is clearly outside
    for k, x, z in (("throat 1 in", -1, -1), ("throat 1 out", 1, -1), ("throat 2 in", 1, 1), ("throat 2 out", -1, 1)):
        i = np.flatnonzero((np.abs(road.p[:, 2] - z * THROAT_Z) < 1) & (road.p[:, 0] * x > PLANE + 0.3))
        m[k] = float(i[np.argmin(np.abs(road.p[i, 0]))] * road.spacing)
    # Bends lean inwards: > 0 is to the right. The lap line and zippers are level
    road.set(bank=[
        (0, 0), (m["crest"] - 45, 0), (m["crest"], -5), (m["crest"] + 40, 0),
        (m["right"], 5), (m["hairpin in"] - 8, 0),
        (m["hairpin in"] + 18, -18), (m["hairpin out"] - 6, -18),
        (m["hairpin out"] + 22, 0), (m["esses 1"], 6), (m["esses 1"] + 45, 0),
        (m["esses 2"], -6), (m["esses 2"] + 42, 0), (m["throat 1 in"], 0),
        (m["throat 2 out"], 0), (m["climb"] + 15, 5), (m["straight"] - 45, 0),
        (m["straight"] - 12, -4), (road.length - 32, 0)])
    return road, m


def _metre(road, x, z, lo=0.0, hi=1e9):
    """The metre next to (x, z), seen from above."""
    d = np.hypot(road.p[:, 0] - x, road.p[:, 2] - z)
    d[(road.s < lo) | (road.s > hi)] = np.inf
    return float(road.s[np.argmin(d)])


# --------------------------------------------------------------------------- #
# Skies
# --------------------------------------------------------------------------- #
def sample(picture, x, y):
    """Values of a picture that repeats, between its pixels too."""
    h, w = picture.shape
    x, y = np.mod(x, 1) * w - 0.5, np.mod(y, 1) * h - 0.5
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    a, b = x - i, y - j
    p = lambda m, n: picture[(j + n) % h, (i + m) % w]
    return (p(0, 0) * (1 - a) + p(1, 0) * a) * (1 - b) + (p(0, 1) * (1 - a) + p(1, 1) * a) * b


def morning(d):
    """Colour of the sky of world A in the directions d."""
    up = d[..., 1]
    c = tk.blend((0.99, 0.89, 0.74), (0.66, 0.82, 0.94), np.clip(up / 0.24, 0, 1))
    c = tk.blend(c, (0.20, 0.45, 0.80), np.clip((up - 0.15) / 0.65, 0, 1) ** 0.8)
    toward = tk.unit(SUN)
    sun = np.clip(tk.dot(d, toward), 0, 1)
    c = c + (sun ** 40 * 0.35 + sun ** 900)[..., None] * np.array([1.0, 0.82, 0.55])
    # Clouds on a level layer, with light from the side of the sun
    n = tk.noise(1024, 5, 7, 14)
    k = 0.16 / np.maximum(up + 0.10, 0.03)
    x, z = d[..., 0] * k, d[..., 2] * k
    here = sample(n, x, z)
    lit = np.clip(0.80 + (here - sample(n, x + toward[0] * 0.012, z + toward[2] * 0.012)) * 5, 0.55, 1.05)
    cover = tk.smoothstep((here - 0.53) / 0.16) * np.clip((up - 0.05) / 0.12, 0, 1) * 0.92
    c = c * (1 - cover[..., None]) + (np.array([1.0, 0.985, 0.95]) * lit[..., None]) * cover[..., None]
    # Mountains in the distance, the nearer the darker, with woods on the last ones
    a = np.arctan2(d[..., 0], d[..., 2])
    rough = tk.noise(1024, 24, 5, 15)
    for i, (high, wild, color) in enumerate(((0.150, 0.075, (0.62, 0.72, 0.84)), (0.105, 0.050, (0.45, 0.58, 0.68)), (0.066, 0.030, (0.27, 0.42, 0.34)))):
        ridge = high + wild * sum(np.sin(a * f + p * (i + 1)) / g for f, p, g in ((3, 1.0, 1.5), (7, 2.1, 2.2), (17, 0.7, 5.0)))
        ridge = ridge + (0.030, 0.016, 0.007)[i] * (sample(rough, a / (2 * math.pi) * (1, 2, 5)[i], np.full_like(a, 0.2 * i + 0.1)) - 0.5) * 2
        shade = 0.90 + 0.28 * (sample(rough, a * 1.6 + i, up * 9) - 0.5) + 0.5 * np.clip(ridge - up, 0, 0.2)
        haze = np.clip((ridge - up) / 0.12, 0, 1) * (0.30, 0.25, 0.10)[i]
        c = np.where((up < ridge)[..., None], tk.blend(np.array(color) * shade[..., None], (0.86, 0.88, 0.86), haze), c)
    return np.clip(c, 0, 1)


def night(d):
    """Colour of the sky of world B: clouds lit by the city, and far towers."""
    up = d[..., 1]
    a = (np.arctan2(d[..., 0], d[..., 2]) / (2 * math.pi)) % 1.0
    c = tk.blend((0.27, 0.13, 0.25), (0.020, 0.030, 0.060), np.clip(up / 0.60, 0, 1) ** 0.55)
    n = tk.noise(1024, 6, 6, 16)
    k = 0.20 / np.maximum(np.abs(up) + 0.12, 0.05)
    cloud = tk.smoothstep((sample(n, d[..., 0] * k, d[..., 2] * k) - 0.42) / 0.32)
    side = 0.5 + 0.5 * np.sin(a * 4 * math.pi + 1.0)
    c = c + (cloud * np.clip(0.55 - np.abs(up), 0, 1) * 0.42)[..., None] * tk.blend((0.55, 0.20, 0.42), (0.08, 0.42, 0.50), side)
    for i, (count, high, color, share) in enumerate(((110, 0.34, (0.110, 0.065, 0.135), 0.16), (80, 0.24, (0.060, 0.045, 0.090), 0.20), (56, 0.15, (0.026, 0.024, 0.045), 0.24))):
        r = np.random.default_rng(i + 3)
        tops = high * r.uniform(0.30, 1.0, count) ** 1.3
        x = a * count
        slot = x.astype(int) % count
        tower = (up < tops[slot]) & (np.abs(x % 1 - 0.5) < r.uniform(0.36, 0.5, count)[slot])
        rows, columns = 170, 9
        lit = np.random.default_rng(i + 9).random((count * columns, 256)) < share
        q, y = x * columns, up * rows + 64
        window = lit[q.astype(int) % (count * columns), np.clip(y, 0, 255).astype(int)] & (q % 1 < 0.62) & (y % 1 < 0.55)
        c = np.where(tower[..., None], np.array(color) * (1 + 0.8 * np.clip(0.1 - up, 0, 0.2))[..., None], c)
        warm = np.array(((0.72, 0.52, 0.32), (0.40, 0.60, 0.72), (0.75, 0.62, 0.48)))[(slot + i) % 3]
        c = np.where((tower & window)[..., None], warm * (0.62 + 0.19 * i), c)
    return np.clip(c, 0, 1)


def ambient(d):
    c = tk.blend((0.30, 0.30, 0.28), (0.50, 0.56, 0.66), np.clip(d[..., 1] * 2 + 0.5, 0, 1))
    return c


@kept(morning, night, sample, SUN)
def panorama(color, seam, part, width=2048, height=1024):
    """One quarter of the picture for dome(): directions around the horizon, straight
    up at the top. The engine makes larger pictures smaller. seam: heading of the
    left edge of the first quarter in degrees."""
    u, v = tk.grid(width, height)
    a = np.radians(seam) + (u + part) * math.pi / 2
    e = np.radians(BOTTOM + (90 - BOTTOM) * (1 - v))
    return color(np.stack([np.sin(a) * np.cos(e), np.sin(e), np.cos(a) * np.cos(e)], -1))


BOTTOM = -12.0          # degrees, lower end of the domes


def dome(center, side, material, seam, holes):
    """Half a sky: a sphere around center, cut off at x = side * PLANE. holes:
    middle z of the openings for the throats, which a portal has to cover. Returns
    a mesh for each of the pictures material + "0" to "3"."""
    eye = center + [0, 4.0, 0]
    limit = side * PLANE - eye[0]       # the plane, seen from the middle
    a = np.radians(seam) + np.linspace(0, 2 * math.pi, 73)
    e = np.radians(np.linspace(BOTTOM, 90, 19))
    a, e = np.meshgrid(a, e)
    d = np.stack([np.sin(a) * np.cos(e), np.sin(e), np.cos(a) * np.cos(e)], -1)
    with np.errstate(divide="ignore"):
        reach = np.where(d[..., 0] * limit > 0, np.abs(limit) / np.maximum(np.abs(d[..., 0]), 1e-9), 1e9)
    cut = reach < DOME
    p = eye + d * np.minimum(reach, DOME)[..., None]
    rows, columns = a.shape
    uv = np.stack(np.meshgrid(np.linspace(0, 1, columns), np.linspace(1, 0, rows)), -1)
    i = (np.arange(rows - 1)[:, None] * columns + np.arange(columns - 1)).ravel()
    tri = np.concatenate([np.stack([i, i + columns, i + columns + 1], 1),
                          np.stack([i, i + columns + 1, i + 1], 1)])
    tri = tri[~cut.ravel()[tri].all(1)]
    m = tk.Mesh(material)
    # Also unlit surfaces get sunlight, so all normals look away from the sun
    m.add(p, -tk.unit(SUN), uv.reshape(-1, 2), _towards(p.reshape(-1, 3), tri, eye))
    # The flat side
    z = set(np.linspace(-DOME, DOME, 61) + eye[2])
    y = set(np.linspace(-80, DOME + 10, 40))
    for h in holes:
        z |= {h - HOLE[0], h + HOLE[0]}
    y |= {-HOLE[1], HOLE[1]}
    z, y = np.meshgrid(sorted(z), sorted(y))
    p = np.stack([np.full(z.shape, side * PLANE), y, z], -1)
    d = tk.unit(p - eye)
    u = ((np.arctan2(d[..., 0], d[..., 2]) - math.radians(seam)) / (2 * math.pi)) % 1.0
    v = 1 - (np.degrees(np.arcsin(d[..., 1])) - BOTTOM) / (90 - BOTTOM)
    rows, columns = z.shape
    i = (np.arange(rows - 1)[:, None] * columns + np.arange(columns - 1)).ravel()
    mz = (z.ravel()[i] + z.ravel()[i + 1]) / 2
    my = (y.ravel()[i] + y.ravel()[i + columns]) / 2
    open_ = np.zeros(len(i), bool)
    for h in holes:
        open_ |= (np.abs(mz - h) < HOLE[0]) & (np.abs(my) < HOLE[1])
    i = i[~open_]
    tri = np.concatenate([np.stack([i, i + columns, i + columns + 1], 1),
                          np.stack([i, i + columns + 1, i + 1], 1)])
    m.add(p, -tk.unit(SUN), np.stack([u, np.minimum(v, 1)], -1).reshape(-1, 2),
          _towards(p.reshape(-1, 3), tri, eye))
    # The edges of the quarters are on lines of both grids
    p, n, uv, tri, c = m.data
    quarter = np.floor(uv[tri][..., 0].mean(1) * 4).astype(int) % 4
    return [tk.Mesh(f"{material}{k}").add(p, n, uv * [4, 1] - [k, 0], tri[quarter == k], c) for k in range(4)]


def _towards(p, tri, eye):
    """Turns triangles so that they are seen from eye."""
    n = np.cross(p[tri[:, 1]] - p[tri[:, 0]], p[tri[:, 2]] - p[tri[:, 0]])
    away = tk.dot(n, eye - p[tri].mean(1)) < 0
    return np.where(away[:, None], tri[:, ::-1], tri)


# Denser and closer to the kart than data/gfx/rain.xml. Its name has to start with
# rain, so that the ground is wet
RAIN = f"""<?xml version="1.0"?>
<particles emitter="box" randomize-initial-y="true">
    <spreading angle="3"/>
    <velocity x="0.0" y="-0.045" z="0.0"/>
    <material file="{IDENT}_rain.png" clampu="Y" clampv="Y"/>
    <rate min="1900" max="1900"/>
    <lifetime min="2600" max="2600"/>
    <size min="1.0" max="1.8"/>
    <color min="255 255 255" max="255 255 255"/>
</particles>
"""


# --------------------------------------------------------------------------- #
# Throats
# --------------------------------------------------------------------------- #
HOLE = (11.0, 11.0)     # half the width and the height of the openings in the domes
MOUTH = (3.0, 9.0)      # room beside the road, and height, at the ends of a throat
NARROW = (0.9, 6.4)     # and in its middle


def throat_size(s, a, b):
    """Room beside the road and height of a throat from metre a to b."""
    k = np.clip(np.abs((s - a) / (b - a) * 2 - 1), 0, 1)
    k = 0.6 * k ** 2 + 0.4 * k ** 9         # opens like a funnel
    return [n + (m - n) * k for n, m in zip(NARROW, MOUTH)]


@kept(morning, night, sample, SUN)
def bent_light(width=1024, height=2048):
    """Picture of the walls of a throat: the light of world B (top) and of world A
    (bottom), which goes around the throat more often the closer to its middle it
    came. u: from +z over the top to -z."""
    u, v = tk.grid(width, height)
    t = np.abs(1 - 2 * v)                       # 0 in the middle, 1 at the ends
    around = u * math.pi + 1.9 * (1 - t) ** 2 * np.sign(0.5 - v)
    off = np.radians(75 + 95 * (1 / (t + 0.16) - 1 / 1.16))
    up = np.sin(off) * np.sin(around)
    side = np.sin(off) * np.cos(around)
    axis = np.cos(off) * np.where(v < 0.5, 1, -1)
    d = np.stack([axis, up, side], -1)
    ground = up < 0
    # The sky is only drawn above the horizon: below is the mirrored ground
    a = np.where(ground[..., None], morning(d * [1, -1, 1]) * [0.45, 0.62, 0.30], morning(d))
    b = np.where(ground[..., None], night(d * [1, -1, 1]) * [0.9, 1.3, 1.6], night(d))
    # Lines of light in the city, along the way of the light
    streak = tk.noise(1024, 32, 3, 21)[((around * 163) % 1024).astype(int), ((off * 40) % 1024).astype(int)]
    neon = tk.blend((1.0, 0.12, 0.55), (0.05, 0.75, 1.0), (np.sin(around * 5 + off) > 0) * 1.0)
    b = b * 1.6 + neon * (np.clip((streak - 0.56) * 6, 0, 1) * 0.8)[..., None]
    c = np.where((v < 0.5)[..., None], b, a * 0.95)
    # The curved space as a grid, denser towards the middle
    rings = np.abs((off * 2.2) % 1 - 0.5) > 0.485
    spokes = np.abs((around * 12 / math.pi) % 1 - 0.5) > 0.485
    c = c + ((rings | spokes) * (0.10 + 0.25 * (1 - t)))[..., None] * np.array([0.8, 0.8, 1.0])
    # All light that went round for long is at one place, a bright ring
    glow = 0.62 * np.exp(-(t / 0.04) ** 2) + 0.35 * np.exp(-(t / 0.20) ** 2)
    c = c * (0.35 + 0.65 * np.clip(t * 3, 0, 1))[..., None] + glow[..., None] * np.array([0.72, 0.62, 1.0])
    return np.clip(c, 0, 1)


def throat_wall(part, a, b, material, inside=0.0, repeat=None):
    """The wall of a throat along part of the road. inside: distance from it, for
    the light that runs over it. repeat: metres per picture for that."""
    s = np.linspace(a, b, len(part))
    room, top = throat_size(s, a, b)
    k = 1 - np.abs((s - a) / (b - a) * 2 - 1)
    x = part.p[:, 0]
    q = np.linspace(0, math.pi, 29)
    rows, uv = [], []
    for angle in q:
        # Bulges that wind around the road, only outwards: the road stays clear
        bulge = 0.34 * k ** 0.7 * math.sin(angle) * (0.5 + 0.5 * np.sin(3 * angle + x * 0.085))
        w = (part.half + room - inside) * (1 + bulge)
        h = (top - 1.5 - inside) * (1 + bulge)
        rows.append(part.offset(w * math.cos(angle), 1.5 + h * math.sin(angle) - (1.8 if angle in (0, q[-1]) else 0)))
        # u is 0 at +z, which is on the right if the road leads to -x
        right = 1 if x[-1] < x[0] else -1
        u = angle / math.pi if right > 0 else 1 - angle / math.pi
        # Whoever drives in sees the other world soon: its light fills three quarters
        k1 = np.interp((s - a) / (b - a), (0, 0.20, 0.32, 1), (1, 0.62, 0.45, 0))
        uv.append(np.stack([np.full(len(x), u), (k1 if right < 0 else 1 - k1) if repeat is None
                            else (s - a) / repeat], 1))
    p, uv = np.stack(rows, 1), np.stack(uv, 1)
    n, m = p.shape[:2]
    normal = tk.unit(np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1)))
    inward = tk.unit(part.p[:, None] + [0, 2.5, 0] - p)
    normal = np.where(tk.dot(normal, inward)[..., None] < 0, -normal, normal)
    out = tk.Mesh(material)
    step = n - 1 if repeat is None else 6       # pictures are exact near 0 only
    for i in range(0, n - 1, step):
        j = min(i + step, n - 1) + 1
        o = np.arange((j - i - 1) * m).reshape(-1, m)[:, :-1].ravel()
        tri = np.concatenate([np.stack([o, o + m, o + m + 1], 1), np.stack([o, o + m + 1, o + 1], 1)])
        f = p[i:j].reshape(-1, 3)
        cross = np.cross(f[tri[:, 1]] - f[tri[:, 0]], f[tri[:, 2]] - f[tri[:, 0]])
        away = tk.dot(cross, normal[i:j].reshape(-1, 3)[tri[:, 0]]) < 0
        tri = np.where(away[:, None], tri[:, ::-1], tri)
        t = uv[i:j].reshape(-1, 2)
        out.add(f, normal[i:j].reshape(-1, 3), t - [0, math.floor(t[:, 1].min())], tri)
    return out


def ripples(size=256):
    """Light that runs over the walls of a throat, black where there is none."""
    u, v = tk.grid(size)
    n = tk.noise(size, 4, 3, 12)
    x = (v * 2 + 0.35 * n + 0.10 * np.sin(u * 2 * math.pi * 3)) % 1
    line = np.exp(-((x - 0.5) / 0.045) ** 2) * (0.4 + 0.6 * tk.noise(size, 6, 2, 31))
    return line[..., None] * np.array([0.30, 0.27, 0.42])


def portal(material, tile):
    """Wall with an arch for the end of a throat, seen from outside. Its middle
    is that of the road."""
    # A bit narrower than the tunnel, which starts inside of it: no gap to see through
    half, top = WIDTH / 2 + MOUTH[0] - 0.15, MOUTH[1] - 0.15
    a = np.linspace(0, math.pi, 17)
    inner = [(half * math.cos(x), 1.5 + math.sin(x) * (top - 1.5)) for x in a]
    outer = [(-half, -3), (-HOLE[0] - 2, -3), (-HOLE[0] - 2, HOLE[1] + 2.5), (HOLE[0] + 2, HOLE[1] + 2.5), (HOLE[0] + 2, -3), (half, -3)]
    sill = tk.box((2 * half, 3, 1.2), (0, -3.06, 0), material, tile)   # below the road
    return tk.extrude(inner + outer, 1.2, material, tile).join(sill)


def halo(material, wide=0.45):
    """Shining edge of a portal, which stands in front of it."""
    half, top = WIDTH / 2 + MOUTH[0] - 0.15, MOUTH[1] - 0.15
    a = np.linspace(0, math.pi, 25)
    arc = lambda e: [((half + e) * math.cos(x), 1.5 + math.sin(x) * (top - 1.5 + e)) for x in a]
    inner, outer = [(half, -0.5)] + arc(0) + [(-half, -0.5)], [(half + wide, -0.5)] + arc(wide) + [(-half - wide, -0.5)]
    return tk.extrude(inner + outer[::-1], 0.25, material, 20.0)


# --------------------------------------------------------------------------- #
# Ground
# --------------------------------------------------------------------------- #
def height_field(x, z, height, material, tile=8.0, steep=None):
    """Ground over the grid lines x and z, in pieces with exact pictures. steep:
    material where it is too steep for grass, with its picture from the side.
    Returns the meshes."""
    m, cliff = tk.Mesh(material), tk.Mesh(steep)
    gx, gz = np.meshgrid(x, z)
    gy = height(gx, gz)
    e = 0.5
    n = tk.unit(np.stack([height(gx - e, gz) - height(gx + e, gz), np.full(gx.shape, 2 * e),
                          height(gx, gz - e) - height(gx, gz + e)], -1))
    p = np.stack([gx, gy, gz], -1)
    size = 4
    for a in range(0, len(z) - 1, size):
        for b in range(0, len(x) - 1, size):
            part = np.s_[a:a + size + 1, b:b + size + 1]
            q = p[part]
            rows, k = q.shape[:2]
            uv = q.reshape(-1, 3)[:, [0, 2]] / tile * [1, -1]
            i = (np.arange(rows - 1)[:, None] * k + np.arange(k - 1)).ravel()
            tri = np.stack([i, i + k, i + k + 1, i, i + k + 1, i + 1], 1).reshape(-1, 3)
            q, normal = q.reshape(-1, 3), n[part].reshape(-1, 3)
            flat = tk.unit(np.cross(q[tri[:, 1]] - q[tri[:, 0]], q[tri[:, 2]] - q[tri[:, 0]]))
            wall = np.abs(flat[:, 1]) < (0.66 if steep else 0)
            if (~wall).any():
                m.add(q, normal, uv - np.round(uv.mean(0)), tri[~wall])
            for side in (0, 2):         # looking along x or z
                here = wall & ((np.abs(flat[:, 0]) >= np.abs(flat[:, 2])) == (side == 0))
                if here.any():
                    t = tri[here]
                    e = q[:, [2 - side, 1]] / tile
                    cliff.add(q[t].reshape(-1, 3), np.repeat(flat[here], 3, 0),
                              (e - np.floor(e[t].reshape(-1, 2).min(0)))[t].reshape(-1, 2), np.arange(len(t) * 3).reshape(-1, 3))
    return [m, cliff] if steep else [m]


def on_mesh(x, z, height):
    """Height on the triangles of height_field. On a hilltop they are up to 2 m
    lower than height, and trees would stand in the air."""
    grid = height(*np.meshgrid(x, z))

    def surface(px, pz):
        i = np.clip(np.searchsorted(x, px, "right") - 1, 0, len(x) - 2)
        j = np.clip(np.searchsorted(z, pz, "right") - 1, 0, len(z) - 2)
        u = np.clip((px - x[i]) / (x[i + 1] - x[i]), 0, 1)
        v = np.clip((pz - z[j]) / (z[j + 1] - z[j]), 0, 1)
        a, b, c, d = grid[j, i], grid[j, i + 1], grid[j + 1, i], grid[j + 1, i + 1]
        return np.where(v >= u, a + v * (c - a) + u * (d - c), a + u * (b - a) + v * (d - b))
    return surface


class Hills:
    """Ground of world A: it meets the road, and rises away from it."""

    def __init__(self, road):
        i = np.flatnonzero((road.p[:, 0] < -PLANE + 40))
        self.p, self.side = road.p[i], road.side[i]
        self.reach = WIDTH / 2 + VERGE

    def __call__(self, x, z):
        shape = np.shape(x)
        q = np.stack([np.ravel(x), np.ravel(z)], 1)
        out = np.empty(len(q))
        for a in range(0, len(q), 2000):
            d = np.hypot(q[a:a + 2000, None, 0] - self.p[None, :, 0],
                         q[a:a + 2000, None, 1] - self.p[None, :, 2])
            near = d.min(1)
            i = d.argmin(1)
            # Where the road leans, the ground goes down with its lower edge. right:
            # metres to the right of the road, for each place on it
            right = (q[a:a + 2000, None, 0] - self.p[None, :, 0]) * self.side[None, :, 0] + \
                (q[a:a + 2000, None, 1] - self.p[None, :, 2]) * self.side[None, :, 2]
            lean = self.side[None, :, 1]
            level = self.p[None, :, 1] + np.minimum(np.clip(right / (1 - lean ** 2), -self.reach - 1, self.reach + 1) * lean, 0)
            right = right[np.arange(len(i)), i]
            w = 1 / (d + 0.5) ** 5
            base = (w * level).sum(1) / w.sum(1)
            far = np.clip(near - self.reach - 4, 0, None)
            gx, gz = q[a:a + 2000].T
            waves = np.sin(gx * 0.031 + 1.3) * np.cos(gz * 0.027) + \
                0.5 * np.sin(gx * 0.067 + gz * 0.049)
            hill = tk.smoothstep(far / 60) * (5 + 6 * waves)
            hill += tk.smoothstep((np.hypot(gx - CENTER_A[0], gz - CENTER_A[2]) - 170) / 150) * 45
            # Level ground for the village, the hills of the castle and the chapel, and a
            # bank for spectators
            for (x, z), high, wide in ((mountains.VILLAGE, None, 85), (mountains.CASTLE, 33, 78), (mountains.KNOLL, 13, 50)):
                r = np.hypot(gx - x, gz - z)
                w = tk.smoothstep((wide - r) / (wide * 0.55)) * tk.smoothstep(far / 18)
                hill = hill * (1 - w) + (0.5 - 0.02 * (gx + 300) if high is None else high) * w
            # It is on the outside of the banked hairpin, whose edge is 2 m above its middle
            w = tk.smoothstep((68 - np.hypot(gx + 312, gz + 14)) / 24)
            hill += w * (2.6 * tk.smoothstep((right - 8.8) / 2.5) + 8 * tk.smoothstep((right - 10) / 20))
            # The mountain that the throats lead through
            hill += tk.smoothstep((gx + PLANE + 46) / 42) * tk.smoothstep(far / 17) * 25
            # Below the verge near the road, where the ground is only roughly right
            out[a:a + 2000] = base - 0.9 + 0.5 * tk.smoothstep(far / 5) + hill
        return out.reshape(shape)


# --------------------------------------------------------------------------- #
# The track
# --------------------------------------------------------------------------- #
VERGE = 3.0             # strip between road and rail in world A


def grey(t, name, color, size=256, cells=8, **more):
    n = tk.noise(size, cells, 4, len(name))
    c = np.asarray(color, float)
    return t.material(name, tk.blend(c * 0.85, np.minimum(c * 1.15, 1), n), **more)


def build(start=0.0, folder=None):
    road, m = make_road()
    m["start"] = 0.0
    if start:
        start = road.s[road.index(start)]
        road = road.rotated(start)
        m = {k: (v - start) % road.length for k, v in m.items()}
    t = tk.Track(IDENT, "Wormhole|06 wormhole", folder, laps=2, reverse="Y",
                 music="xeon.music", designer="Robson Christie")
    s, n = road.s, len(road)
    x = road.p[:, 0]
    in_a, in_b = x < -PLANE, x > PLANE
    a1, b1 = m["throat 1 in"], m["throat 1 out"]
    a2, b2 = m["throat 2 in"], m["throat 2 out"]
    throat = ~in_a & ~in_b
    print(f"lap {road.length:.0f} m; radius {1 / np.abs(road.curvature()).max():.1f} m, slope "
          f"{np.abs(road.slope()).max():.1%}, crest radius {-1 / road.bend().min():.0f} m, "
          f"dip radius {1 / road.bend().max():.0f} m")
    print("metres: " + ", ".join(f"{k} {v:.0f}" for k, v in m.items()))

    # ---- materials ----
    u, v = tk.grid(256)
    def asphalt(name, color, line, line_glow=0.0):
        c = tk.blend(np.asarray(color) * 0.85, np.asarray(color) * 1.15, tk.noise(256, 8, 4, 3))
        dash = (np.abs(u - 0.5) < 0.010) & (v < 0.45) | (np.abs(np.abs(u - 0.5) - 0.475) < 0.007)
        c = np.where(dash[..., None], line, c)
        t.material(name, c, smooth=0.35, glow=dash * line_glow)
    # Dark where the tyres run, with patches and a few cracks. One picture for 24 m
    p, q = tk.grid(512, 1024)
    wide, fine = tk.noise(1024, 5, 5, 41)[:, ::2], tk.noise(1024, 200, 2, 42)[:, ::2]
    c = np.array([0.44, 0.44, 0.455]) * (0.84 + 0.22 * wide + 0.20 * (fine - 0.5))[..., None]
    c = c * (1 - 0.20 * np.exp(-((np.abs(p - 0.5) - 0.20) / 0.10) ** 2))[..., None]
    c = np.where(((p > 0.56) & (p < 0.90) & (q > 0.22) & (q < 0.47))[..., None], c * 0.80, c)
    crack = np.abs(tk.noise(1024, 7, 4, 43)[:, ::2] - 0.5) < 0.0035
    c = np.where((crack & (wide > 0.45))[..., None], c * 0.55, c)
    line = np.abs(np.abs(p - 0.5) - 0.475) < 0.008
    dash = (np.abs(p - 0.5) < 0.008) & (q * 3 % 1 < 0.40)
    c = np.where((line | dash)[..., None], np.array([0.93, 0.93, 0.89]) * (0.82 + 0.25 * fine)[..., None], c)
    t.material("road_a", np.clip(c, 0, 1), smooth=0.25, jpeg=True)
    # The hairpin has slabs of concrete
    slab = (np.abs(q * 8 % 1 - 0.5) > 0.488) | (np.abs(p * 2 % 1 - 0.5) > 0.492)
    c = np.array([0.66, 0.64, 0.59]) * (0.80 + 0.28 * wide + 0.14 * (fine - 0.5))[..., None]
    c = c * (0.93 + 0.14 * np.random.default_rng(3).random((8, 2))[(q * 8).astype(int), (p * 2).astype(int)])[..., None]
    c = c * (1 - 0.25 * np.exp(-((np.abs(p - 0.5) - 0.22) / 0.09) ** 2))[..., None]
    t.material("road_c", np.clip(np.where(slab[..., None], c * 0.45, c), 0, 1), smooth=0.2, jpeg=True)
    asphalt("road_t", (0.24, 0.22, 0.32), (0.75, 0.65, 1.00), 0.25)
    # Wet, with puddles in which the lamps are reflected. One picture for 24 m
    p, q = tk.grid(512, 1024)
    puddle = tk.smoothstep((tk.noise(1024, 5, 4, 17)[:, ::2] - 0.50) / 0.10)
    grain = tk.noise(1024, 24, 3, 3)[:, ::2]
    c = np.array([0.24, 0.25, 0.30]) * (0.8 + 0.4 * grain - 0.35 * puddle)[..., None]
    dash = (np.abs(p - 0.5) < 0.010) & (q * 3 % 1 < 0.45) | (np.abs(np.abs(p - 0.5) - 0.475) < 0.007)
    t.material("road_b", np.where(dash[..., None], (0.55, 0.85, 0.95), c),
               smooth=np.where(dash, 0.5, 0.52 + 0.40 * puddle), glow=dash * 0.12)
    # The light on the barriers, mirrored in the wet road next to them
    p, q = tk.grid(64, 512)
    t.material("spill", (((1 - p) ** 2.5 * 0.55 * (0.35 + 0.65 * tk.smoothstep(
        (tk.noise(512, 24, 3, 9)[:, ::8] - 0.40) / 0.2)))[..., None] * np.ones(3)), kind="add")
    stripes = ((v * 4).astype(int) % 2)[..., None] == 0
    t.material("kerb", np.where(stripes, (0.78, 0.10, 0.08), (0.93, 0.93, 0.90))[:, :64])
    grey(t, "dark", (0.13, 0.13, 0.17))
    grey(t, "barrier", (0.34, 0.34, 0.40))
    t.material("throat", bent_light(), kind="glow", jpeg=True)
    t.material("ripples", ripples(), kind="add")
    # At the edge of a portal the light of the other side is seen first
    t.material("halo_a", (1.0, 0.86, 0.58), kind="glow")
    t.material("halo_b", (0.86, 0.30, 1.0), kind="glow")
    t.material("pink", (1.0, 0.16, 0.55), kind="glow")
    t.material("cyan", (0.10, 0.85, 1.0), kind="glow")
    for k in range(4):
        t.material(f"sky_a{k}", panorama(morning, -90, k) * 0.86, kind="glow", jpeg=True, clamp=True)
        t.material(f"sky_b{k}", np.clip(panorama(night, 90, k) * 1.6, 0, 1), kind="glow", jpeg=True, clamp=True)
    mountains.materials(t)
    city.materials(t)
    source = tk.TRACKS / IDENT
    if t.dir != source:         # files that wormhole_models.py has made
        t.dir.mkdir(parents=True, exist_ok=True)
        for file in (*source.glob(f"{IDENT}_m_*"), source / f"{IDENT}_crowd.png"):
            shutil.copy(file, t.dir / file.name)

    def model(name):
        """A converted model, see wormhole_models.py. Its files stay in the folder."""
        files = [f"{IDENT}_m_{name}{end}" for end in (".spm", ".jpg", "_g.png")]
        a = {"name": files[1], "shader": "solid", "ignore": "Y"}
        if (source / files[2]).exists():
            a["gloss-map"] = files[2]
        t._material(a)
        return files[0]

    # ---- road, verges and walls ----
    slabs = (s - m["hairpin in"]) % road.length < (m["hairpin out"] - m["hairpin in"]) % road.length + 4
    for name, mask in (("road_a", in_a & ~slabs), ("road_c", in_a & slabs), ("road_t", throat), ("road_b", in_b)):
        t.add(tk.sweep(road, tk.across(6), name, v=8.0 if name == "road_t" else 24.0, mask=mask))
    t.surface("road")
    t.surface("verge", max_speed=0.8, slowdown_time=1.0)
    t.surface("wall")
    t.collide(tk.sweep(road, tk.across(6), "road"))
    # Room between the road and the rail: grass in A, a bit in the throats
    gap = tk.keys(s, [(a1 - 24, VERGE), (a1 - 4, 0.8), (b2 + 4, 0.8), (b2 + 24, VERGE)], road.length)
    has_verge = gap > 0.85
    high = tk.keys(s, [(a1, 0.8), (b1, 1.0), (a2, 1.0), (b2, 0.8)], road.length)
    for side in (-1, 1):
        t.add(tk.sweep(road, tk.kerb_profile(side), "kerb", v=4.0, mask=in_a))
        t.add(tk.sweep(road, tk.verge_profile(side, gap - 0.75, 0.0, 0.75), "verge", u=8, mask=in_a & has_verge))
        t.add(tk.sweep(road, tk.verge_profile(side, 0.8), "road_t", mask=in_a & ~has_verge))
        t.add(tk.sweep(road, tk.verge_profile(side, 0.8), "barrier", mask=~in_a))
        # Down to the ground behind the rail
        bank = [(side, side * (gap + a), b) for a, b in ((0, 0.0), (0.6, 0.0), (6, -2.6))]
        t.add(tk.sweep(road, bank if side > 0 else bank[::-1], "grass", u=8, v=8, mask=in_a & has_verge))
        t.collide(tk.sweep(road, tk.verge_profile(side, gap), "verge", mask=in_a & has_verge))
        t.collide(tk.sweep(road, tk.verge_profile(side, gap), "road", mask=~(in_a & has_verge)))
        wall = tk.wall_profile(side, high, 0.3, gap=gap)
        t.add(tk.sweep(road, wall, "stone", u=2, v=2, mask=in_a & ~has_verge, caps=True))
        t.add(tk.sweep(road, wall, "barrier", u=4, v=4, mask=throat, caps=True))
        # A rail of steel in the mountains, seen from both sides
        wave = [(1, gap + x, y) for x, y in ((0.07, 0.36), (0.0, 0.42), (0.0, 0.50), (0.07, 0.56), (0.0, 0.62), (0.0, 0.70), (0.07, 0.76))]
        wave = wave if side > 0 else [(-1, -x, y) for _, x, y in wave[::-1]]
        for profile in (wave, wave[::-1]):
            t.add(tk.sweep(road, profile, "steel", u=1, v=4, mask=in_a & has_verge, smooth=70))
        # Bars in the city, so that the canal and the market are seen
        curb = tk.wall_profile(side, 0.30, 0.3, gap=gap)
        t.add(tk.sweep(road, curb, "beton", u=4, v=4, mask=in_b, caps=True))
        for y in (0.52, 0.76):
            bar = [(side, side * (gap + 0.12) + a, y + b) for a, b in ((-0.03, -0.03), (-0.03, 0.03), (0.03, 0.03), (0.03, -0.03), (-0.03, -0.03))]
            t.add(tk.sweep(road, bar, "barrier", v=4.0, smooth=1, mask=in_b))
        posts, more = [], []
        for q in np.arange(0, road.length - 1, 3.0):
            if in_b[road.index(q)]:
                posts.append(road.matrix(q, side * (WIDTH / 2 + gap[road.index(q)] + 0.12)))
            elif in_a[road.index(q)] and has_verge[road.index(q)]:
                more.append(road.matrix(q, side * (WIDTH / 2 + gap[road.index(q)] + 0.13)))
        t.add(tk.copies(tk.box((0.09, 1.0, 0.09), (0, 0, 0), "barrier", 1, "lrfb"), posts))
        t.add(tk.copies(tk.box((0.10, 1.05, 0.14), (0, -0.3, 0), "steel", 1, "lrfbt"), more))
        # A light on the barrier shows the way in the dark, one colour per side
        strip = tk.wall_profile(side, high * 0 + 0.10, 0.12, 0.0, gap + 0.09)
        strip = [(a, b, c + high) for a, b, c in strip]
        t.add(tk.sweep(road, strip, "pink" if side < 0 else "cyan", mask=~in_a))
        glow = [(side, side * a, 0.025) for a in (0.75, -1.5, -4.0)]
        t.add(tk.sweep(road, glow if side < 0 else glow[::-1], "spill", v=24.0, mask=in_b,
                       u_range=(0.02, 0.95) if side < 0 else (0.95, 0.02),
                       color=(1.0, 0.16, 0.55) if side < 0 else (0.10, 0.85, 1.0)))
        t.collide(tk.sweep(road, tk.wall_profile(side, high + 2.5, 0.4, gap=gap), "wall"))

    # ---- throats ----
    for a, b in ((a1, b1), (a2, b2)):
        part = road.part(a, b)
        room, top = throat_size(np.linspace(a, b, len(part)), a, b)
        t.add(throat_wall(part, a, b, "throat"), chunk=0)
        t.moving_picture(throat_wall(part, a, b, "ripples", 0.15, 24.0), dy=0.22)
        # Between the barrier and the wall of the tunnel
        for side in (-1, 1):
            t.add(tk.sweep(part, tk.verge_profile(side, np.maximum(room - 0.9, 0.05), 0.02, 0.9), "dark", u=8))
        # Violet in the middle, and the colour of each world near it
        for k, color, energy in ((0.10, 0, 1.6), (0.28, 1, 3.0), (0.48, 1, 2.0),
                                 (0.68, 2, 2.2), (0.88, 2, 1.8)):
            q = a + (b - a) * k
            morning_side = (color == 0) == (b == b1)
            color = (170, 140, 255) if color == 1 else (255, 214, 150) if morning_side else (225, 80, 220)
            t.light(road.at(q, 0, 5.0), color, 24, energy)
    for q, back, name, ring in ((a1, False, "stone", "halo_b"), (b2, True, "stone", "halo_b"),
                                (b1, True, "beton", "halo_a"), (a2, False, "beton", "halo_a")):
        shift = 0.1 if back else -0.1
        t.add(portal(name, 3.0 if name == "stone" else 8.0).moved(road.matrix(q + shift, back=back)))
        t.add(halo(ring).moved(road.matrix(q + shift * 9, back=back)))
        t.light(road.at(q + shift * 40, 0, 6.5), (215, 110, 255) if ring == "halo_b" else (255, 220, 160), 16, 1.0)

    # ---- skies ----
    t.add(*dome(CENTER_A, -1, "sky_a", -90, (-THROAT_Z, THROAT_Z)), chunk=0)
    t.add(*dome(CENTER_B, 1, "sky_b", 90, (-THROAT_Z, THROAT_Z)), chunk=0)
    # The domes hide the sky box. It only gives the light that comes from all sides
    t.sky(ambient, 128, far=800)
    t.sun(SUN * 3, diffuse=(255, 226, 190), ambient=(92, 98, 116))
    # The light changes while a camera goes through a throat, and the rain ends
    # where the city ends
    t.scene.append('  <weather particles="rain_city.xml" sound="rain" area="100" ahead="60"/>')
    t.files["rain_city.xml"] = lambda path: Path(path).write_text(RAIN, encoding="utf-8")
    u, v = tk.grid(32, 128)
    drop = np.exp(-((u - 0.5) / 0.06) ** 2) * np.clip(np.minimum(v * 1.4, (1 - v) * 6), 0, 1)
    t.material("rain", np.dstack([np.broadcast_to((0.72, 0.80, 1.0), u.shape + (3,)), drop * 0.75]), kind="blend")
    t.scene.append(f'  <light-region from="{PLANE:.0f} -100 -500" to="600 500 500" fade="{2 * PLANE - 10:.0f}" '
                   'sun-diffuse="0 0 0" ambient="215 205 240" sky="2.3"/>')
    # The street by the canal is brighter than the skyway above it: lamps, shops, signs
    t.scene.append(f'  <light-region from="{PLANE + 6:.0f} -100 -500" to="600 2.5 500" fade="7" ambient="255 240 222" sky="4.4"/>')
    t.scene.append(f'  <light-region from="-600 -100 -500" to="{PLANE:.0f} 500 500" fade="20" rain="0" sky="1.5"/>')

    # ---- world A ----
    hills = Hills(road)
    reach = CENTER_A[0] - DOME
    gx = np.append(np.arange(reach, -PLANE - 3, 6.0), -PLANE)
    gz = np.arange(CENTER_A[2] - DOME, CENTER_A[2] + DOME + 1, 8.0)
    t.add(*height_field(gx, gz, hills, "grass", steep="rock"), chunk=170)
    mountains.build(t, road, m, on_mesh(gx, gz, hills), model)

    # ---- world B ----
    low = road.p[in_b & (road.p[:, 1] < 1.5)]
    up = in_b & (road.p[:, 1] > 0.15)
    deck = [(1, 1.2, 0.0), (1, 1.2, -1.0), (-1, -1.2, -1.0), (-1, -1.2, 0.0)]
    t.add(tk.sweep(road, deck, "beton", u=6, v=6, mask=up, caps=True))
    for q in m["canal end"] + np.arange(0, (a2 - m["canal end"]) % road.length - 20, 22.0):
        p = road.at(q)
        if p[1] > 2.5 and np.hypot(*(low[:, [0, 2]] - p[[0, 2]]).T).min() > WIDTH / 2 + 4:
            t.add(tk.box((3, p[1] - 0.2, 1.6), (0, 0, 0), "beton", 6, "lrfb")
                  .moved(tk.matrix(p - [0, p[1] + 0.8, 0], road.frame(q)[1][:, 2] * [1, 0, 1])))
    city.build(t, road, m, model)
    # The game draws the 32 nearest lights, so these reach about 300 m
    length = (a2 - b1) % road.length
    for i, q in enumerate(b1 + np.arange(8, length - 6, 20.0)):
        if (q - m["canal end"]) % road.length > road.length / 2 or road.at(q)[1] < 1.0:
            color = ((255, 196, 130), (255, 120, 170), (255, 214, 160), (110, 220, 235))[i % 4]
            t.light(road.at(q, (-3, 3)[i % 2], 5.6), color, 30, 3.4)
        else:
            t.light(road.at(q, 0, 6.0), (255, 130, 195) if i // 2 % 2 else (110, 215, 255), 34, 3.4)

    # ---- racing ----
    t.driveline(road)
    lines = [m["right"] + 25, m["esses 1"] + 35, m["throat 1"], m["canal end"] - 45,
             m["canal end"] + 120, m["expressway"], m["throat 2"], m["climb"] + 25]
    lines = sorted(lines)
    # Up to the walls: who drives on the grass must not lose the lap
    t.check_lines(lines, [gap[road.index(q)] + 0.6 for q in lines])
    t.start_grid()
    boxes = [(m["right"] + 24, (-3.6, 0, 3.6)), (m["throat 1 in"] - 24, (-3.6, -1.2, 1.2, 3.6)),
             (m["under 2"] - 26, (-3.6, 0, 3.6)), (m["expressway"] + 10, (-3.6, -1.2, 1.2, 3.6)),
             (m["throat 2"] + 20, (-3.6, 0, 3.6))]
    for q, lateral in boxes:
        t.item("item", q, lateral)
    for q, lateral in ((m["start"] + 55, 3.5), (m["start"] + 62, 3.5), (m["hairpin"] - 6, -4.2), (m["hairpin"] + 2, -4.2),
                       (m["throat 1"] - 6, 0), (m["throat 1"] + 6, 0), (m["under 1"] + 30, -3.8),
                       (m["under 1"] + 38, -3.8), (m["over 2"] + 14, 3.8), (m["over 2"] + 21, 3.8),
                       (m["climb"] + 20, 4)):
        t.item("small-nitro", q, lateral)
    t.item("big-nitro", m["over 1"] - 22, -3.8)
    t.item("big-nitro", m["esses 2"] - 18, 4.0)
    for q, lateral in ((m["esses 1"] - 20, -2.5), (m["under 1"] - 14, 3), (m["over 2"] - 60, -2.5),
                       (m["throat 2"] - 24, 2.5)):
        t.item("banana", q, lateral)
    t.zipper(m["climb"] + 40, 0)
    t.zipper(m["throat 1 out"] + 14, 0)
    t.zipper(m["over 2"] + 88, 0)
    t.zipper(m["throat 2 in"] + 8, 0)
    t.space = (60.0, 12.0, 60.0)
    t.license("*", "2026 Robson Christie", "CC-BY-SA 4.0",
              "Made with BlenderConversionScripts/generate_wormhole_worlds.py, wormhole_mountains.py and wormhole_city.py")
    made = ("CC-BY 4.0, unless the Meshy plan of the owner gives him the rights (plan to be stated by the owner)",)
    t.license(f"{IDENT}_m_*", "Robson Christie; created with Meshy (https://www.meshy.ai)", *made,
              "Generated and textured with Meshy AI from descriptions in December 2026, changed by wormhole_models.py")
    t.license(f"{IDENT}_crowd.png {IDENT}_cat.spm {IDENT}_dancer.spm {IDENT}_koi.spm {IDENT}_koi2.spm",
              "Robson Christie; created with Meshy (https://www.meshy.ai)", *made,
              "Pictures of two of these models, and three other models of Meshy AI (December 2026) turned into holograms by the scripts")
    t.write()
    return t


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--start", type=float, default=0.0, help="metre of the lap line, for tests")
    parser.add_argument("--folder", help="where to write, for tests")
    options = parser.parse_args()
    if options.start and not options.folder:
        sys.exit("--start is for tests, so it needs --folder")
    track = build(options.start, options.folder)
    sys.exit(1 if tk.validate(track.dir) else 0)
