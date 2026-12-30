"""Pictures and buildings of the track "Penrose Descent", used by
generate_penrose_descent.py. Everything looks like a print: light and shade are
drawn as lines of ink, and few strong colours mark the road.

Buildings are made around the origin with x to the right, y up and z forwards.
Their front looks to -z, towards somebody who comes along +z.
"""

from __future__ import annotations

import functools
import math

import numpy as np

import trackkit as tk

INK, PAPER = (.15, .14, .17), (.88, .84, .74)
# One colour for each direction of gravity: floor, west wall, north wall
RED, TEAL, OCHRE = (.74, .15, .09), (.04, .43, .47), (.90, .58, .08)
PHI = (1 + math.sqrt(5)) / 2
noise = functools.lru_cache(None)(tk.noise)


# --------------------------------------------------------------------------- #
# Ink
def engrave(tone, period, paper=PAPER, ink=INK, strength=.8, turns=((1, 1), (-1, 1), (0, 1)),
            wobble=.35, seed=3):
    """Draws a picture of brightness 0 to 1 with lines, which get wider where it
    is darker and cross where it is dark. period: pixels from line to line.
    turns: direction across the lines of each layer. The result can be repeated."""
    h, w = tone.shape
    u, v = tk.grid(w, h)
    side = max(w, h)
    soft = noise(side, 6, 3, seed)[:h, :w] if h == w else 0.0
    out = np.zeros_like(tone)
    for (a, b), start, gain in zip(turns, (.95, .58, .34), (.95, 1.3, 1.8)):
        length = math.hypot(a, b)
        x = u * round(a * w / period / length) + v * round(b * h / period / length) + soft * wobble
        distance = np.abs(x % 1.0 - .5) * 2
        width = np.clip((start - tone) * gain, 0, .85)
        out = np.maximum(out, np.clip((width - distance) * period / 2.2 + .5, 0, 1) * (width > .01))
    return tk.blend(np.asarray(paper, float), ink, out * strength)


def border(u, v):
    """Distance from the nearest edge of the picture."""
    return np.minimum(np.minimum(u, 1 - u), np.minimum(v, 1 - v))


# --------------------------------------------------------------------------- #
# Penrose tiling
def penrose(edge, reach, centre=(0.0, 0.0), turn=0.0):
    """The tiling of two rhombs that never repeats. Returns the corners [n, 4, 2],
    a number from 0 to 1 for the direction of each tile, and whether it is a thin
    one. All tiles come from the division of triangles, so they match."""
    steps = math.ceil(math.log(reach / .95 / edge) / math.log(PHI))
    size = edge * PHI ** steps
    k = np.arange(10)
    ray = lambda i: size * np.exp(1j * (i * math.pi / 5 + math.radians(turn)))
    b, c = ray(k), ray(k + 1)
    b, c = np.where(k % 2 == 0, c, b), np.where(k % 2 == 0, b, c)
    sharp, wide = np.stack([0 * b, b, c]), np.zeros((3, 0), complex)
    for _ in range(steps):
        a, b, c = sharp
        p = a + (b - a) / PHI
        x, y, z = wide
        q, r = y + (x - y) / PHI, y + (z - y) / PHI
        sharp = np.concatenate([np.stack([c, p, b]), np.stack([r, q, x])], 1)
        wide = np.concatenate([np.stack([p, c, a]), np.stack([r, z, x]), np.stack([q, r, y])], 1)
    out, angle, thin = [], [], []
    for flat, (a, b, c) in ((True, sharp), (False, wide)):
        key = np.round(np.stack([(b + c).real, (b + c).imag], 1) / edge * 50).astype(int)
        _, first = np.unique(key, axis=0, return_index=True)    # two halves are one tile
        a, b, c = a[first], b[first], c[first]
        q = np.stack([a, b, b + c - a, c], 1)
        out.append(q)
        angle.append((np.angle((q[:, 2] - q[:, 0]) ** 2) / (2 * math.pi)) % 1.0)
        thin.append(np.full(len(q), flat))
    q = np.concatenate(out) + complex(*centre)
    return np.stack([q.real, q.imag], -1), np.concatenate(angle), np.concatenate(thin)


def penrose_floor(material, edge, box, centre, turn=0.0, light=(1, 1, 1), dark=(.74, .74, .76), cuts=2):
    """The tiling as a mesh in the plane y = 0, box: (x0, z0, x1, z1). Each tile has
    the whole picture, and its direction decides how bright it is, so the floor
    looks like stacked cubes."""
    x0, z0, x1, z1 = box
    corners = np.array([(x0, z0), (x0, z1), (x1, z0), (x1, z1)]) - centre
    q, angle, thin = penrose(edge, np.linalg.norm(corners, axis=1).max() + edge, centre, turn)
    m = q.mean(1)
    keep = (m[:, 0] > x0 - edge) & (m[:, 0] < x1 + edge) & (m[:, 1] > z0 - edge) & (m[:, 1] < z1 + edge)
    q, angle, thin = q[keep], angle[keep], thin[keep]
    # Seen from above: clockwise with x to the right and z up
    d = lambda i, j: q[:, i] - q[:, j]
    turned = d(1, 0)[:, 0] * d(3, 0)[:, 1] - d(1, 0)[:, 1] * d(3, 0)[:, 0] > 0
    q[turned] = q[turned][:, [0, 3, 2, 1]]
    a, k = np.linspace(0, 1, cuts + 1), cuts + 1
    u, v = (x.ravel()[None, :, None] for x in np.meshgrid(a, a))
    p = (1 - u) * (1 - v) * q[:, None, 0] + u * (1 - v) * q[:, None, 1] + \
        u * v * q[:, None, 2] + (1 - u) * v * q[:, None, 3]
    n = len(q)
    p = np.stack([p[..., 0], np.zeros(p.shape[:2]), p[..., 1]], -1).reshape(-1, 3)
    uv = np.broadcast_to(np.concatenate([u, v], -1), (n, k * k, 2)).reshape(-1, 2)
    i = (np.arange(cuts)[:, None] * k + np.arange(cuts)).ravel()
    tri = np.stack([i, i + 1, i + k + 1, i, i + k + 1, i + k], 1).reshape(-1, 3)
    tri = (tri[None] + np.arange(n)[:, None, None] * k * k).reshape(-1, 3)
    if np.cross(p[tri[0, 1]] - p[tri[0, 0]], p[tri[0, 2]] - p[tri[0, 0]])[1] < 0:
        tri = tri[:, ::-1]
    tone = .5 + .5 * np.cos((angle * 2 - .3) * math.pi)
    color = tk.blend(dark, light, tone) * np.where(thin, .93, 1.0)[:, None]
    out = tk.Mesh(material).add(p, (0, 1, 0), uv, tri, np.repeat(color, k * k, 0))
    return clipped(out, lambda p: np.minimum(np.minimum(p[:, 0] - x0, x1 - p[:, 0]),
                                             np.minimum(p[:, 2] - z0, z1 - p[:, 2])))


def clipped(mesh, cut):
    """The part of a mesh where cut(points) is positive."""
    out = tk.Mesh(mesh.material)
    p, n, uv, tri, c = mesh.data
    value = cut(p)
    inside = (value[tri] > 0).sum(1)
    out.add(p, n, uv, tri[inside == 3], c)
    data = np.concatenate([p, n, uv, c], 1)
    for t in tri[(inside > 0) & (inside < 3)]:
        polygon = []
        for i, j in zip(t, np.roll(t, -1)):
            if value[i] > 0:
                polygon.append(data[i])
            if (value[i] > 0) != (value[j] > 0):
                f = value[i] / (value[i] - value[j])
                polygon.append(data[i] * (1 - f) + data[j] * f)
        q = np.array(polygon)
        out.add(q[:, :3], tk.unit(q[:, 3:6]), q[:, 6:8],
                [(0, i, i + 1) for i in range(1, len(q) - 1)], q[:, 8:])
    return out


def penrose_picture(width, height, metres, edge, colors, joint, line):
    """The tiling as a picture. metres: width of the picture. colors: from, to."""
    from PIL import Image, ImageDraw
    k = 2 * width / metres
    size = 2 * width, 2 * height
    centre = size[0] * .31 / k, size[1] * .57 / k
    q, angle, thin = penrose(edge, math.hypot(*size) / k * .8, centre, 11)
    q = q * k
    m = q.mean(1)
    keep = (np.abs(m - np.array(size) / 2) < np.array(size) / 2 + edge * k).all(1)
    image = Image.new("RGB", size)
    draw = ImageDraw.Draw(image)
    tone = .5 + .5 * np.cos((angle * 2 - .3) * math.pi)
    color = (tk.blend(*colors, tone) * np.where(thin, .86, 1)[:, None] * 255).astype(int)
    for i in np.flatnonzero(keep):
        corners = [tuple(x) for x in q[i]]
        draw.polygon(corners, fill=tuple(color[i]))
        draw.line(corners + corners[:1], fill=tuple(int(c * 255) for c in joint), width=line)
    return np.asarray(image.resize((width, height), Image.LANCZOS), float) / 255


# --------------------------------------------------------------------------- #
# Pictures
def skies():
    """Four skies for the windows, side by side. Their horizons follow other
    directions of gravity than the wall in which they are."""
    w, h = 512, 1024
    u, v = tk.grid(w, h)
    n = noise(1024, 5, 6, 21)
    n2 = noise(1024, 9, 5, 22)
    rng = np.random.default_rng(5)

    def ramp(x, *stops):
        at, colors = zip(*stops)
        return np.stack([np.interp(x, at, [c[k] for c in colors]) for k in range(3)], -1)

    def stars(picture, count, where=None):
        for x, y, s in zip(rng.integers(6, w - 6, count), rng.integers(6, h - 6, count),
                           rng.random(count) ** 3):
            if where is None or where[y, x]:
                r = 1 + int(s * 3)
                picture[y - r:y + r + 1, x] += .5 + s
                picture[y, x - r:x + r + 1] += .5 + s

    def lines(picture, x, amount=.22, period=11):
        """Fine lines, as in the rest of the hall"""
        d = np.abs(x / period % 1.0 - .5) * 2
        tone = picture.mean(-1)
        return picture * (1 - amount * np.clip((.75 - tone * .6 - d) * 3, 0, 1))[..., None]

    # Sun in the evening above the sea
    dusk = ramp(v, (0, (.10, .11, .28)), (.3, (.40, .18, .36)), (.5, (.86, .34, .22)), (.62, (1, .74, .34)))
    d = np.hypot((u - .5) * w, (v - .56) * h)
    dusk += np.clip(1 - d / 330, 0, 1)[..., None] ** 2 * (.5, .32, .1)
    cloud = np.clip((n2[:, :w] - .52) * 5, 0, 1) * (v < .5)
    dusk = tk.blend(dusk, (.98, .52, .36), cloud * .5)
    dusk[d < 74] = (1, .93, .66)
    sea = v > .62
    glint = np.clip(1.3 - np.abs(u - .5) / (.07 + (v - .62) * .5), 0, 1) * \
        (np.sin(v * v * 700 + n[:, :w] * 9) * .5 + .5)
    water = tk.blend(ramp(v, (.62, (.62, .26, .26)), (1, (.08, .10, .24))), (1, .78, .42), glint)
    dusk[sea] = water[sea]
    dusk = lines(dusk, v * h)

    # Sideways: the sea stands on the left
    day = ramp(u, (.3, (.86, .90, .84)), (1, (.16, .45, .68)))
    cloud = np.clip((n[:, :w] - .5) * 6, 0, 1) * np.clip((u - .34) * 6, 0, 1)
    day = tk.blend(day, (.97, .95, .88), cloud)
    shade = np.clip((n[:, :w] - np.roll(n, 26, 1)[:, :w]) * -4, 0, 1) * cloud
    day = tk.blend(day, (.50, .60, .70), shade)
    water = ramp(u, (0, (.03, .24, .34)), (.3, (.10, .52, .58)))
    water = tk.blend(water, (.85, .95, .92), np.clip(np.sin(u * u * 900 + n2[:, :w] * 10) - .75, 0, 1) * 2)
    day[u < .3] = water[u < .3]
    day = lines(day, u * w)

    # Night above hills
    night = ramp(v, (0, (.02, .03, .12)), (.6, (.05, .18, .34)), (.85, (.20, .50, .56)))
    stars(night, 260, v < .7)
    x, y = (u - .60) * w, (v - .24) * h
    moon = (np.hypot(x, y) < 84) & (np.hypot(x + 34, y - 12) > 78)
    night += np.clip(1 - np.hypot(x, y) / 260, 0, 1)[..., None] ** 2 * (.14, .2, .24)
    night[moon] = (1, .95, .76)
    for k, (at, c) in enumerate(((.72, (.07, .22, .32)), (.80, (.04, .13, .22)), (.89, (.02, .06, .12)))):
        hill = v > at + .045 * np.sin(u * 7 + k * 2.1) + .05 * (n[200 * k + 40, :w] - .5)
        night[hill] = c
    night = lines(night, v * h, .3)

    # A galaxy and a planet with a ring
    x, y = (u - .42) * w, (v - .36) * h * 1.25
    r, a = np.hypot(x, y), np.arctan2(y, x)
    arm = np.clip(np.cos(2 * (a - np.log(r + 6) * 1.7)), 0, 1) ** 2 * np.exp(-r / 150)
    space = np.zeros((h, w, 3)) + (.05, .03, .11)
    space += (n2[:, :w] ** 3)[..., None] * (.22, .08, .26)
    space += (arm * (.5 + n[:, :w]))[..., None] * (.75, .62, 1.05) + np.exp(-r / 34)[..., None] * (1, .82, .55)
    stars(space, 320)
    x, y = (u - .58) * w, (v - .80) * h
    c, s = math.cos(.4), math.sin(.4)
    x, y = x * c + y * s, y * c - x * s
    ring = np.hypot(x, y * 3.6)
    disk = np.hypot(x, y) < 66
    band = (np.sin(y / 7) * .5 + .5) * .35
    planet = tk.blend((.95, .62, .28), (.60, .25, .18), np.clip(band + (x + y) / 160 + .2, 0, 1))
    space[disk] = planet[disk]
    on = (ring > 88) & (ring < 142) & (~disk | (y > 0)) & (np.abs(ring - 118) > 4)
    space[on] = (.95, .82, .56)
    space = lines(space, v * h, .3)
    return np.clip(np.concatenate([dusk, day, night, space], 1), 0, 1)


def great_night(size=1024):
    """The sky in the great window at the end of the start straight."""
    u, v = tk.grid(size)
    n = noise(size, 5, 6, 31)
    f = v[..., None]
    a = (1 - f) * (.03, .04, .17) + f * (.12, .36, .50)
    a = a + (np.clip(n - .45, 0, 1) ** 1.5)[..., None] * (.25, .30, .55) * (1 - f)
    rng = np.random.default_rng(8)
    for x, y, s in zip(rng.integers(8, size - 8, 520), rng.integers(8, int(size * .8), 520),
                       rng.random(520) ** 4):
        r = 1 + int(s * 5)
        a[y - r:y + r + 1, x] += .4 + s
        a[y, x - r:x + r + 1] += .4 + s
    d = np.hypot(u - .74, v - .2) * size
    a += (np.clip(1 - d / 300, 0, 1) ** 2)[..., None] * (.25, .28, .3)
    a[d < 78] = (1, .95, .78)
    crater = (d < 78) & (n > .56)
    a[crater] = (.86, .79, .62)
    for k, (at, c) in enumerate(((.80, (.10, .27, .38)), (.87, (.06, .16, .26)), (.94, (.03, .08, .15)))):
        a[v > at + .04 * np.sin(u * (6 + 3 * k) + k * 2) + .06 * (n[150 * k + 9] - .5)] = c
    d = np.abs(v * size / 10 % 1 - .5) * 2
    return np.clip(a * (1 - .25 * np.clip((.6 - a.mean(-1) - d) * 3 + .5, 0, 1))[..., None], 0, 1)


def facade():
    """Doors and windows, 8 cells of 256 x 512 with a round arch: red, blue and
    yellow door, dark and lit window, two skies, shutters."""
    w, h = 256, 512
    u, v = tk.grid(w, h)
    x, y = (u - .5) * 2, (v * h - w / 2) / (w / 2)
    arch = np.where(y < 0, np.hypot(x, y), np.abs(x)) < .985
    rim = np.where(y < 0, np.hypot(x, y), np.abs(x)) > .90
    out = []
    n = noise(512, 6, 5, 41)[:, :w]

    def cell(color, alpha=arch):
        color = np.array(np.broadcast_to(color, (h, w, 3)))
        color[rim] *= .35
        out.append(np.dstack([np.clip(color, 0, 1), alpha]))

    for paint in (RED, TEAL, OCHRE):
        tone = .82 - .25 * (np.abs(x * 4 % 1.0 - .5) > .43) - .3 * np.clip(.4 - v, 0, 1)
        panel = (np.abs(np.abs(x) - .45) < .3) & (np.abs((v * 4) % 1.0 - .5) < .36) & (v > .28)
        a = engrave(np.where(panel, tone * .82, tone), 9, paint, INK, .7, ((0, 1), (1, 1), (1, 0)))
        a[(np.abs(x) < .02) & (v > .02)] = INK
        a[np.hypot((np.abs(x) - .10) * w / 2, (v - .62) * h) < 7] = (.95, .85, .5)
        cell(a)
    deep = np.clip(.10 + .35 * (x + 1) / 2 + .25 * v, 0, 1)
    bars = (np.abs(x) < .035) | (np.abs(v * 4 % 1.0 - .02) < .02)
    a = engrave(deep, 9, (.55, .58, .62), (.07, .08, .13), .92)
    a[bars] = np.array(PAPER) * .8
    cell(a)
    a = tk.blend((1.0, .80, .42), (.85, .42, .12), np.clip(np.hypot(x, (v - .6) * 2.4), 0, 1))
    a[bars] = (.30, .16, .10)
    cell(a)
    a = tk.blend((.03, .04, .16), (.10, .40, .52), v)
    rng = np.random.default_rng(4)
    for p, q in zip(rng.integers(20, w - 20, 60), rng.integers(20, h - 120, 60)):
        a[q - 1:q + 2, p - 1:p + 2] = (1, .95, .8)
    a[np.hypot((u - .6) * w, (v - .3) * h) < 26] = (1, .94, .74)
    cell(a)
    a = tk.blend(tk.blend((.20, .50, .70), (.90, .90, .82), v), (.98, .96, .9), np.clip((n - .5) * 6, 0, 1))
    a[np.abs(v - .80) < .004] = INK
    a[v > .8] = (.10, .46, .50)
    cell(a)
    a = engrave(.86 - .5 * (np.abs(v * 26 % 1.0 - .5) > .36) - .2 * (np.abs(x) < .03), 8,
                (.45, .56, .52), INK, .7, ((1, 0), (1, 1), (0, 1)))
    a[np.abs(x) < .025] = INK
    cell(a)
    return np.concatenate(out, 1)


def materials(t, numbers):
    """All materials. numbers: pictures of the storey sign."""
    n = noise(512, 8, 5, 4)
    fine = noise(512, 48, 3, 5)
    u, v = tk.grid(512)
    rng = np.random.default_rng(2)

    # Tiles of the three faces. The lines follow the sides of each tile.
    b = border(u, v)
    tone = .93 - .10 * n - .30 * np.clip(1 - b / .05, 0, 1) - .20 * np.clip((u + v - 1.15) * 1.4, 0, 1)
    for name, paper in (("floor", (.84, .79, .68)), ("west", (.66, .75, .79)), ("north", (.86, .68, .58))):
        a = engrave(tone, 17, paper, INK, .62, ((1, 0), (1, 1), (0, 1)))
        a[b < .009] = np.array(INK) * 1.6
        t.material(name, a, jpeg=True)

    # Blocks of stone, 4 m
    row = np.floor(v * 8).astype(int)
    x = u * 4 + (row % 2) * .5
    block = np.floor(x).astype(int) % 4
    light = rng.random((8, 4))[row, block]
    bx, by = x % 1.0, v * 8 % 1.0
    joint = np.minimum(np.minimum(bx, 1 - bx) * 1.0, np.minimum(by, 1 - by) * .5)
    tone = .74 + .26 * light - .12 * fine - .4 * np.clip(1 - (1 - by) / .22, 0, 1) - .3 * np.clip(1 - (1 - bx) / .10, 0, 1)
    a = engrave(tone, 11, (.86, .795, .70), INK, .66)
    a[joint < .014] = np.array(INK) * 2
    t.material("stone", a, jpeg=True)
    # Plain stone for columns, statues and mouldings, 2 m
    a = engrave(.86 - .28 * n - .08 * fine, 13, (.80, .74, .66), INK, .55, ((1, 2), (-2, 1), (0, 1)))
    t.material("plain", a, jpeg=True)
    a = engrave(.80 - .4 * n - .1 * fine, 13, (.42, .41, .44), (.10, .10, .13), .7, ((1, 2), (-2, 1), (0, 1)))
    t.material("dark", a, jpeg=True)

    # The road: dark tiles between two light lines, 12 x 24 m
    w, h = 1024, 2048
    ru, rv = tk.grid(w, h)
    a = penrose_picture(w, h, 12.0, 1.35, ((.150, .160, .205), (.285, .300, .350)), (.42, .42, .43), 5)
    worn = noise(2048, 24, 5, 9)[:, :w]
    a *= (.88 + .24 * worn)[..., None]
    plain, light = tk.blend((.20, .20, .24), (.27, .27, .31), worn), (.86, .82, .71)
    sharp = lambda x: np.clip(x * w / 12 + .5, 0, 1)        # x: metres into a shape
    side = np.minimum(ru, 1 - ru) * 12
    a = tk.blend(a, plain, sharp(.75 - side))
    a = tk.blend(a, light, sharp(.14 - np.abs(side - .56)))
    # A row of small tiles shows the middle
    middle = .20 - np.abs(ru - .5) * 12 - np.abs(rv * 24 % 6.0 - 1.6) * .148
    a = tk.blend(tk.blend(a, (.10, .10, .13), sharp(middle + .05)), light, sharp(middle))
    # The tiling can't be repeated, so a band of plain stone is where the picture ends
    end = np.minimum(rv, 1 - rv) * 24
    a = tk.blend(a, plain, sharp(np.minimum(.55 - end, side - .75)))
    a = tk.blend(a, (.60, .57, .50), sharp(np.minimum(.05 - np.abs(end - .50), side - .75)))
    t.material("road", a, jpeg=True, smooth=.25)

    # Stairs, two treads in one picture. Each gets darker towards the step behind it.
    w, h = 1024, 512
    ru, rv = tk.grid(w, h)
    x = np.abs(ru - .5) * 12
    s, s2 = noise(1024, 10, 5, 6)[:h], noise(1024, 60, 3, 7)[:h]
    tread = []
    for shift in (0.0, .5):
        joint = np.abs((ru * 8 + shift) % 1.0 - .5) > .492
        tone = .92 - .14 * s - .20 * rv - .3 * joint
        a = engrave(tone, 13, (.66, .62, .53), INK, .8, ((0, 1), (1, 1), (-1, 1)))
        a = np.where((x < 3.0)[..., None], carpet(x, rv, s2, np.full_like(rv, .95)), a)
        # Going down, the steps themselves are hidden from the driver. What shows them
        # is the edge: light, and behind it the shadow on the tread below.
        # It is long, because the first metre of it is hidden, too.
        shadow = np.clip((rv - .22) / .40, 0, 1)
        a *= (1.12 - .74 * shadow * shadow * (3 - 2 * shadow))[..., None]
        edge = rv < .075
        a[edge & (x >= 3)] = (.97, .93, .82)
        a[edge & (x < 3)] = (1.0, .84, .52)
        a[(rv >= .075) & (rv < .095)] *= .4
        tread.append(a)
    t.material("tread", np.concatenate(tread, 0), jpeg=True)
    ru, rv = tk.grid(1024, 64)
    x = np.abs(ru - .5) * 12
    a = engrave(.55 - .3 * rv, 9, (.62, .59, .54), INK, .8, ((1, 0), (1, 1), (0, 1)))
    a = np.where((x < 3.0)[..., None], np.array([.30, .05, .04]) * (1.15 - .5 * rv)[..., None], a)
    t.material("riser", a, jpeg=True)

    # Walls beside the road: inner side, top and outer side next to each other, 4 m
    u, v = tk.grid(256)
    n4 = noise(256, 8, 4, 12)
    for name, paint in (("red", RED), ("teal", TEAL), ("ochre", OCHRE)):
        for stripes in (False, True):
            # A row of small arches, only drawn
            z = np.abs(v * 4 % 1.0 - .5)
            y = np.where(u < .5, u, 1 - u) / .41      # 0 foot, 1 top
            inside = (z < .30) & (y < .50 + np.sqrt(np.clip(.09 - z ** 2, 0, 1)) * .75) & (y > .10)
            tone = np.where(inside, .38 + .25 * (v * 4 % 1.0), .92 - .2 * n4 - .25 * (np.abs(y - .10) < .02))
            a = engrave(tone, 9, (.88, .84, .74), INK, .72, ((1, 1), (-1, 1), (0, 1)))
            if stripes:         # in bends, so that they are seen from far away
                on = (v * 2 % 1.0 < .5)
                a = np.where(on[..., None], np.asarray(paint) * (.95 - .15 * n4)[..., None],
                             np.array([.92, .89, .80]) * (1 - .1 * n4)[..., None])
                a[np.abs(v * 4 % 1.0) < .03] *= .5
            top = (u > .412) & (u < .588)
            a[top] = (np.asarray(paint) * (1.0 - .15 * n4)[..., None])[top]
            a[(np.abs(u - .412) < .012) | (np.abs(u - .588) < .012)] = np.array(INK) * 1.3
            t.material(f"edge_{name}{'_bend' if stripes else ''}", a)

    # An arcade under the road, 8 x 12 m, only drawn
    ru, rv = tk.grid(512)
    x, y = np.abs(ru - .5) * 8, (1 - rv) * 12
    arch = np.where(y > 6.5, np.hypot(x, y - 6.5), x)
    tone = .84 - .15 * n
    tone = np.where(np.abs(arch - 3.0) < .28, .97, tone)
    tone = np.where(arch < 2.75, .10 + .42 * ru + .1 * n, tone)
    tone = np.where(np.abs(y - 10.7) < .22, .98, np.where(np.abs(y - 10.35) < .14, .4, tone))
    a = engrave(tone, 11, PAPER, INK, .78)
    a[np.abs(arch - 2.75) < .05] = INK
    t.material("arcade", a, jpeg=True)

    t.material("facade", facade(), "cut")
    t.material("skies", skies(), "glow", jpeg=True)
    t.material("night", great_night(), "glow", jpeg=True)
    u, v = tk.grid(256)
    n4 = noise(256, 6, 4, 14)
    # Faces of the impossible triangles. No light falls on them, so that all three
    # beams have the same brightness from everywhere.
    t.material("tri_light", engrave(.88 - .16 * n4, 16, (.74, .70, .60), INK, .75), "glow", jpeg=True)
    t.material("tri_red", engrave(.72 - .1 * n4, 16, (.72, .14, .08), (.30, .03, .04), .8,
                                  ((1, 0), (0, 1), (1, 1))), "glow", jpeg=True)
    t.material("tri_dark", engrave(.5 - .1 * n4, 16, (.30, .29, .36), (.09, .08, .13), .9,
                                   ((-1, 1), (1, 1), (0, 1))), "glow", jpeg=True)

    # A band of coloured tiles, 32 x 4.6 m
    a = penrose_picture(1024, 148, 32.0, 2.3, ((.60, .15, .10), (.90, .84, .72)), (.30, .16, .13), 3)
    t.material("frieze", a, jpeg=True)

    # Leaves: short strokes in arcs
    x, y = u * 9, v * 9
    y = y + .5 * (np.floor(x) % 2)
    d = np.hypot(x % 1 - .5, (y % 1 - .1) * .9)
    tone = np.clip(.95 - d * .95 - .3 * n4 - .5 * (np.abs(d - .52) < .06), 0, 1)
    t.material("leaves", engrave(tone, 8, (.52, .68, .34), (.08, .17, .11), .75), jpeg=True)
    t.material("apple", (.80, .10, .06), smooth=.25)
    b = border(u, v)
    a = engrave(.95 - .25 * n4 - .25 * (u + v > 1.2), 14, (.97, .70, .22), (.42, .20, .04), .5, ((1, 0), (1, 1), (0, 1)))
    a[b < .035] = (.33, .15, .04)
    t.material("gold", a, smooth=.55, metal=.35, glow=.12)
    # Roofs, coloured by their vertices
    x, y = u * 12, v * 12
    d = np.hypot((x + .5 * (np.floor(y) % 2)) % 1 - .5, y % 1)
    t.material("dome", engrave(np.clip(1.05 - .5 * d ** 2 - .5 * (np.abs(d - .62) < .07), 0, 1), 7,
                               (1, .97, .90), (.12, .10, .13), .75), jpeg=True)
    t.material("glass", (1.0, .80, .42), "glow")
    # Rails with posts, 2 x 1 m
    z = np.abs(u * 4 % 1.0 - .5)
    post = z < .10 + .13 * np.sin(np.clip(v, 0, 1) * math.pi) ** 2 * (v > .25)
    on = post | (v < .16) | (v > .88)
    a = engrave(np.where(on, .9 - .9 * np.clip(u * 4 % 1.0 - .5, 0, 1), .3), 9, PAPER, INK, .7)
    t.material("rail", np.dstack([a, on]), "cut", double=True)
    # Flags in the three colours, with the emblem
    w, h = 256, 512
    u, v = tk.grid(w, h)
    cells = []
    for paint in (RED, TEAL, OCHRE):
        fold = np.sin(u * 14 + .8 * np.sin(v * 5)) * .5 + .5
        a = engrave(.95 - .4 * fold, 9, paint, np.array(paint) * .25, .7, ((1, 0), (0, 1), (1, 1)))
        a[(np.abs(np.abs(u - .5) - .43) < .012)] = (.95, .88, .70)
        for tone_, q in zip(((.97, .93, .82), (.72, .66, .56), (.16, .13, .16)), tribar(38, 17)):
            a[inside_polygon(q, (u - .5) * w, -(v - .42) * h)] = tone_
        a[(v > .93) & (np.abs(u - .5) < (v - .93) * 5)] = 0
        cells.append(np.dstack([a, (v < .93) | (np.abs(u - .5) > (v - .93) * 5)]))
    t.material("flags", np.concatenate(cells, 1), "cut", double=True)
    t.material("storeys", numbers)
    t.material("board", tk.text_picture("STOREY", 512, 128, INK, (.92, .88, .77), font="title", fill=.8))
    u, v = tk.grid(256, 64)
    check = (np.floor(u * 16) + np.floor(v * 2)) % 2
    t.material("line", tk.blend((.12, .12, .15), (.92, .88, .77), check))


def carpet(x, v, grain, tone):
    """The red runner on the stairs, x: metres from its middle."""
    a = np.array(RED) * (.62 + .25 * grain)[..., None]
    a[np.abs(x - 2.62) < .10] = (.90, .72, .36)
    a[np.abs(x - 2.36) < .04] = (.90, .72, .36)
    diamond = x / .55 + np.abs(v - .52) / .26
    a[np.abs(diamond - .9) < .12] = (.80, .58, .28)
    a[diamond < .45] = (.80, .58, .28)
    return a * tone[..., None]


def sky(d):
    """The sky above the hall: clouds with a dark and a light side, drawn with lines
    that follow their shape."""
    x, y, z = np.moveaxis(d, -1, 0)
    size = 1024
    big, small = noise(size, 5, 6, 17), noise(size, 6, 5, 18)
    k = .28 / np.maximum(1.02 + y, .3)          # seen from below, without a seam
    at = lambda table, dx=0.0, dz=0.0: table[((z * k + .5 + dz) % 1.0 * size).astype(int) % size,
                                             ((x * k + .5 + dx) % 1.0 * size).astype(int) % size]
    c = at(big) * .8 + at(small, .3, .1) * .2
    light = c - (at(big, .010, -.006) * .8 + at(small, .31, .094) * .2)
    f = np.clip((c - .45) * 5, 0, 1)
    paper = tk.blend((.93, .83, .66), (.42, .57, .63), np.clip(y * 1.2 + .05, 0, 1) ** .7)
    shade = np.clip(.5 - light * 9, 0, 1) * f
    paper = tk.blend(paper, tk.blend((.97, .93, .84), (.68, .68, .72), shade), f)
    # The lines are circles around the lower end of the open corner
    # They are wide and faint, and end where the clouds are bright. Fine lines would
    # get other patterns from the pixels of the screen.
    line = ((x - z) * 21 - y * 3 + c * 2.5) % 1.0
    width = .75 * shade + .35 * (1 - f)
    ink = np.clip((width - np.abs(line - .5) * 2) * 1.6 + .3, 0, 1) * np.clip(width * 4 - .3, 0, 1)
    return tk.blend(paper, (.27, .30, .38), ink * .20)


# --------------------------------------------------------------------------- #
# Impossible triangles
def tribar(r, w):
    """Outlines of the three faces in the plane, counterclockwise. r: radius of the
    circle in the middle, w: width of a face."""
    normal = [np.array([math.sin(a), -math.cos(a)]) for a in np.radians((0, 120, 240))]

    def corner(i, a, j, b):
        return np.linalg.solve(np.array([normal[i % 3], normal[j % 3]]), [a, b])

    out = []
    for k in range(3):
        q = np.array([corner(k, r + 2 * w, k + 1, -(2 * r + 3 * w)), corner(k, r + 2 * w, k + 1, r + w),
                      corner(k + 1, r + w, k + 2, r), corner(k + 1, r, k + 2, r),
                      corner(k + 1, r, k, r + w), corner(k, r + w, k - 1, r + 2 * w)])
        out.append(q if tk._area(q) > 0 else q[::-1])
    return out


def inside_polygon(q, x, y):
    out = np.zeros(np.shape(x), bool)
    for (x0, y0), (x1, y1) in zip(q, np.roll(q, -1, 0)):
        with np.errstate(divide="ignore", invalid="ignore"):
            out ^= ((y0 > y) != (y1 > y)) & (x < (x1 - x0) * (y - y0) / (y1 - y0) + x0)
    return out


TRI = "tri_light", "tri_red", "tri_dark"


def flat_triangle(r, w, depth):
    """An impossible triangle as a plate, right from the front and from the back.
    Its middle is at the origin."""
    return [subdivided(tk.extrude(q, depth, m, 4.0), 5.0) for m, q in zip(TRI, tribar(r, w))]


def subdivided(mesh, edge):
    """Halves the longest side of triangles until all are short enough."""
    p, n, uv, tri, c = mesh.data
    data = np.concatenate([p, n, uv, c], 1)[tri]
    for _ in range(12):
        side = np.linalg.norm(data[:, :, :3] - np.roll(data[:, :, :3], -1, 1), axis=2)
        long = side.max(1) > edge
        if not long.any():
            break
        d, k = data[long], side[long].argmax(1)
        i = np.arange(len(d))
        a, b, c_ = d[i, k], d[i, (k + 1) % 3], d[i, (k + 2) % 3]
        m = (a + b) / 2
        data = np.concatenate([data[~long], np.stack([a, m, c_], 1), np.stack([m, b, c_], 1)])
    q = data.reshape(-1, 11)
    return tk.Mesh(mesh.material).add(q[:, :3], q[:, 3:6], q[:, 6:8],
                                      np.arange(len(q)).reshape(-1, 3), q[:, 8:])


def real_triangle(eye, target, near, length, thick, turn=0.0):
    """Three straight beams at right angles that only meet in the eye of somebody
    at the point eye: from there, their open ends hide the gap between them. Every
    point is moved along its ray from the eye, so that perspective doesn't spoil it.
    near: metres from the eye to its first point."""
    s3 = math.sqrt(3)
    # The camera looks along (1, 1, 1) of the beams
    look = np.ones(3) / s3
    side = tk.unit(np.array([1.0, -1.0, 0.0]))
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    up = np.cross(side, look)
    side, up = side * c + up * s, up * c - side * s
    half, e = thick / 2, np.eye(3) * length
    corner = [np.zeros(3), e[0], e[0] + e[1], e[0] + e[1] + e[2]]
    boxes = []
    for a, b in zip(corner, corner[1:]):
        low, high = np.minimum(a, b) - half, np.maximum(a, b) + half
        boxes.append((low, high))
    # A short piece of the last beam at the near end. It is cut along the line of
    # sight and the edge of the first beam, so the far beam seems to go on from there.
    boxes.append((np.array([-half, -half, -half - 2.5 * thick]), np.array([half, half, -half])))
    across = tk.unit(np.cross(look, np.eye(3)[0]))
    across = across if across[2] > 0 else -across
    cut = across @ (half, half, -half) - .01 * thick
    out = {m: tk.Mesh(m) for m in TRI}
    for i, (low, high) in enumerate(boxes):
        for axis in range(3):
            for k in (0, 1):
                j, l = (x for x in range(3) if x != axis)
                q = np.zeros((4, 3))
                q[:, axis] = (low, high)[k][axis]
                q[:, j] = np.array([low[j], high[j], high[j], low[j]])
                q[:, l] = np.array([low[l], low[l], high[l], high[l]])
                normal = np.eye(3)[axis] * (1 if k else -1)
                if np.dot(np.cross(q[1] - q[0], q[3] - q[0]), normal) < 0:
                    q = q[::-1]
                size = (high - low)
                m = tk.Mesh(TRI[axis])
                uv = q[:, [j, l]] / 6
                m.quad(*q, uv=uv, cuts=(max(1, int(np.linalg.norm(q[1] - q[0]) / 4)),
                                        max(1, int(np.linalg.norm(q[3] - q[0]) / 4))))
                if i == 3:
                    m = clipped(m, lambda p: p @ across - cut)
                out[TRI[axis]].join(m)
    q = [(x, y, (cut - across @ (x, y, 0)) / across[2]) for x, y in
         ((-half, -half), (half, -half), (half, half), (-half, half))]
    out["tri_dark"].quad(*q)            # closes the end that was cut
    middle = sum(corner[:3]) / 3
    eye, target = np.asarray(eye, float), np.asarray(target, float)
    view = tk.basis(target - eye)
    centre = np.linalg.norm(target - eye)
    result = []
    for m in out.values():
        p, n, uv, tri, c = m.data
        q = p - middle
        depth = near + p @ look + half * s3
        x, y = q @ side, q @ up
        k = depth / centre
        world = eye + np.outer(x * k, view[:, 0]) + np.outer(y * k, view[:, 1]) + np.outer(depth, view[:, 2])
        t = np.cross(world[tri[:, 1]] - world[tri[:, 0]], world[tri[:, 2]] - world[tri[:, 0]])
        want = n[tri[:, 0]]
        want = np.outer(want @ side, view[:, 0]) + np.outer(want @ up, view[:, 1]) + np.outer(want @ look, view[:, 2])
        if np.median(tk.dot(t, want)) < 0:
            tri = tri[:, ::-1]
        q = world[tri]
        n = tk.unit(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]))
        result.append(tk.Mesh(m.material).add(q.reshape(-1, 3), np.repeat(n, 3, 0), uv[tri].reshape(-1, 2),
                                              np.arange(tri.size).reshape(-1, 3)))
    return result


# --------------------------------------------------------------------------- #
# Buildings
def arch_points(width, spring, segments):
    a = np.linspace(math.pi, 0, segments + 1)
    r = width / 2
    return [(-r, 0.0)] + [(r * math.cos(x), spring + r * math.sin(x)) for x in a] + [(r, 0.0)]


def arch_wall(width, height, opening, spring, depth, material="stone", tile=4.0, segments=10,
              step=8.0, back=True, top=True, sides=True):
    """A wall with one round arch, its front at z = -depth/2."""
    m = tk.Mesh(material)
    r, z = opening / 2, depth / 2
    q = arch_points(opening, spring, segments)
    strips = [((-width / 2, 0.0), (-r, 0.0))] + list(zip(q[1:-1], q[2:-1])) + [((r, 0.0), (width / 2, 0.0))]
    for (x0, y0), (x1, y1) in strips:
        cuts = (max(1, round((x1 - x0) / step)), max(1, round((height - min(y0, y1)) / step)))
        uv = [(x0 / tile, -height / tile), (x1 / tile, -height / tile), (x1 / tile, -y1 / tile), (x0 / tile, -y0 / tile)]
        uv = np.array(uv) + [0, round(height / tile / 2)]
        m.quad((x0, height, -z), (x1, height, -z), (x1, y1, -z), (x0, y0, -z), uv, cuts)
        if back:
            m.quad((x1, height, z), (x0, height, z), (x0, y0, z), (x1, y1, z), uv, cuts)
    s = 0.0
    for (x0, y0), (x1, y1) in zip(q, q[1:]):
        d = math.hypot(x1 - x0, y1 - y0)
        m.quad((x0, y0, z), (x0, y0, -z), (x1, y1, -z), (x1, y1, z),
               ((depth / tile, s % 4), (0, s % 4), (0, s % 4 + d / tile), (depth / tile, s % 4 + d / tile)),
               (1, max(1, round(d / step))))
        s += d / tile
    faces = "t" * top + "lr" * sides
    if faces:
        m.join(tk.box((width, height, depth), tile=tile, faces=faces, max_edge=step * 1.5))
    return m


def arch_band(opening, spring, thick, proud, material="plain", segments=10, foot=0.0):
    """A moulding around an arch, it stands out by proud to -z."""
    m = tk.Mesh(material)
    inner = arch_points(opening, spring, segments)
    outer = arch_points(opening + 2 * thick, spring, segments)
    inner[0], inner[-1] = (inner[0][0], foot), (inner[-1][0], foot)
    outer[0], outer[-1] = (outer[0][0], foot), (outer[-1][0], foot)
    s = 0.0
    for (a, b, c, d) in zip(inner, inner[1:], outer, outer[1:]):
        length = math.hypot(d[0] - c[0], d[1] - c[1]) / 2
        uv = ((s, 0), (s + length, 0), (s + length, thick / 2), (s, thick / 2))
        cuts = max(1, round(length / 4)), 1
        m.quad((*c, -proud), (*d, -proud), (*b, -proud), (*a, -proud), uv, cuts)
        m.quad((*c, 0), (*d, 0), (*d, -proud), (*c, -proud), uv, cuts)
        m.quad((*a, -proud), (*b, -proud), (*b, 0), (*a, 0), uv, cuts)
        s = (s + length) % 4
    return m


def cell(index, count=8):
    """Picture coordinates of a cell of an atlas."""
    e = .004 / count
    return ((index / count + e, .002), ((index + 1) / count - e, .002),
            ((index + 1) / count - e, .998), (index / count + e, .998))


def opening(index, width, height, frame=0.25):
    """A door or window of the atlas "facade", with a frame. On the plane z = 0."""
    parts = [tk.panel(width, height, "facade", cell(index), (1, 1)).moved(tk.matrix((0, 0, -.04)))]
    if frame:
        spring = height - width / 2
        parts.append(arch_band(width * .97, spring, frame, frame * .9, segments=6 if width > 1.8 else 4))
    return parts


def flight(steps, width, rise=0.5, run=0.5):
    """Stairs that go up along +z, with a wall behind their last step. If rise and
    run are equal, they are also stairs for those who stand on that wall."""
    m, wall = tk.Mesh("plain"), tk.Mesh("stone")
    for i in range(steps):
        m.join(tk.box((width, (i + 1) * rise, run), (0, 0, (i + .5) * run), tile=2.0, faces="tb"))
    length, top = steps * run, steps * rise
    for s in (-1, 1):
        q = [(0, 0), (length + .01, 0), (length + .01, top + .9), (length - .6, top + .9), (-.4, .9), (-.4, 0)]
        side = tk.extrude(q, .5, "stone", 4.0)
        wall.join(side.moved(tk.matrix((s * (width / 2 + .25), 0, 0), (-1, 0, 0))))
    return [m, wall]


def railing(points, height=1.0):
    """Rails with posts between points (x, y, z)."""
    m = tk.Mesh("rail")
    for a, b in zip(points, points[1:]):
        a, b = np.asarray(a, float), np.asarray(b, float)
        n = max(1, round(np.linalg.norm(b - a) / 2))
        for k in range(0, n, 8):
            p, q = a + (b - a) * k / n, a + (b - a) * min(k + 8, n) / n
            up = np.array([0, height, 0])
            m.quad(p + up, q + up, q, p, ((0, 0), (min(8, n - k), 0), (min(8, n - k), 1), (0, 1)))
    return m


def balcony(width, depth, door):
    """A door with a balcony, on a wall in the plane z = 0."""
    parts = opening(door, 1.9, 3.6, .3)
    slab = tk.box((width, .35, depth), (0, -.35, -depth / 2), tile=2, faces="lrtdb")
    w, d = width / 2 - .1, depth - .1
    parts += [slab.using("plain"), railing([(-w, 0, 0), (-w, 0, -d), (w, 0, -d), (w, 0, 0)])]
    for x in (-width / 2 + .5, width / 2 - .5):
        parts.append(tk.box((.4, 1.1, depth * .7), (x, -1.4, -depth * .35), "plain", 2, "lrdb"))
    return parts


def house(rng, w, d, h, accent, roof=None, detail=True):
    """A building with doors and windows all around, since it is seen from three
    directions of gravity."""
    # Plaster in the mood of its face, so that every view tells the directions apart
    tint = np.array((((1, 1, .98), (1, .92, .80), (.94, .82, .70), (.97, .97, .97)),
                     ((.80, .95, 1), (.92, .98, 1), (.68, .84, .88), (.98, .98, .94)),
                     ((1, .84, .74), (1, .93, .86), (.92, .72, .62), (1, .90, .70)))[accent][rng.integers(4)])
    body = tk.box((w, h, d), tile=4.0, faces="lrfbt", max_edge=6).using("stone").tinted(tint)
    plain = [tk.box((w + .8, 1.0, d + .8), tile=2, faces="lrfbt")]
    levels = max(1, int((h - 1.5) // 4.2))
    step = (h - 1.5) / levels
    for y in ([h - .7] if levels < 4 else [h - .7, round(levels / 2) * step + .9]):
        plain.append(tk.box((w + .9, .6, d + .9), (0, y, 0), tile=2))
    parts = [body]
    for side, (x, z, heading) in enumerate(((0, -d / 2, 0), (0, d / 2, 180), (-w / 2, 0, 90), (w / 2, 0, 270))):
        width = w if side < 2 else d
        place = tk.turned((x, 0, z), heading)
        columns = max(1, int((width - 1) // 3.4))
        for level in range(levels):
            for k in range(columns):
                at = place @ tk.matrix(((k - (columns - 1) / 2) * width / columns, 1.3 + level * step, 0))
                if level == 0 and k == columns // 2:
                    new = opening(accent, 2.0, 3.6, .3 if detail else 0)
                else:
                    kind = rng.choice((3, 3, 3, 4, 4, 5, 6, 7))
                    new = opening(int(kind), 1.4, 2.5, .2 if detail else 0)
                parts += [m.moved(at) for m in new]
    roof = roof or rng.choice(("dome", "flat", "pyramid", "steps"))
    r = min(w, d) / 2
    if roof == "dome":
        plain.append(tk.cylinder(r * .82, 1.6, segments=16, tile=2).moved(tk.matrix((0, h, 0))))
        a = np.radians(np.linspace(0, 90, 6))
        dome = tk.lathe([(math.cos(x) * r * .8, math.sin(x) * r * .9) for x in a], "gold" if accent == 2 else "plain",
                        16, 8, 2).moved(tk.matrix((0, h + 1.6, 0)))
        parts.append(dome.using("dome").tinted((RED, TEAL, OCHRE)[accent]))
        plain.append(tk.cylinder(.25, 2.2, segments=6, top=.05).moved(tk.matrix((0, h + 1.5 + r * .9, 0))))
    elif roof == "pyramid":
        top = tk.cylinder(r * 1.38, r * 1.3, segments=4, top=0).moved(tk.turned((0, h, 0), 45))
        p, n, uv, tri, c = top.data
        parts.append(tk.Mesh("dome").add(p, n, uv * [4, 2], tri, np.array((RED, TEAL, OCHRE)[accent])))
    elif roof == "steps":
        for k in range(1, 4):
            plain.append(tk.box((w * (1 - k * .24), .9, d * (1 - k * .24)), (0, h + (k - 1) * .9, 0), tile=2, faces="lrfbt"))
    else:
        x, z = w / 2 + .2, d / 2 + .2
        parts.append(railing([(-x, h, -z), (x, h, -z), (x, h, z), (-x, h, z), (-x, h, -z)]))
    return parts + [m.using("plain") for m in plain]


def drum(sides, radius, height, opening_, spring, depth, material="stone"):
    """A tower storey with an arch on each of its sides. radius: of the sides."""
    width = 2 * radius * math.tan(math.pi / sides)
    wall = arch_wall(width + depth * .4, height, opening_, spring, depth, material, segments=8, step=6, sides=False)
    band = arch_band(opening_, spring, .5, .35, segments=8).moved(tk.matrix((0, 0, -depth / 2)))
    parts = []
    for k in range(sides):
        a = 2 * math.pi * (k + .5) / sides
        out = np.array([math.sin(a), 0, math.cos(a)])
        m = tk.matrix(out * (radius - depth / 2), -out)
        parts += [wall.moved(m), band.moved(m)]
    return parts


def ring(sides, radius, height, y, material="plain"):
    """A cornice or a floor of a tower."""
    m = tk.lathe([(0, y), (radius, y), (radius, y + height), (0, y + height)], material, sides, 12, 1, False)
    p, n, uv, tri, c = m.data           # horizontal faces get their picture from above
    level = np.abs(n[:, 1]) > .5
    uv = np.where(level[:, None], p[:, [0, 2]] / 4, uv)
    return tk.Mesh(material).add(p, n, uv, tri, c).moved(tk.turned(h=180 / sides))


def quasicrystal(radius):
    """Body of 30 golden rhombs, the solid counterpart of the tiling."""
    ico = np.array([np.roll((0, a, b * PHI), k) for k in range(3) for a in (-1, 1) for b in (-1, 1)], float)
    m = tk.Mesh("gold")
    faces = [(i, j, k) for i in range(12) for j in range(i) for k in range(j)
             if max(np.linalg.norm(ico[a] - ico[b]) for a, b in ((i, j), (j, k), (i, k))) < 2.01]
    centre = {f: ico[list(f)].mean(0) for f in faces}
    for i in range(12):
        for j in range(i):
            if np.linalg.norm(ico[i] - ico[j]) < 2.01:
                a, b = (centre[f] for f in faces if i in f and j in f)
                k = np.linalg.norm(ico[i] + ico[j]) / np.linalg.norm(a + b)
                q = np.array([ico[i], a * k, ico[j], b * k]) * radius / np.linalg.norm(ico[0])
                if np.dot(np.cross(q[1] - q[0], q[3] - q[0]), q.mean(0)) < 0:
                    q = q[::-1]
                m.quad(*q, cuts=(2, 2))
    return m


def apple_tree(rng, near=True):
    """A round tree in a box, 5 m high."""
    parts = [tk.box((2.0, 1.2, 2.0), tile=2, faces="lrfb").using("plain"),
             tk.box((2.3, .25, 2.3), (0, 1.1, 0), tile=2).using("plain"),
             tk.cylinder(.16, 2.0, "dark", 6).moved(tk.matrix((0, 1.3, 0)))]
    crown = tk.sphere(1.55, "leaves", *((12, 8) if near else (9, 6)))
    p, n, uv, tri, c = crown.data
    bump = 1 + .10 * np.sin(p[:, 0] * 3.1 + 1) * np.sin(p[:, 1] * 2.7) + .08 * np.sin(p[:, 2] * 4.3 + p[:, 1] * 2)
    shade = .66 + .34 * np.clip(p[:, 1] / 1.55 * .5 + .6, 0, 1)
    parts.append(tk.Mesh("leaves").add(p * bump[:, None] + [0, 4.2, 0], n, uv * [3, 1.5], tri, np.outer(shade, np.ones(3))))
    apple = tk.sphere(.23, "apple", 6, 4) if near else tk.sphere(.26, "apple", 4, 2)
    count = 13 if near else 9
    for k in range(count):
        y = 1 - 2 * (k + .5) / count
        a = k * math.pi * (3 - math.sqrt(5)) + rng.random() * .4
        r = math.sqrt(1 - y * y)
        parts.append(apple.moved(tk.matrix(np.array([math.sin(a) * r, y, math.cos(a) * r]) * 1.58 + [0, 4.2, 0])))
    return parts


def flag(index, width, height):
    """A flag that hangs in the plane z = 0, its upper middle at the origin."""
    e = .003
    uv = ((index / 3 + e, 0), ((index + 1) / 3 - e, 0), ((index + 1) / 3 - e, 1), (index / 3 + e, 1))
    pole = tk.box((width + .8, .2, .2), (0, -.1, -.1), "dark")
    return [tk.panel(width, height, "flags", uv).moved(tk.matrix((0, -height, -.15))), pole]


def window_bay(width, height, opening_, spring, sky_, depth=5.0, picture="skies", upside_down=False):
    """A part of the great arcades: an arch with a sky of its own behind it."""
    parts = [arch_wall(width, height, opening_, spring, depth, segments=16, step=6, back=False, sides=False)]
    high = spring + opening_ / 2
    uv = np.array(((0, 0), (1, 0), (1, 1), (0, 1)), float) if picture != "skies" else np.array(cell(sky_, 4))
    if upside_down:
        uv = uv[[2, 3, 0, 1]]
    parts.append(tk.panel(opening_, high, picture, uv, (6, 12)).moved(tk.matrix((0, 0, depth / 2 - .3))))
    parts.append(arch_band(opening_, spring, 1.4, .8, segments=16).moved(tk.matrix((0, 0, -depth / 2))))
    for y, h, out in ((height - 1.2, 1.2, 1.4), (height - 9.0, .8, .8), (0, 2.0, 1.0)):
        for x0, x1 in (((-width / 2, -opening_ / 2 - .2), (opening_ / 2 + .2, width / 2)) if y == 0 else ((-width / 2, width / 2),)):
            parts.append(tk.box((x1 - x0, h, out), ((x0 + x1) / 2, y, -depth / 2 - out / 2), "plain", 4, "tdb", max_edge=8))
    for k in range(max(1, round(width / 32))):       # the tiling again, as a band of colours
        w = width / max(1, round(width / 32))
        parts.append(tk.panel(w, 4.6, "frieze", ((k * .9, 0), (k * .9 + w / 32, 0), (k * .9 + w / 32, 1), (k * .9, 1)), (5, 1)).moved(
            tk.matrix(((k + .5) * w - width / 2, height - 14.4, -depth / 2 - .08))))
    parts.append(tk.box((width, .7, .7), (0, height - 15.1, -depth / 2 - .3), "plain", 4, "tdb", max_edge=8))
    n = max(2, round(width / 5))        # small windows below the roof
    for k in range(n):
        parts += [m.moved(tk.matrix(((k + .5) * width / n - width / 2, height - 7.4, -depth / 2)))
                  for m in opening((3, 4, 3, 7)[k % 4], 2.4, 5.0, .35)]
    parts.append(railing([(-width / 2, height, -depth / 2 - .8), (width / 2, height, -depth / 2 - .8)], 2.0))
    return parts


def near_zero(mesh):
    """Moves picture coordinates by whole pictures, since large ones are stored
    imprecisely."""
    p, n, uv, tri, c = mesh.data
    far = np.abs(uv[tri]).max((1, 2)) > 8
    if not far.any():
        return mesh
    i = tri[far].ravel()
    t = uv[i].reshape(-1, 3, 2)
    t = (t - np.round(t.mean(1, keepdims=True))).reshape(-1, 2)
    return tk.Mesh(mesh.material).add(p, n, uv, tri[~far], c).add(
        p[i], n[i], t, np.arange(len(i)).reshape(-1, 3), c[i])


def place_all(parts, matrix):
    return [m.moved(matrix) for m in parts]
