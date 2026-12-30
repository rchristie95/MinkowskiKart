"""The scenery of the track "Double Slit": a dark optics laboratory at a scale of
about 400 to 1. The road stands on an optical table, 1 cm there is 4 m here.
Used by generate_double_slit.py, which has the road and the experiment.

The large models are from Meshy AI. Their GLB files (MODELS) are not in the
repository; without them, the meshes that are already in the track folder stay.
"""

from __future__ import annotations

import math
import os
from pathlib import Path

import numpy as np

import trackkit as tk

MODELS = Path(os.environ.get("DOUBLE_SLIT_MODELS", "C:/Users/robso/mk-tracks/meshy/slit"))
MESHY = ("detector", "duck", "goggles", "lamp", "microscope", "mirror", "oscilloscope")
TABLE = 330.0           # half its size
BEAM = 12.5             # height of the laser beam
SOUTH, EAST = -100.0, 232.0     # z of its first part, x of the second one
LENS = 137.0            # x of the lens in front of the fork
SCREEN, SCREEN_LOW, SCREEN_HIGH, SCREEN_HALF = -127.0, 17.0, 55.0, 44.0

GREEN = np.array([.3, 1., .45])
# Things without a picture of their own, see Scenery.merge
PLAIN = {"anodized": (.19, .205, .24), "steel": (.62, .65, .70), "cream": (.84, .83, .79), "rubber": (.05, .05, .06),
         "cable": (.9, .9, .9), "book0": (.10, .22, .36), "book1": (.42, .10, .10), "book2": (.08, .30, .22),
         "wood": (.78, .6, .38), "paint": (.95, .68, .08), "eraser": (.85, .35, .38), "mug_plain": (.13, .32, .52)}
CYAN, ORANGE = np.array([.2, .8, 1.]), np.array([1., .5, .12])      # left and right slit


def rainbow(t):
    """From red (0) to violet (1)."""
    k = [0, .17, .33, .5, .67, .83, 1]
    c = np.array([(1, .1, .08), (1, .5, .05), (1, .92, .1), (.15, 1, .25), (.1, .85, 1),
                  (.2, .3, 1), (.65, .2, 1)])
    t = np.clip(t, 0, 1)
    return np.stack([np.interp(t, k, c[:, i]) for i in range(3)], -1)


def colored(mesh, color):
    """color: from points [n, 3] to colours [n, 3]."""
    p, n, uv, tri, c = mesh.data
    return tk.Mesh(mesh.material).add(p, n, uv, tri, c * color(p))


# --------------------------------------------------------------------------- #
# Pictures
# --------------------------------------------------------------------------- #
def table_picture(size=1024):
    """40 m of the table, with 4 x 4 threaded holes."""
    u, v = tk.grid(size)
    x, y = (u * 4) % 1 - .5, (v * 4) % 1 - .5
    r = np.hypot(x, y) * 10
    streaks = tk.gaussian(np.random.default_rng(3).random((size, size)).T, 14, True).T
    streaks = (streaks - .5) * 5 + .5
    base = tk.blend((.17, .19, .235), (.255, .28, .33), .6 * tk.noise(size, 4) + .4 * np.clip(streaks, 0, 1))
    hole = tk.smoothstep((1.3 - r) / .12)
    rim = tk.smoothstep((1.75 - r) / .1) * (1 - hole)
    picture = tk.blend(tk.blend(base, (.42, .46, .52), rim), (.012, .014, .018), hole)
    height = 1 - hole - .5 * tk.smoothstep((1.75 - r) / .45) * (1 - hole)
    return picture, .55 * (1 - hole) + .15 * rim, .15 * (1 - hole), tk.normal_map(height, 5)


def road_picture(size=512):
    u, v = tk.grid(size)
    n = tk.noise(size, 16)
    c = tk.blend((.29, .305, .34), (.355, .37, .405), n)
    line = np.abs(np.abs(u - .5) - .462) < .008
    dash = (np.abs(u - .5) < .010) & (v % .5 < .25)
    c[line] = (.8, .84, .86)
    c[dash] = (.45, 1., .6)
    seam = np.abs(v % 1 - .02) < .004
    c[seam] *= .55
    return c, .35 + .15 * n, .28 * dash + .1 * line


def striped(a, b, size=128):
    u, v = tk.grid(size)
    return np.where((((u + v) * 4) % 1 < .5)[..., None], a, b)


def screen_picture(brightness, half, width=1024, height=256):
    """The pattern as it falls on the screen, wide stripes with soft ends."""
    u, v = tk.grid(width, height)
    z = half * (2 * u - 1)
    b = brightness(z) * (.12 + .88 * np.exp(-(z / (half * .62)) ** 2))
    soft = np.exp(-np.abs((v - .5) / .43) ** 5)
    glow = np.clip(b * soft, 0, 1)
    c = tk.blend((.02, .05, .045), GREEN * [.9, 1, .9], glow)
    return np.clip(c + (glow ** 4)[..., None] * [.55, .1, .4], 0, 1)


def notebook_picture(width=1024, height=704):
    """Two pages about the experiment, drawn by hand."""
    from PIL import Image, ImageDraw
    k, rng = 2, np.random.default_rng(5)
    image = Image.new("RGB", (width * k, height * k), (238, 232, 214))
    d = ImageDraw.Draw(image)
    W, H = width * k, height * k
    for i in range(0, W, 32 * k):
        d.line([(i, 0), (i, H)], (205, 213, 218), k)
    for i in range(0, H, 32 * k):
        d.line([(0, i), (W, i)], (205, 213, 218), k)

    def pen(points, color=(32, 48, 120), w=5):
        q = [(x * k + rng.normal(0, .8 * k), y * k + rng.normal(0, .8 * k)) for x, y in points]
        d.line(q, color, w * k, joint="curve")

    red = (190, 40, 40)
    pen([(40, 210), (180, 210)], (20, 150, 60), 9)                      # source and wall
    for a, b in ((60, 135), (165, 255), (285, 360)):
        pen([(200, a), (200, b)], (40, 40, 45), 14)
    for y in (150, 270):                                                # waves
        for r in range(28, 230, 27):
            a = np.linspace(-1.1, 1.1, 22)
            pen(np.stack([205 + r * np.cos(a), y + r * np.sin(a)], 1), w=3)
    y = np.linspace(60, 360, 90)
    b = np.cos((y - 210) / 19) ** 2 * np.exp(-((y - 210) / 95) ** 2)
    pen([(440, 50), (440, 370)], (40, 40, 45), 6)
    pen(np.stack([446 + 55 * b, y], 1), red, 5)
    pen([(560, 640), (560, 420), (560, 640), (980, 640)], (40, 40, 45), 5)      # diagram
    x = np.linspace(570, 970, 120)
    pen(np.stack([x, 632 - 190 * np.cos((x - 770) / 26) ** 2 * np.exp(-((x - 770) / 110) ** 2)], 1), red, 5)
    out = np.asarray(image.resize((width, height), Image.LANCZOS), float) / 255
    ink = (.13, .18, .46)

    def write(text, x, y, w, h, color=ink):
        mask = tk.text_mask(text, w, h, align="left", bold=.02)
        out[y:y + h, x:x + w] = tk.blend(out[y:y + h, x:x + w], color, mask)

    write("one kart,\ntwo ways", 40, 400, 430, 130)
    write("ψ = ψ1 + ψ2", 40, 550, 430, 80, (.7, .15, .15))
    write("Δx = λ L / d", 560, 50, 400, 80)
    write("λ = 5.2 m   d = 48 m", 560, 140, 420, 60)
    write("Which slit?\nDon't ask!", 560, 230, 380, 130, (.7, .15, .15))
    u, _ = tk.grid(width, height)
    return out * (1 - .35 * np.exp(-np.abs(u - .5) * 26))[..., None]


def scope_picture(size=512):
    """The screen of the oscilloscope."""
    u, v = tk.grid(size, size * 3 // 4)
    c = tk.blend((.01, .05, .04), (.02, .12, .09), 1 - np.hypot(u - .5, v - .5))
    lines = (np.abs((u * 10 + .5) % 1 - .5) < .02) | (np.abs((v * 8 + .5) % 1 - .5) < .025)
    c[lines] = (.06, .26, .2)
    y = .8 - .6 * np.cos((u - .5) * 26) ** 2 * np.exp(-((u - .5) / .26) ** 2)
    slope = np.abs(np.gradient(y, axis=1)) * u.shape[1]
    far = np.abs(v - y) / np.sqrt(1 + slope ** 2)
    c = tk.blend(c, (.2, .75, .4), np.exp(-(far / .03) ** 2) * .6)
    c = tk.blend(c, (.75, 1., .8), np.exp(-(far / .010) ** 2))
    mark = tk.text_mask("CH1  5 kart/div", size, 42, align="left")
    c[-42:] = tk.blend(c[-42:], (.5, 1, .7), mark)
    return c


def room(d):
    """The dark laboratory around the table, out of focus as in a macro photo."""
    eye, low, high = np.array([0, 5., 0]), np.array([-1500., -330, -1300]), np.array([1500., 1150, 1300])
    with np.errstate(divide="ignore"):
        t = np.where(d > 0, (high - eye) / d, (low - eye) / d)
    t = np.where(np.abs(d) < 1e-6, 1e9, t)
    side = t.argmin(-1)
    p = eye + d * t.min(-1)[..., None]
    x, y, z = p[..., 0], p[..., 1], p[..., 2]
    soft = lambda v, a, b, w: tk.smoothstep((v - a) / w + .5) * tk.smoothstep((b - v) / w + .5)
    c = np.zeros(d.shape)
    up = np.clip((y + 330) / 1480, 0, 1)
    wall = tk.blend((.055, .075, .105), (.03, .04, .062), up)
    # Shelves with bottles and boxes on the north wall, instruments on the south one
    along, rng = np.where(side == 0, z, x), np.random.default_rng(11)
    north = (side == 2) & (d[..., 2] > 0)
    south = (side == 2) & (d[..., 2] < 0)
    east = (side == 0) & (d[..., 0] > 0)
    west = (side == 0) & (d[..., 0] < 0)
    # as sums of (along the wall) x (height), so it is quick
    gu, gv = np.arange(-1500, 1500, 3.0), np.arange(-330, 1150, 3.0)
    picture = np.zeros((len(gv), len(gu), 3))
    for base in (40, 260, 480):
        for a in np.arange(-1250, 1250, 74):
            w, h = rng.uniform(24, 62), rng.uniform(60, 165)
            hue = np.array([(.10, .2, .26), (.24, .16, .08), (.09, .22, .16), (.2, .21, .23),
                            (.23, .1, .08), (.12, .13, .24)][rng.integers(6)]) * rng.uniform(.5, 1.1)
            picture += (soft(gv, base, base + h, 16)[:, None] * soft(gu, a, a + w, 16))[..., None] * hue
        picture += (soft(gv, base - 22, base - 2, 14)[:, None] * soft(gu, -1300, 1300, 30))[..., None] * [.12, .13, .15]
    shelves = picture[np.clip((y + 330) / 3, 0, len(gv) - 1).astype(int),
                      np.clip((along + 1500) / 3, 0, len(gu) - 1).astype(int)]
    c += np.where((side != 1)[..., None], wall, 0)
    c += np.where(north[..., None], shelves, 0) + np.where(south[..., None], shelves * .45, 0)
    # A window with the blue of the night
    pane = soft(z, -760, -60, 26) * soft(y, 130, 800, 26) + soft(z, 60, 760, 26) * soft(y, 130, 800, 26)
    blinds = .55 + .45 * np.cos(y / 46 * 2 * math.pi)
    c += np.where(east[..., None], (pane * (.45 + .55 * blinds))[..., None] * [.09, .19, .36], 0)
    # The door, light comes through its gap
    gap = soft(z, -640, -200, 12) * soft(y, -330, 620, 12) - soft(z, -615, -225, 14) * soft(y, -330, 595, 14)
    c += np.where(west[..., None], np.clip(gap, 0, 1)[..., None] * [.55, .38, .2], 0)
    c += np.where(west[..., None], (soft(z, -540, -300, 14) * soft(y, 670, 750, 14))[..., None] * [1., .1, .07], 0)
    c += np.where((west & (z > -100))[..., None], shelves * .5, 0)
    # Ceiling with two lamps
    lamps = sum(soft(x, a - 260, a + 260, 60) * soft(z, -90, 90, 60) for a in (-550, 550))
    ceiling = np.array([.03, .036, .05]) + lamps[..., None] * [.62, .74, .85]
    c = np.where((side == 1)[..., None], np.where((d[..., 1] > 0)[..., None], ceiling, [.02, .022, .028]), c)
    # Lamps of the instruments, as round spots
    rng = np.random.default_rng(23)
    colors = [(.25, 1, .45), (1, .22, .15), (.25, .6, 1), (1, .72, .25), (.9, .95, 1)]
    for _ in range(190):
        h, e = rng.uniform(0, 2 * math.pi), abs(rng.normal(0, 9)) + 1.0
        r, e = math.radians(rng.uniform(.35, 1.5)), math.radians(e)
        q = np.array([math.sin(h) * math.cos(e), math.sin(e), math.cos(h) * math.cos(e)])
        color = np.array(colors[rng.integers(5)]) * rng.uniform(.10, .5)
        if (d[::12, ::12] @ q).max() < .99:         # it is on another side
            continue
        near = d @ q
        at = near > math.cos(r)
        far = np.arccos(np.clip(near[at], -1, 1))
        spot = tk.smoothstep((r - far) / (.22 * r)) * (.65 + .35 * tk.smoothstep((far - .55 * r) / (.4 * r)))
        c[at] += spot[..., None] * color
    grey = c.mean(-1, keepdims=True)
    return np.clip(grey + (c - grey) * .8, 0, 1) ** .72         # else it is nearly black in the game


# --------------------------------------------------------------------------- #
# Shapes
# --------------------------------------------------------------------------- #
def light_beam(a, b, r0, r1, material, color, planes=3, step=4.0):
    """A beam of light between two points: crossed planes, bright in the middle."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    m, r = tk.Mesh(material), tk.basis(b - a, (0, 1, 0) if abs(tk.unit(b - a)[1]) < .9 else (1, 0, 0))
    n = max(1, int(np.linalg.norm(b - a) / step))
    for k in range(planes):
        w = math.pi * (k + .5) / planes
        s = r @ np.array([math.cos(w), math.sin(w), 0])
        m.quad(b - s * r1, b + s * r1, a + s * r0, a - s * r0, cuts=(1, n), color=color)
    return m


def standing(m, position, h=0.0, scale=1.0):
    return m.moved(tk.turned(position, h, scale))


def lying(radius, profile, material, position, axis, segments=48):
    """A lathe around a level axis, e.g. a lens or a tube."""
    up = (0, 1, 0)
    return tk.lathe(profile, material, segments).moved(tk.matrix(position, up, axis))


def screw(height=2.4):
    """A socket head screw, 4 m wide."""
    m = tk.lathe([(2, 0), (2, height - .25), (1.8, height), (1.05, height), (1.0, height - 1.1), (0, height - 1.1)],
                 "steel", 10)
    return m


class Scenery:
    def __init__(self, t, slit, trunk, sides, lap):
        self.t, self.g = t, slit
        self.trunk, self.sides, self.lap = trunk, sides, lap
        self.rng = np.random.default_rng(7)
        self.views = []         # what the driver should see: middle, half its width, metres before it

    def free(self, x, z, r):
        """If a circle on the table is clear of the road and of the hall."""
        g = self.g
        if g.MERGE < x < 60 and abs(z - g.AXIS) < g.HALL + r + 2:
            return False
        for way in (self.trunk, *self.sides):
            far = np.hypot(way.p[:, 0] - x, way.p[:, 2] - z) - way.half
            if far.min() < r + 1.5:
                return False
        return abs(x) < TABLE - r and abs(z) < TABLE - r

    def view(self, x, z, wide, before=85.0):
        """Nothing small may stand between this and the road before it."""
        self.views.append((np.array([x, z], float), wide / 2, before))

    def hides(self, x, z, r):
        """If a post with this radius hides a sign or a landmark from the driver."""
        q = np.array([x, z])
        for sign, half, before in self.views:
            s = float(self.lap.nearest([(sign[0], 0, sign[1])])[0][0])
            for b in np.arange(8, before, 4.0):
                eye = self.lap.at((s - b) % self.lap.length)[[0, 2]]
                d = sign - eye
                k = float((q - eye) @ d / (d @ d))
                if 0 < k < 1.05 and abs((q - eye) @ [-d[1], d[0]]) / np.hypot(*d) < half * k + r:
                    return True
        return False

    # ---- materials ----
    def materials(self):
        t, g = self.t, self.g
        picture, smooth, metal, normal = table_picture()
        t.material("table", picture, smooth=smooth, metal=metal, normal=normal, jpeg=False)
        c, smooth, glow = road_picture()
        t.material("road", c, smooth=smooth, glow=glow)
        for name, color in PLAIN.items():
            t.material(name, color)
        size = 512
        streaks = tk.gaussian(np.random.default_rng(9).random((size, size)).T, 20, True).T
        streaks = np.clip((streaks - .5) * 7 + .5, 0, 1)
        t.material("brass", tk.blend((.60, .47, .25), (.82, .68, .40), .8 * streaks + .2 * tk.noise(size, 4)),
                   smooth=.55, metal=.2, glow=.05)
        t.material("led", (1., 1., 1.), "glow")
        t.material("hazard", striped((.98, .75, .08), (.05, .05, .06)), "glow")
        u, v = tk.grid(64)
        across = np.exp(-((u - .5) / .16) ** 2)
        t.material("beam", tk.blend((0, 0, 0), (1, 1, 1), across * tk.smoothstep(np.minimum(u, 1 - u) * 6)),
                   "add", double=True, clamp=True)
        t.material("sheet", tk.blend((0, 0, 0), (1, 1, 1), tk.smoothstep(np.minimum(v, 1 - v) * 3) ** 2),
                   "add", double=True, clamp=True)
        u, v = tk.grid(256)
        r = np.hypot(u - .5, v - .5) * 2
        spot = np.exp(-(r / .42) ** 2) * tk.smoothstep((1 - r) * 4)
        t.material("spot", tk.blend((0, 0, 0), (1, 1, 1), spot), "add", clamp=True)
        glass = np.dstack([tk.blend((.45, .8, .85), (.85, 1., 1.), r), .07 + .4 * tk.smoothstep((r - .8) / .2) +
                           .13 * np.exp(-((u + v - .72) / .06) ** 2)])
        t.material("lens", glass, "blend", double=True, clamp=True)
        shine = np.exp(-((u * 1. + v * .4 - .5) / .1) ** 2)
        t.material("prism", np.dstack([tk.blend((.6, .85, .95), (1, 1, 1), shine), .22 + .4 * shine]),
                   "blend", double=True)
        chevron = (u + np.abs(v - .5)) * 3 % 1 < .5
        t.material("chevron", tk.blend((.06, .05, .03), (1., .72, .08), chevron), "glow")
        t.material("chequer", np.where(((u * 8).astype(int) + (v * 2).astype(int))[..., None] % 2,
                                       (.95, .95, .95), (.03, .03, .03)), "glow")

    def sign(self, name, text, width, height, color, back, kind="glow", pixels=512, **more):
        picture = tk.text_picture(text, pixels, int(pixels * height / width), color, back, **more)
        self.t.material(name, picture, kind)
        return tk.panel(width, height, name)

    # ---- the road ----
    def led_color(self, p):
        """The colour of the light strips tells where on the lap you are: white, then
        cyan or orange for the two ways, green in the hall, and after it the rainbow."""
        g = self.g
        x, z = p[:, 0], p[:, 2]
        s, _, _ = self.lap.nearest(p)
        out = np.tile([.5, .66, .74], (len(p), 1))
        way = tk.smoothstep((g.FORK + 10 - x) / 12)[:, None] * (z > 55)[:, None]
        out = out + (np.where((z < g.AXIS)[:, None], CYAN, ORANGE) - out) * way
        hall = tk.smoothstep((g.WALL + 6 - x) / 6)[:, None] * (z > 55)[:, None]
        out = out + (GREEN - out) * hall
        s0, s1 = (float(self.lap.nearest([q])[0][0]) for q in ((-150, g.HEIGHT, 86), (-40, 0, -88)))
        after = ((s > s0 - 8) & (s < s1 + 8))[:, None]
        return np.where(after, rainbow((s - s0) / (s1 - s0)) * .85, out)

    def rails(self, way, side, mask):
        body = tk.wall_profile(side, .92, foot=.6)
        cap = [(1, -.06, .92), (1, -.06, 1.02), (1, .46, 1.02), (1, .46, .92)]
        strip = [(1, -.03, .56), (1, -.03, .71)]
        if side < 0:
            cap, strip = ([(-1, -x, y) for _, x, y in q[::-1]] for q in (cap, strip))
        self.t.add(tk.sweep(way, body, "anodized", u=4, v=4, mask=mask, caps=True),
                   tk.sweep(way, cap, "steel", u=4, v=4, mask=mask, caps=True),
                   colored(tk.sweep(way, strip, "led", v=4, mask=mask), self.led_color))

    def supports(self):
        """Optical posts below the road, and feet where it is low."""
        t, ground = self.t, self.g.GROUND
        for way in (self.trunk, *self.sides):
            for s in np.arange(12, way.length - 6, 24.0):
                p, wide = way.at(s), way.half[way.index(s)]
                height = p[1] - .6 - ground
                if height < 2:
                    t.add(tk.box((2 * wide - 1, height, 3), (0, ground - p[1], 0), "anodized", faces="lrfb")
                          .moved(way.matrix(s)))
                    continue
                for k in ((0,) if wide < 8 else (-.8, 0, .8)):
                    q = way.at(s, k * wide)
                    q[1] = ground
                    t.add(standing(tk.cylinder(.9, height, "steel", 12), q),
                          standing(tk.cylinder(1.5, min(height, 2.6), "anodized", 12), q),
                          tk.box((6, .5, 6), q, "anodized"))

    def corners(self):
        """Arrow boards on the outside of the bends."""
        w = self.trunk
        h = np.unwrap(np.arctan2(w.t[:, 0], w.t[:, 2]))
        k = tk.gaussian(np.gradient(h) / w.spacing, 5, False)
        for s in np.arange(10, w.length - 10, 11.0):
            i = w.index(s)
            if abs(k[i]) < 1 / 95 or w.half[i] > 6:
                continue
            side = -np.sign(k[i])               # turning right: boards at the left
            uv = ((0, 0), (1, 0), (1, 1), (0, 1)) if k[i] < 0 else ((1, 0), (0, 0), (0, 1), (1, 1))
            m = w.matrix(s, side * (w.half[i] + 1.3), 1.25)
            self.t.add(tk.panel(2.6, 1.3, "chevron", uv, cuts=(1, 1)).moved(m),
                       tk.box((2.8, 1.5, .12), (0, -.1, .1), "anodized", faces="lrtdf").moved(m),
                       tk.box((.2, 1.9, .2), (0, -1.9, .1), "steel", faces="lrfb").moved(m))

    # ---- the experiment ----
    def laser(self):
        t, x0, x1 = self.t, -205.0, -66.0
        n, mid = x1 - x0, (x0 + x1) / 2
        t.add(tk.box((n, 21, 20), (mid, 2, SOUTH), "cream", tile=8, max_edge=10),
              tk.box((n + .6, 3, 20.6), (mid, 5, SOUTH), "anodized", max_edge=10),
              tk.box((5, 23, 22), (x1, 1, SOUTH), "anodized"), tk.box((5, 23, 22), (x0, 1, SOUTH), "anodized"))
        t.add(tk.copies(tk.box((1.0, 1.6, 17), (0, 23, 0), "anodized", faces="lrfbt"),
                        [tk.turned((x, 0, SOUTH)) for x in np.arange(x0 + 12, x0 + 62, 3.0)]))
        for x in (x0 + 14, mid, x1 - 14):
            t.add(tk.box((9, 3.5, 25), (x, -1.5, SOUTH), "steel"))
        axis = (1, 0, 0)
        t.add(lying(0, [(6, 0), (6, 4), (3.2, 4), (2.4, 2)], "brass", (x1 + 2.4, BEAM, SOUTH), axis, 32),
              lying(0, [(3.4, 4.05), (1.0, 4.05)], "led", (x1 + 2.4, BEAM, SOUTH), axis, 24).tinted(GREEN))
        label = self.sign("s_laser", "CLASS 4 LASER   532 nm", 62, 7, (.98, .95, .85), (.62, .06, .05), pixels=1024)
        t.add(label.moved(tk.matrix((mid + 14, 13.5, SOUTH + 10.35), (0, 0, -1))))
        joke = self.sign("s_eye", "DO NOT LOOK INTO BEAM\nWITH REMAINING EYE", 26, 8.5, (.05, .05, .05), (1., .8, .1))
        t.add(joke.moved(tk.matrix((x1 - 19, 13, SOUTH + 10.4), (0, 0, -1))))
        t.add(tk.box((3, 1.2, .6), (x1 - 40, 9, SOUTH + 10.4), "led").tinted((1., .15, .1)))

    def beams(self):
        """From the laser over two mirrors to the lens, and as a cone to the wall."""
        t, g = self.t, self.g
        way = [(-62, BEAM, SOUTH), (EAST, BEAM, SOUTH), (EAST, BEAM, g.AXIS), (LENS, BEAM, g.AXIS)]
        for a, b in zip(way, way[1:]):
            t.add(light_beam(a, b, 1.9, 1.9, "beam", GREEN * .75),
                  light_beam(a, b, .55, .55, "beam", (1, 1, 1)))
        wall = g.WALL + g.THICK
        t.add(light_beam(way[-1], (wall, BEAM, g.AXIS), 1.5, 33, "beam", GREEN * .10, planes=5))
        t.add(tk.panel(74, 74, "spot", cuts=(14, 14)).tinted(GREEN * .75)
              .moved(tk.matrix((wall + .15, BEAM - 37, g.AXIS), (-1, 0, 0))))
        for x, z, h in ((EAST, SOUTH, -45), (EAST, g.AXIS, -135)):
            t.place(self.prop("mirror", 27, "x", 3200), (x, BEAM - 13.6, z), (0, h, 0))
            f = np.array([math.sin(math.radians(h)), 0, math.cos(math.radians(h))])
            t.add(tk.panel(15, 15, "spot", cuts=(3, 3)).tinted(GREEN)
                  .moved(tk.matrix(np.array([x, BEAM - 7.5, z]) + f * 3.4, -f)))
        # Irises that the beam runs through on the start straight
        ring = tk.torus(3.0, .55, "anodized", 28, 8)
        for x in (-45, 95, 125, 155):        # none hides the name on the ring
            m = tk.turned((x, BEAM, SOUTH), 90)
            t.add(ring.moved(m), tk.torus(2.35, .16, "led", 24, 6).tinted(GREEN).moved(m))
            z = SOUTH - 9.5
            t.add(standing(tk.cylinder(.55, BEAM + 2, "steel", 10), (x, g.GROUND, z)),
                  tk.box((3.6, .5, 5), (x, g.GROUND, z), "anodized"),
                  tk.box((.6, .6, 7), (x, BEAM - .3, SOUTH - 6.4), "steel"),
                  tk.box((1.6, 1.8, 1.6), (x, BEAM - .9, z), "anodized"))

    def lens(self):
        """The lens in front of the fork, the road goes through its middle."""
        t, g = self.t, self.g
        r, c, axis = 14.5, (LENS, BEAM, g.AXIS), (1, 0, 0)
        shell = lambda a: [(r * math.sin(x), a * (math.cos(x) - math.cos(1.2))) for x in np.linspace(1.2, 0, 7)]
        for a in (4.0, -4.0):
            q = np.array(shell(a)) * [1 / math.sin(1.2), 1]
            m = tk.Mesh("lens")
            p, n, uv, tri, col = tk.lathe(q if a > 0 else q[::-1], "lens", 40).data
            uv = p[:, [0, 2]] / (2 * r) + .5
            t.add(m.add(p, n, uv, tri, col).moved(tk.matrix(c, (0, 1, 0), axis)))
        t.add(lying(0, [(r - .3, -2.4), (r + 1.8, -2.4), (r + 1.8, 2.4), (r - .3, 2.4), (r - .3, -2.4)],
                    "anodized", c, axis, 56),
              lying(0, [(r - .35, 2.45), (r + .5, 2.45)][::-1], "brass", c, axis, 56),
              lying(0, [(r + .55, 2.5), (r + .95, 2.5)][::-1], "led", c, axis, 56).tinted(GREEN * .8))
        t.light((LENS - 9, g.HEIGHT + 7, g.AXIS), (190, 255, 210), 30, 3.0)     # in its shadow
        t.add(tk.box((8, 4, 26), (LENS, g.GROUND - 1.5, g.AXIS), "anodized"))
        for side in (-1, 1):
            t.add(standing(tk.cylinder(1.0, BEAM + 1, "steel", 12), (LENS, g.GROUND, g.AXIS + side * (r + 3.2))),
                  tk.box((7, .6, 7), (LENS, g.GROUND, g.AXIS + side * (r + 3.2)), "anodized"),
                  tk.box((2.2, 2.6, 4), (LENS, BEAM - 1.3, g.AXIS + side * (r + 2.2)), "anodized"))

    def wall(self):
        """The brass plate with the two slits, 1.2 cm of the real thing."""
        t, g = self.t, self.g
        x, d, top, mouth, end = g.WALL + g.THICK / 2, g.THICK, 42.0, g.HEIGHT + 22, 62.0
        gap, low = g.GAP, g.GROUND
        spans = ((g.SLIT + gap, end), (gap - g.SLIT, g.SLIT - gap), (-end, -g.SLIT - gap))
        for a, b in spans:
            m = tk.box((d, mouth - low, b - a), (x, low, g.AXIS + (a + b) / 2), "brass", tile=14, max_edge=6)
            t.add(m)
            t.collide(m.using("wall"))
        beam = tk.box((d, top - mouth, 2 * end), (x, mouth, g.AXIS), "brass", tile=14, max_edge=6)
        t.add(beam)
        t.collide(beam.using("wall"))
        for side in (-1, 1):                        # below the road in the slits
            t.add(tk.box((d, g.HEIGHT - .7 - low, 2 * gap), (x, low, g.AXIS + side * g.SLIT), "anodized", faces="lr"))
        for z in (-end - 1, end + 1):               # the holder
            t.add(tk.box((d + 4, top - low + 3, 3.4), (x, low, g.AXIS + z), "anodized", max_edge=8),
                  tk.box((d + 16, 1.4, 10), (x, low, g.AXIS + z), "steel"))
        t.add(tk.box((d + 4, 3.4, 2 * end + 5.4), (x, top, g.AXIS), "anodized", max_edge=8))
        for z in (-end + 5, end - 5):
            for y in (top - 5, 6):
                t.add(tk.lathe([(2.4, 0), (2.4, 1.0), (2.0, 1.3), (1.1, 1.3), (1.0, .5), (0, .5)], "steel", 16)
                      .moved(tk.matrix((x + d / 2, y, g.AXIS + z), (0, 1, 0), (1, 0, 0))))
        for side, color in ((-1, CYAN), (1, ORANGE)):
            z = g.AXIS + side * g.SLIT
            for k in (-1, 1):                       # glowing edges
                t.add(tk.box((.5, mouth - g.HEIGHT + 1, .5), (x + d / 2, g.HEIGHT - 1, z + k * (gap + .1)), "led")
                      .tinted(color),
                      tk.box((.5, mouth - g.HEIGHT + 1, .5), (x - d / 2, g.HEIGHT - 1, z + k * (gap + .1)), "led")
                      .tinted(GREEN))
            t.add(tk.box((.5, .5, 2 * gap + .7), (x + d / 2, mouth - .2, z), "led").tinted(color))
            # The light in the slit
            for q in (x - 2, x + 2):
                t.add(tk.Mesh("sheet").quad((q, mouth, z + gap), (q, mouth, z - gap), (q, g.HEIGHT - 3, z - gap),
                                            (q, g.HEIGHT - 3, z + gap), cuts=(4, 8), color=GREEN * .16))
            t.light((x + 6, g.HEIGHT + 7, z), color * 255, 26, 2.0)
            t.light((x - 14, g.HEIGHT + 7, z), (150, 255, 180), 40, 4.0)      # in the shadow of the wall
        face = tk.matrix((x + d / 2 + .3, 0, g.AXIS), (-1, 0, 0))
        ask = self.sign("s_which", "WHICH SLIT?", 30, 6, (1., .95, .85), (.03, .03, .035), font="title", glow=.6)
        both = self.sign("s_both", "BOTH.", 15, 5, (.4, 1., .55), (.03, .03, .035), font="title", glow=.8)
        t.add(ask.moved(face @ tk.turned((0, 22.5, 0))), both.moved(face @ tk.turned((0, 15.8, 0))))
        size = self.sign("s_size", "d = 48 m      λ = 5.2 m", 40, 4.4, (.2, .13, .04), (.66, .5, .24))
        t.add(size.moved(face @ tk.turned((0, 32.5, 0))))
        for side, color in ((-1, CYAN), (1, ORANGE)):       # arrows to the slits
            arrow = tk.extrude([(-2.4, -1), (.4, -1), (.4, -2.4), (3.2, 0), (.4, 2.4), (.4, 1), (-2.4, 1)], .3, "led")
            if side > 0:                                    # driving to -x, right is +z
                m = face @ tk.turned((12.5, 18.3, 0))
            else:
                m = face @ tk.matrix((-12.5, 18.3, 0), (0, 0, -1))
            t.add(arrow.two_sided().tinted(color).moved(m))

    def fork(self):
        """Where the ways part."""
        t, g = self.t, self.g
        left, right = self.sides
        i = int(np.flatnonzero(left.clear_of([right], left.half))[0])
        c = (left.p[i, 0] - 2.6, g.HEIGHT, g.AXIS)
        t.add(standing(tk.lathe([(1.0, 0), (1.0, 2.4), (0, 2.4)], "hazard", 20, 2, 1), c))
        t.collide(standing(tk.cylinder(1.0, 2.4, "wall", 20), c))
        t.add(tk.box((1.0, .5, 1.0), (c[0], c[1] + 2.4, c[2]), "led").tinted((1, 1, 1)))

    def hall(self):
        """Sheets of light above the bright fringes, and the screen at the end."""
        t, g = self.t, self.g
        for k in range(-5, 6):
            x = np.linspace(g.WALL - 6, SCREEN + 1, 46)
            z = g.place_of(k, x)
            ok = np.abs(z - g.AXIS) < SCREEN_HALF - 2
            fade = math.exp(-(k / 3.6) ** 2)
            m = tk.Mesh("sheet")
            for i in range(len(x) - 1):
                if not ok[i] or not ok[i + 1]:
                    continue
                up = [18 + 34 * tk.smoothstep((g.WALL - q) / 150) for q in x[i:i + 2]]
                m.quad((x[i], up[0], z[i]), (x[i + 1], up[1], z[i + 1]), (x[i + 1], 14.5, z[i + 1]),
                       (x[i], 13.5, z[i]), cuts=(1, 3), color=GREEN * (.05 + .15 * fade) *
                       float(tk.smoothstep((g.WALL + 2 - x[i]) / 30)))
            t.add(m)
        pattern = lambda z: g.brightness(np.full(z.shape, SCREEN), z + g.AXIS)
        t.material("pattern", screen_picture(pattern, SCREEN_HALF), "glow")
        high = SCREEN_HIGH - SCREEN_LOW
        m = tk.matrix((SCREEN + .1, SCREEN_LOW, g.AXIS), (-1, 0, 0))
        t.add(tk.panel(2 * SCREEN_HALF, high, "pattern", cuts=(28, 12)).moved(m))
        t.add(tk.box((1.6, high + 3, 2 * SCREEN_HALF + 3), (SCREEN - 1, SCREEN_LOW - 1.5, g.AXIS), "cream", max_edge=8))
        # Single photons, their picture moves up along the stripes
        size = 512
        u, v = tk.grid(size, size // 2)
        chance = pattern(SCREEN_HALF * (2 * u - 1)) * np.exp(-((2 * u - 1) / .7) ** 2)
        dots = (np.random.default_rng(4).random(u.shape) < .02 * chance).astype(float)
        dots = np.clip(tk.gaussian(tk.gaussian(dots, .7, True).T, .7, True).T * 3.2, 0, 1)
        t.material("photons", tk.blend((0, 0, 0), (.8, 1, .85), dots), "add")
        t.moving_picture(tk.panel(2 * SCREEN_HALF - 2, high * .8, "photons", cuts=(12, 6))
                         .moved(m @ tk.turned((0, high * .1, -.25))), 0, .02)
        for z in (-SCREEN_HALF - 3, SCREEN_HALF + 3):
            t.add(tk.box((3, SCREEN_HIGH + 4, 3), (SCREEN - 1, g.GROUND, g.AXIS + z), "steel", max_edge=8),
                  tk.box((16, 1.4, 9), (SCREEN - 1, g.GROUND, g.AXIS + z), "anodized"))
        rule = self.sign("s_wave", "YOU ARE A WAVE", 30, 2.8, (.75, 1., .8), (.03, .04, .04), glow=.6)
        t.add(rule.moved(m @ tk.turned((0, -2.9, -.6))), tk.box((1, 3.2, 31), (SCREEN - .4, SCREEN_LOW - 3.1, g.AXIS), "anodized"))
        # Small detectors along the hall
        post = tk.cylinder(.35, 3.2, "steel", 8)
        head = tk.box((1.5, 1.5, 1.5), (0, 3.1, 0), "anodized")
        eye = tk.sphere(.42, "led", 10, 6)
        for side in (-1, 1):
            for x in np.arange(g.NARROW + 6, g.WALL - 8, 15.0):
                q = (x, g.HEIGHT - .4, g.AXIS + side * (g.HALL + 1.6))
                t.add(standing(post, q), standing(head, q), standing(eye, (q[0], q[1] + 3.85, q[2] - side * .8)).tinted(GREEN))
        for x in (12, -30):
            for side in (-1, 1):
                t.light((x, g.HEIGHT + 8, g.AXIS + side * 14), GREEN * 255, 38, 1.8)
        t.light((SCREEN + 14, 20, g.AXIS), GREEN * 255, 45, .8)
        t.light((SCREEN - 8, 14, g.AXIS), (200, 255, 215), 30, 3.0)      # in its shadow

    def spectrum(self):
        """White light, a prism and its rainbow across the road of the esses."""
        t, g = self.t, self.g
        prism, y = np.array([-122., 0, 14.]), 11.0
        a, b = np.array([-208., 0, -72.]), np.array([-146., 0, -84.])       # on the card
        r = 11.0
        h = math.degrees(math.atan2(*((a + b) / 2 - prism)[[0, 2]]))
        body = tk.lathe([(r, 0), (r, 24)], "prism", 3, smooth=False).join(tk.lathe([(r, 24), (0, 24)], "prism", 3))
        t.add(standing(body, (prism[0], g.GROUND + 1.6, prism[2]), h + 60))
        t.add(standing(tk.cylinder(14, 1.6, "anodized", 32), (prism[0], g.GROUND, prism[2])))
        edge = tk.lathe([(r + .1, 0), (r + .1, .5)], "led", 3, smooth=False).tinted((.6, .85, 1.))
        for q in (1.7, 25.4):
            t.add(standing(edge, (prism[0], g.GROUND + q, prism[2]), h + 60))
        lamp = np.array([-52., y, 22.])                                     # source of the white light
        t.add(light_beam(lamp, (prism[0] + 4, y, prism[2]), 1.6, 1.6, "beam", (.8, .85, .9)))
        t.add(tk.box((16, 14, 13), (lamp[0] + 9, 4, lamp[2]), "anodized"),
              tk.box((12, 6, 9), (lamp[0] + 9, g.GROUND, lamp[2]), "steel"),
              lying(0, [(3.5, 0), (3.5, 3), (0, 3)], "steel", (lamp[0] + 1.5, y, lamp[2]), (-1, 0, 0), 24),
              lying(0, [(2.6, 3.1), (0, 3.1)], "led", (lamp[0] + 1.5, y, lamp[2]), (-1, 0, 0), 24))
        n = 14
        for i in range(n):
            k = (i + .5) / n
            end = a + (b - a) * k
            start = prism + np.array([-5., 0, -7.]) * .8
            c = rainbow(np.array(1 - k)) * .12
            for low, high in ((y - 3.4, y + 3.4),):
                t.add(tk.Mesh("sheet").quad((start[0], high, start[2]), (end[0], high + 3, end[2]),
                                            (end[0], low - 1, end[2]), (start[0], low, start[2]), cuts=(20, 2), color=c))
        # The same colours on the road
        s0, s1 = (float(self.trunk.nearest([q])[0][0]) for q in ((-190, 2, -22), (-140, 1, -34)))
        part = self.trunk.part(s0, s1).resampled(1.0)
        carpet = tk.sweep(part, [(k, 0, .05) for k in np.linspace(-.96, .96, 5)], "led")
        start = prism + np.array([-5., 0, -7.]) * .8

        def color(p):
            angle = lambda q: np.arctan2(q[..., 0] - start[0], q[..., 2] - start[2])
            k = np.unwrap(np.stack([np.full(len(p), angle(a)), angle(p), np.full(len(p), angle(b))], 1), axis=1)
            k = (k[:, 1] - k[:, 0]) / (k[:, 2] - k[:, 0])
            edge = tk.smoothstep(k / .06) * tk.smoothstep((1 - k) / .06)
            return rainbow(1 - k) * edge[:, None] * .42
        t.material("carpet", (1., 1., 1.), "add")
        t.add(colored(carpet.using("carpet"), color))
        # The card with the spectrum, and its lines
        size = 512
        u, v = tk.grid(size, 128)
        c = rainbow(1 - np.clip((u - .06) / .88, 0, 1)) * (tk.smoothstep(np.minimum(u, 1 - u) / .06))[..., None]
        for q in (.19, .27, .44, .47, .63, .78, .86):
            c *= (1 - .85 * np.exp(-((u - q) / .004) ** 2))[..., None]
        c = np.where((np.abs(v - .5) < .38)[..., None], c, (.86, .85, .8))
        t.material("spectrum", c, "glow")
        d = b - a
        f = np.cross(d / np.linalg.norm(d), (0, 1, 0))          # away from the road
        f = f if f[2] < 0 else -f
        m = tk.matrix((a + b) / 2 + [0, 1.0, 0], f)
        wide = np.linalg.norm(d) + 8
        t.add(tk.panel(wide, 19, "spectrum").moved(m), tk.box((wide + 2, 21, 1), (0, -1, .7), "cream").moved(m))
        for k in (-.35, .35):
            t.add(tk.box((4, 3, 9), (k * wide, -2.5, 1), "steel").moved(m))
        for k in (.2, .5, .8):
            t.light(tuple((a + (b - a) * k + prism) / 2 + [0, 6, 0]), rainbow(np.array(1 - k)) * 255, 26, .7)

    def gate(self):
        """The start: a large ring around road and beam."""
        t, g = self.t, self.g
        m = self.lap.matrix(0)
        c = m @ np.append([0, BEAM - self.lap.at(0)[1], 0], 1)
        axis, r = m[:3, 2], 14.0
        t.add(lying(0, [(r, -1.6), (r + 2, -1.6), (r + 2, 1.6), (r, 1.6), (r, -1.6)], "anodized", c[:3], axis, 56),
              lying(0, [(r + .3, -1.65), (r + .9, -1.65)], "led", c[:3], axis, 56).tinted((.5, .66, .74)),
              lying(0, [(r + 1.2, -1.65), (r + 1.7, -1.65)], "brass", c[:3], axis, 56))
        t.add(tk.box((22, .8, 7), (0, -1.5, 0), "anodized").moved(m))
        t.add(tk.panel(23, 2.0, "chequer").two_sided().moved(self.lap.matrix(0, 0, 6.4)),
              tk.box((23.4, .4, .5), (0, 8.4, 0), "steel").moved(m), tk.box((23.4, .4, .5), (0, 6.0, 0), "steel").moved(m))
        # The laser beam goes between the two words, as it hides what is above it
        for i, (word, wide, x) in enumerate((("DOUBLE", 9.4, -8.0), ("SLIT", 6.6, 6.6))):
            name = self.sign(f"s_name{i}", word, wide, 4.0, (.55, 1., .68), (.02, .03, .03), font="title", glow=.7)
            t.add(name.moved(self.lap.matrix(0, x, 13.6)),
                  tk.box((wide + .4, 4.4, .5), (x, 13.4, .35), "anodized").moved(m))
        for side in (-1, 1):
            t.light(tuple(self.lap.at(2, side * 5, 5)), (200, 235, 255), 22, 1.6)

    # ---- on the table ----
    def prop(self, name, size, axis, polygons, **options):
        """A model of Meshy, in the folder only once."""
        t = self.t
        file = f"{t.ident}_{name}.spm"
        if file in t.files:
            return file
        path = MODELS / f"{name}.glb"
        if path.is_file():
            mesh = t.glb(name, path, size=size, axis=axis, polygons=polygons, **options)
            t.model(name, mesh)
        else:                       # keep what an earlier run made
            t.textures[name] = f"{t.ident}_{name}.png"
            for f in (file, t.textures[name], f"{t.ident}_{name}_g.png"):
                if (t.dir / f).exists():
                    t.files[f] = lambda p: None
            gloss = f"{t.ident}_{name}_g.png"
            t._material({"name": t.textures[name], "shader": "solid", "ignore": "Y"} |
                        ({"gloss-map": gloss} if (t.dir / gloss).exists() else {}))
        return file

    def props(self):
        t, g = self.t, self.g.GROUND
        t.place(self.prop("duck", 46, "y", 2600), (150, g, -152), (0, -58, 0))
        t.place(self.prop("microscope", 96, "y", 3600), (12, g, -8), (0, 128, 0))
        t.place(self.prop("goggles", 74, "z", 2600), (292, g, -166), (0, -62, 0))
        t.place(self.prop("lamp", 150, "y", 3100), (-282, g, -236), (0, 40, 0))
        t.place(self.prop("detector", 44, "y", 3600), (-176, g, 128), (0, 100, 0))
        place, h = (-296, g, 66), 92
        t.place(self.prop("oscilloscope", 110, "x", 3500), place, (0, h, 0))
        t.material("scope", scope_picture(), "glow")
        front = tk.turned(place, h)
        t.add(tk.panel(45, 28.5, "scope").moved(front @ tk.matrix((22, 38, 24.1), (0, 0, -1))))
        # The lamp is on: a bright disc in its shade, and a cone of warm light
        u, v = tk.grid(128)
        t.material("bulb", tk.blend((1., .78, .45), (1., .97, .85), np.exp(-(((u - .5) ** 2 + (v - .5) ** 2) / .03))), "glow")
        at, down = np.array([-24., 111.6, 62.5]), np.array([0, -.788, .615])
        m = tk.turned((-282, g, -236), 40)
        disc = tk.Mesh("bulb")
        p, n, _, tri, c = tk.lathe([(26.8, 0), (0, 0)], "bulb", 32).data
        disc.add(p, n, p[:, [0, 2]] / 53.6 + .5, tri, c)
        t.add(disc.moved(m @ tk.matrix(at - down * 1.5, (1, 0, 0), down)),
              light_beam(at, at + down * 138, 26, 62, "beam", (.11, .085, .05), planes=4, step=20).moved(m))
        t.light((-215, 45, -150), (255, 190, 110), 90, 1.0)

    def mug(self, x, z, h):
        t, g = self.t, self.g.GROUND
        r, high = 17.0, 38.0
        t.add(standing(tk.lathe([(r - 2, 0), (r, 2), (r, high), (r - 1.6, high), (r - 1.6, high - 5)], "mug", 40,
                                u=2, v=1), (x, g, z), h),
              standing(tk.lathe([(r - 1.6, 0), (0, 0)], "coffee", 32), (x, g + high - 5, z)))
        handle = tk.torus(10, 2.2, "mug_plain", 28, 8)
        t.add(standing(handle.moved(tk.turned((r + 3, high / 2, 0))), (x, g, z), h))
        u, v = tk.grid(1024, 256)
        c = np.broadcast_to(np.array([.13, .32, .52]), (256, 1024, 3)).copy()
        text = tk.text_mask("TRUST ME,\nI'M A WAVE", 560, 190, bold=.05)
        c[33:223, 232:792] = tk.blend(c[33:223, 232:792], (.96, .95, .9), text)
        c[(v < .05) | (v > .95)] = (.96, .95, .9)
        t.material("mug", c, smooth=.7)
        t.material("coffee", (.10, .045, .02), smooth=.85)
        u, v = tk.grid(128, 256)
        wisp = np.exp(-((u - .5 - .16 * np.sin(v * 7) - .06 * np.sin(v * 17)) / (.05 + .10 * (1 - v))) ** 2)
        t.material("steam", tk.blend((0, 0, 0), (.5, .52, .55), wisp * tk.smoothstep((1 - v) * 4) * tk.smoothstep(v * 2) * .5),
                   "add", double=True, clamp=True)
        for a in (0, 60, 120):
            t.add(standing(tk.panel(26, 60, "steam", cuts=(2, 6)), (x, g + high - 4, z), a))

    def cat_box(self, x, z, h):
        """Nobody knows what is in it."""
        t, g = self.t, self.g.GROUND
        n = tk.noise(256, 8)
        c = tk.blend((.50, .39, .27), (.62, .50, .36), n)
        t.material("cardboard", c)
        u, v = tk.grid(512, 384)
        front = np.array(tk.blend((.50, .39, .27), (.62, .50, .36), tk.noise(512, 8, height=384)))
        hole = np.hypot((u - .5) / .23, (v - .62) / .15) < 1
        front[hole] = (.01, .01, .012)
        for q in (.42, .58):
            e = np.hypot((u - q) / .042, (v - .62) / .062) < 1
            front[e] = (.95, .85, .2)
            front[e & (np.abs(u - q) < .009)] = (.01, .01, .01)
        text = tk.text_mask("DO NOT OPEN\nALIVE  +  DEAD", 460, 120, bold=.05)
        front[28:148, 26:486] = tk.blend(front[28:148, 26:486], (.12, .07, .04), text)
        t.material("cat", front, glow=.25 * (front[..., 0] > .9))
        m = tk.turned((x, g, z), h)
        t.add(tk.box((58, 43, 46), (0, 0, 0), "cardboard", tile=30, faces="lrft").moved(m),
              tk.panel(58, 43, "cat").moved(m @ tk.turned((0, 0, -23))),
              tk.box((8, .3, 46.4), (0, 43, 0), "cream").moved(m))

    def books(self, x, z, h):
        t, g = self.t, self.g.GROUND
        y = g
        titles = (("OPTICS", (.10, .22, .36), (112, 15, 82), 6), ("WAVES OR PARTICLES?", (.42, .10, .10), (98, 12, 74), -9),
                  ("RACING FOR PHYSICISTS", (.08, .30, .22), (104, 13, 78), 4))
        t.material("paper", tk.blend((.72, .69, .6), (.84, .81, .72), np.tile(tk.grid(64)[1] * 16 % 1, 1)))
        for i, (text, color, (w, b, d), turn) in enumerate(titles):
            m = tk.turned((x, y, z), h + turn)
            spine = self.sign(f"s_book{i}", text, w, b, (.95, .85, .55), color, kind="solid", fill=.7)
            t.add(tk.box((w, 1.2, d), (0, 0, 0), f"book{i}").moved(m), tk.box((w, 1.2, d), (0, b - 1.2, 0), f"book{i}").moved(m),
                  tk.box((w - 3, b - 2.4, d - 3), (0, 1.2, 0), "paper", tile=9).moved(m),
                  spine.moved(m @ tk.turned((0, 0, -d / 2 - .05))))
            y += b
        return y

    def notebook(self, x, z, h, tilt=52):
        """Leans on a box, so that it can be read from the road."""
        t, g = self.t, self.g.GROUND
        t.material("notebook", notebook_picture(), smooth=.1)
        w, high, a = 104.0, 71.0, math.radians(tilt)
        up = np.array([0, math.sin(a), math.cos(a)])
        m = tk.turned((x, g, z), h) @ tk.matrix((0, 1.5, 0), np.cross((1, 0, 0), up), up)
        t.add(tk.panel(w, high, "notebook", cuts=(14, 10)).moved(m),
              tk.box((w + 2, high + 1, 3), (0, -.5, 1.7), "book0", max_edge=20).moved(m))
        t.add(tk.box((70, 40, 26), (0, 0, 44), "cardboard", tile=30).moved(tk.turned((x, g, z), h)))
        ring = tk.torus(1.9, .28, "steel", 10, 4)
        t.add(tk.copies(ring, [m @ tk.turned((0, y, 0), 90) for y in np.arange(4, high - 2, 5.5)]))

    def pencil(self, x, z, h, length=78.0):
        r = 3.0
        q = [(0, 0), (.6, 1.6), (r, 10)], [(r, 10), (r, length - 9)], [(r * 1.04, length - 9), (r * 1.04, length - 4)], \
            [(r, length - 4), (r, length), (0, length)]
        t = self.t
        f = (math.sin(math.radians(h)), 0, math.cos(math.radians(h)))
        for p, name in zip(q, ("wood", "paint", "steel", "eraser")):
            t.add(tk.lathe(p, name, 6 if name == "paint" else 12, smooth=name != "paint")
                  .moved(tk.matrix((x, self.g.GROUND + r, z), (0, 1, 0), f)))

    def ruler(self):
        """A steel ruler along the start straight, 1 cm on it is 4 m."""
        t = self.t
        u, v = tk.grid(1024, 128)
        cm = u * 10
        c = np.broadcast_to(np.array([.62, .65, .69]), (128, 1024, 3)).copy()
        mm = np.abs((cm * 10 + .5) % 1 - .5) < .10
        long_ = np.where(np.abs((cm + .5) % 1 - .5) < .012, .5, np.where(np.abs((cm * 2 + .5) % 1 - .5) < .03, .36, .22))
        c[mm & (v < long_)] = (.05, .05, .06)
        for k in range(1, 10):
            x = int(k * 102.4)
            mask = tk.text_mask(str(k), 60, 52)
            c[66:118, x - 30:x + 30] = tk.blend(c[66:118, x - 30:x + 30], (.05, .05, .06), mask)
        t.material("ruler", c, smooth=.6, metal=.3)
        y, z0, z1 = self.g.GROUND + .9, -134.0, -116.0
        for k in range(4):
            a = -10 + 40 * k
            t.add(tk.Mesh("ruler").quad((a, y, z1), (a + 40, y, z1), (a + 40, y, z0), (a, y, z0), cuts=(8, 3)))
        t.add(tk.box((162, .8, 19), (70, self.g.GROUND, (z0 + z1) / 2), "steel", faces="lrfb"))

    def small_optics(self):
        """Posts with lenses, filter wheels, glass cubes and small lasers beside the road."""
        t, g, rng = self.t, self.g.GROUND, np.random.default_rng(31)
        t.material("filter", np.dstack([tk.solid((1., 1., 1.), 32), np.full((32, 32), .5)]), "blend", double=True)
        glass = lambda r, color, at=(0, 0, 0): tk.lathe([(r, 0), (0, 0)], "filter", 20) \
            .moved(tk.matrix(at, (0, 1, 0), (0, 0, -1))).tinted(color)
        w, kinds, k = self.trunk, (0, 3, 2, 1, 2, 3), 0
        for n, s in enumerate(np.arange(9, w.length, 17.0)):
            side, scale = 1 if n % 2 else -1, rng.uniform(.8, 1.3)
            p = w.at(s, side * (w.half[w.index(s)] + rng.uniform(8, 15)))
            if not self.free(p[0], p[2], 4) or p[2] < SOUTH - 6 and p[0] < 185 or p[0] > 223:
                continue
            if self.hides(p[0], p[2], 4.5):
                continue
            y, color = w.at(s)[1] + rng.uniform(3.2, 5.5), rainbow(np.array(rng.random()))
            q, h = (p[0], g, p[2]), tk.heading(w.frame(s)[1][:, 2]) + side * rng.uniform(5, 40)
            kind, k = kinds[k % len(kinds)], k + 1
            low = (3.0, 3.4, 1.8, 1.4)[kind] * scale
            y = max(y, g + 3.2 + low)
            m = tk.turned((p[0], y, p[2]), h, scale)
            t.add(standing(tk.cylinder(.55, y - g - low, "steel", 10), q),
                  standing(tk.cylinder(1.1, 3, "anodized", 10), q), tk.box((5, .5, 5), q, "anodized"))
            if kind == 0:               # a lens
                t.add(tk.torus(2.6, .5, "anodized", 24, 8).moved(m), tk.torus(2.2, .14, "brass", 24, 6).moved(m @ tk.turned((0, 0, -.45))),
                      glass(2.3, (.7, .95, 1.)).moved(m))
            elif kind == 1:             # a wheel of filters
                t.add(lying(0, [(3.6, -.35), (3.6, .35), (0, .35)], "anodized", (0, 0, 0), (0, 0, -1), 32).moved(m),
                      tk.lathe([(.7, .4), (0, .4)], "brass", 12).moved(m @ tk.matrix((0, 0, 0), (0, 1, 0), (0, 0, -1))))
                for i in range(6):
                    a = i * math.pi / 3
                    disc = tk.lathe([(.95, .42), (0, .42)], "led", 14).moved(tk.matrix((2.3 * math.sin(a), 2.3 * math.cos(a), 0), (0, 1, 0), (0, 0, -1)))
                    t.add(disc.tinted(rainbow(np.array(i / 5)) * .8).moved(m))
            elif kind == 2:             # a cube that splits light
                t.add(tk.box((4, .5, 4), (0, -1.9, 0), "anodized").moved(m), tk.box((3.2, 3.2, 3.2), (0, -1.4, 0), "prism").moved(m),
                      tk.Mesh("filter").quad((-1.6, 1.8, -1.6), (1.6, 1.8, 1.6), (1.6, -1.4, 1.6), (-1.6, -1.4, -1.6), color=color).moved(m))
            else:                       # a laser pointer
                t.add(lying(0, [(0, -3), (1.1, -3), (1.1, 2.6), (.8, 3), (.5, 3)], "steel", (0, 0, 0), (0, 0, -1), 20).moved(m),
                      lying(0, [(1.14, 1.2), (1.14, 1.7)], "led", (0, 0, 0), (0, 0, -1), 20).tinted(color).moved(m),
                      lying(0, [(.5, 3), (0, 3)], "led", (0, 0, 0), (0, 0, -1), 12).tinted(color).moved(m),
                      tk.box((1.6, 1.4, 2.4), (0, -1.6, 0), "anodized").moved(m))

    def litter(self):
        """Screws, nuts and cables on the table."""
        t, g = self.t, self.g.GROUND
        places = []
        for _ in range(900):
            x, z = (np.round(self.rng.uniform(-300, 300) / 10 - .5) * 10 + 5 for _ in range(2))
            s, side, _ = self.lap.nearest([(x, 0, z)])
            if self.free(x, z, 3) and abs(side[0]) < 60 and all(np.hypot(x - a, z - b) > 9 for a, b in places) \
                    and not (z < SOUTH - 5 and x < 175):
                places.append((x, z))
            if len(places) == 45:
                break
        t.add(tk.copies(screw(), [tk.turned((x, g, z), self.rng.uniform(0, 360)) for x, z in places]))
        cable = lambda pts, r, color: colored(tk.tube(tk.Path3.through(
            [(x, g + r, z) for x, z in pts], closed=False, spacing=5.0), r, "cable", 5), lambda p: np.tile(color, (len(p), 1)))
        for pts, r, color in (
                ([(-208, -104), (-232, -120), (-245, -160), (-215, -190), (-120, -178), (-60, -200), (40, -182), (160, -210), (325, -240)], .95, (.75, .12, .08)),
                ([(-180, 132), (-215, 140), (-240, 122), (-262, 112), (-282, 92)], .8, (.95, .62, .08)),
                ([(-250, 40), (-238, 0), (-242, -50), (-238, -90), (-214, -100)], .8, (.1, .35, .8)),
                ([(-44, 24), (-20, 34), (30, 30), (80, 44), (140, 38), (180, 20), (150, -10), (90, 4), (60, 34)], .7, (.12, .13, .16)),
                ([(-44, 18), (-30, -4), (-52, -24), (-80, -10), (-100, -8), (-112, 0)], .6, (.1, .6, .55)),
                ([(140, 128), (110, 150), (60, 142), (0, 150), (-60, 138), (-120, 150), (-150, 134)], .8, (.55, .1, .5))):
            t.add(cable(pts, r, color))
        stain = tk.grid(256)
        r = np.hypot(stain[0] - .5, stain[1] - .5) * 2
        a = np.exp(-((r - .8) / .035) ** 2) * (.35 + .65 * tk.noise(256, 5))
        t.material("stain", np.dstack([tk.solid((.16, .075, .03), 256), a * .9]), "blend")
        for x, z, k in ((262, -30, 40), (96, 34, 34)):
            t.add(tk.Mesh("stain").quad(*[(x + k / 2 * i, g + .06, z + k / 2 * j) for i, j in ((-1, 1), (1, 1), (1, -1), (-1, -1))], cuts=(6, 6)))

    def table(self):
        t, g = self.t, self.g.GROUND
        t.add(tk.ground(2 * TABLE, (0, g, 0), "table", 66, 40))
        t.collide(tk.ground(2 * TABLE, (0, g, 0), "abyss", 8))
        for h in range(4):
            m = tk.turned((0, 0, 0), 90 * h)
            t.add(tk.box((2 * TABLE + 6, 26, 6), (0, g - 25.2, TABLE + 3), "steel", tile=20, max_edge=30).moved(m))

    def notes(self):
        """Signs that stand beside the road."""
        t, lap = self.t, self.lap
        self.view(-85, SOUTH + 10, 28)                          # those that are painted on something
        self.view(-121, SOUTH + 10, 64)
        self.view(self.g.WALL, self.g.AXIS, 42, 180)
        self.view(122, -42, 80, 170)
        for x, z, wide in ((100, 184, 58), (150, -152, 46), (286, 4, 34), (-177, -78, 66), (-296, 66, 80)):
            self.view(x, z, wide)
        near = lambda x, z: float(lap.nearest([(x, 0, z)])[0][0])
        board = lambda name, text, color, back, **k: self.sign(name, text, 13, 5.2, color, back, **k)
        for name, text, color, back, s, side in (
                ("s_note1", "GOGGLES ON!\nEYES ARE NOT\nREPLACEABLE", (.95, .95, .95), (.05, .25, .55), near(112, -100), 1),
                ("s_note2", "LEAVE NO\nWHICH-WAY\nINFORMATION", (.06, .06, .06), (1., .82, .12), near(210, 32), -1),
                ("s_note3", "WAVE FUNCTION\nCOLLAPSED?\nLAST EXIT", (.06, .06, .06), (1., .82, .12), near(-213, 30), -1),
                ("s_note4", "PLEASE DO NOT\nLICK THE OPTICS", (.95, .95, .95), (.6, .08, .07), near(-78, -50), -1)):
            m = lap.matrix(s, side * 13.0, 0)
            y = m[1, 3] - self.g.GROUND
            self.view(m[0, 3], m[2, 3], 13.4)
            t.add(board(name, text, color, back).moved(m @ tk.turned((0, 1.6, 0))),
                  tk.box((13.4, 5.6, .5), (0, 1.4, .35), "anodized").moved(m),
                  *[tk.box((.5, y + 2, .5), (k, -y, .5), "steel").moved(m) for k in (-5, 5)])

    def merge(self):
        """Fewer pieces to draw: plain things share one picture, their colour is in the
        vertices, and all pieces are larger than usual. What has few triangles stays
        in one piece, but not glass, which is sorted by its distance."""
        t = self.t
        t.material("plain", tk.solid((1., 1., 1.), 128) * (.84 + .16 * tk.noise(128, 8))[..., None], smooth=.5, metal=.1)
        for i, (mesh, _) in enumerate(t.visual):
            if mesh.material in PLAIN:
                mesh = mesh.using("plain").tinted(PLAIN[mesh.material])
            t.visual[i] = mesh, 220.0
        count = {}
        for mesh, _ in t.visual:
            count[mesh.material] = count.get(mesh.material, 0) + mesh.triangles
        t.visual = [(m, size if count[m.material] > 2500 or m.material in ("lens", "prism", "filter") else 0)
                    for m, size in t.visual]
        for name in PLAIN:
            t.materials.pop(t.textures[name], None)
            for file in (t.textures.pop(name), f"{t.ident}_{name}_g.png"):
                t.files.pop(file, None)

    def build(self):
        self.table()
        self.supports()
        self.corners()
        self.laser()
        self.beams()
        self.lens()
        self.wall()
        self.fork()
        self.hall()
        self.spectrum()
        self.gate()
        self.props()
        self.mug(286, 4, -37)
        self.cat_box(100, 184, -40)
        self.books(200, 178, -6)
        self.notebook(122, -42, 38)
        self.pencil(66, -66, 80)
        self.ruler()
        self.notes()
        self.small_optics()         # after all that they must not hide
        self.litter()
        self.merge()
        self.t.sky(room, 768)
        self.t.sun((22, 160, -70), diffuse=(255, 250, 240), ambient=(140, 150, 170))
