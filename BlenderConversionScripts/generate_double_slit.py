#!/usr/bin/env python3
"""Generates the race track "Double Slit": a road that forks, a wall with two
slits, and a wide hall behind it with the interference pattern on its floor.

  python BlenderConversionScripts/generate_double_slit.py
  python BlenderConversionScripts/trackkit.py validate stk-assets/tracks/double_slit

Needs numpy and trackkit.py. The manual is doc/track-sketches/TRACKKIT.md, the
plan of the track doc/track-sketches/PLAN.md.

The road is driven towards -x between the fork and the end of the hall. The line
z = AXIS is the mirror axis: everything there exists on both sides, so whatever
drives through one slit has a mirror image at z' = 2 * AXIS - z behind the other.
"""

from __future__ import annotations

import math
import sys

import numpy as np

import trackkit as tk
from double_slit_scenery import MESHY, Scenery

WIDTH = 11.0            # of the road
HEIGHT = 7.0            # of the fork and the hall above the start
GROUND = -1.5

AXIS = 90.0             # z of the middle of the hall
FORK, STRAIGHT = 130.0, 58.0    # x where the ways part, and where they are apart
WALL, THICK = 41.0, 8.0         # x of the side of the wall that faces the hall
NARROW, MERGE = -60.0, -115.0   # x where the hall gets narrower, and where it ends
SLIT = 24.0             # from the axis to the middle of a slit
GAP = WIDTH / 2 + 0.4   # half the width of a slit, the walls of the road fit in
HALL = 32.0             # half the width of the hall
WAVE = 5.2              # wavelength in metres, so that a bright fringe fits a kart
DARK = 1 / 6            # half the width of the slow ground, in wavelengths
SLOW = 14.0             # x where the slow ground begins, it ends at NARROW
END = -100.0            # x where antikarts vanish

# The centre line, without the fork
POINTS = [(60, -100), (110, -100), (160, -94), (205, -58), (215, 5), (196, 55),
          (163, 83), (138, 90), (120, 90), (60, 90), (0, 90), (-60, 90), (-115, 90),
          (-150, 86), (-205, 60), (-216, 2), (-172, -34), (-112, -30), (-66, -60),
          (-34, -92), (10, -100)]


# --------------------------------------------------------------------------- #
# The experiment
# --------------------------------------------------------------------------- #
def paths(x, z):
    """Difference of the ways from the two slits, in wavelengths."""
    source = WALL + THICK / 2
    a, b = (np.hypot(x - source, z - AXIS - s * SLIT) for s in (-1, 1))
    return (a - b) / WAVE


def brightness(x, z):
    """Equal waves from both slits, 0 to 1."""
    return np.cos(np.pi * paths(x, z)) ** 2


def place_of(order, x):
    """z where paths() has this value. Whole numbers are bright, halves dark."""
    x = np.asarray(x, float)
    side = math.copysign(1.0, order)
    low, high = np.zeros(len(x)), np.full(len(x), 400.0)
    for _ in range(50):                     # paths() grows with the distance
        z = (low + high) / 2
        far = np.abs(paths(x, AXIS + side * z)) > abs(order)
        low, high = np.where(far, low, z), np.where(far, z, high)
    return AXIS + side * low * (order != 0)


def fringe(order, x0, x1):
    """The line along the middle of a bright fringe, order 0 is on the axis."""
    x = np.linspace(x0, x1, 20)
    return tk.Path3.through(np.stack([x, np.full(20, HEIGHT), place_of(order, x)], 1),
                            closed=False, spacing=1.0, curve=False)


# --------------------------------------------------------------------------- #
# The ways
# --------------------------------------------------------------------------- #
def hall_half(x):
    """Half the width of the hall, which ends as wide as the road."""
    return WIDTH / 2 + (HALL - WIDTH / 2) * tk.smoothstep((x - MERGE) / (NARROW - MERGE))


def lane(x):
    """Inner and outer edge of the drive line on one side of the hall, as metres
    from the axis. It widens behind the slit until both sides meet."""
    t, half = tk.smoothstep((WALL - x) / 24.0), WIDTH / 2 * 0.9
    return (SLIT - half) * (1 - t), (SLIT + half) * (1 - t) + (hall_half(x) - 0.55) * t


def apart(x):
    """How far the way through a slit is from the axis."""
    inner, outer = lane(x)
    hall = (inner + outer) / 2 * tk.smoothstep((x - MERGE) / 20.0)
    return np.where(x > WALL, SLIT * tk.smoothstep((FORK - x) / (FORK - STRAIGHT)), hall)


def centre_line():
    base = tk.Path3.through([(x, 0, z) for x, z in POINTS], spacing=2.0, smooth=6.0,
                            width=WIDTH)
    base = base.rotated(float(base.nearest([(60, 0, -100)])[0][0]))
    x, z = base.p[:, 0], base.p[:, 2]
    # Exactly straight between the fork and the end of the hall
    k = tk.smoothstep((x - MERGE + 20) / 15) * tk.smoothstep((FORK + 8 - x) / 8) * (z > 60)
    base.p[:, 2] = z + (AXIS - z) * k
    base.update()
    s = lambda x, z: float(base.nearest([(x, 0, z)])[0][0])
    base.set(height=[(0, 0), (s(160, -94), 0), (s(180, 75), HEIGHT), (s(-150, 86), HEIGHT),
                     (s(-112, -30), 0), (base.length - 1, 0)])
    return base


def ways():
    """The road without the piece between fork and wall, the two ways to the
    slits (left first), and the whole lap through the left slit."""
    base = centre_line()
    top = base.p[:, 2] > 60
    find = lambda x: int(np.argmin(np.abs(base.p[:, 0] - x) + 1e3 * ~top))
    fork, wall = find(FORK), find(WALL)
    base.p[fork, 0], base.p[wall, 0] = FORK, WALL
    base.update()
    trunk = base.part(wall * base.spacing, base.length + fork * base.spacing)
    x = trunk.p[:, 0]
    inside = (x >= MERGE) & (x <= WALL) & (trunk.p[:, 2] > 60)
    trunk.width = np.where(inside, 2 * hall_half(x), WIDTH)
    trunk.update()
    sides = []
    for side in (-1, 1):                    # driving to -x, left is -z
        way = base.part(fork * base.spacing, wall * base.spacing)
        way.p[:, 2] = AXIS + side * apart(way.p[:, 0])
        way.p[-1, 2] = AXIS + side * SLIT
        way.update()
        sides.append(way.resampled(1.0))
    lap = tk.Path3(base.p.copy(), True, WIDTH)
    x = lap.p[:, 0]
    part = top & (x <= FORK) & (x >= MERGE)
    lap.p[part, 2] = AXIS - apart(x[part])
    lap.update()
    return trunk, sides, lap.resampled(2.0)


def drive_line(t, lap):
    """The quads of the lap through the left slit, and their mirror images for the
    right one. In the hall each side has half of the floor, so computer drivers
    use all of it, and behind the hall the two become one road again."""
    t.driveline(lap)
    q = lap.resampled(tk.QUAD_LENGTH)
    x, up = q.p[:, 0], q.p[:, 2] > 60
    first = int(np.flatnonzero(up & (x < FORK))[0])
    last = int(np.flatnonzero(up & (x < MERGE))[0])
    rows = np.array([[quad[0], quad[1]] for quad in t.quads])     # left, right
    for i in range(first, last + 1):
        if x[i] < WALL:
            inner, outer = lane(x[i])
            rows[i] = [(x[i], HEIGHT, AXIS - outer), (x[i], HEIGHT, AXIS - inner)]
    quad = lambda a, b: np.array([a[0], a[1], b[1], b[0]])
    n = len(rows)
    single = np.array([t.quads[last][0], t.quads[last][1]])       # the whole road
    mirror = lambda row: np.array([row[1], row[0]]) * [1, 1, -1] + [0, 0, 2 * AXIS]
    t.quads = [quad(rows[i], rows[(i + 1) % n]) for i in range(n)]
    t.quads[last] = quad(single, rows[last + 1])
    t.quads += [quad(mirror(rows[i]), mirror(rows[i + 1])) for i in range(first, last)]
    t.graph = [f'  <edge-loop from="0" to="{n - 1}"/>',
               f'  <edge-line from="{n}" to="{len(t.quads) - 1}"/>',
               f'  <edge from="{first - 1}" to="{n}"/>',
               f'  <edge from="{len(t.quads) - 1}" to="{last}"/>']


# --------------------------------------------------------------------------- #
# Roads and walls
# --------------------------------------------------------------------------- #
def materials(t, scenery):
    scenery.materials()
    for name, x0, x1 in (("fringes", NARROW, WALL), ("floor", MERGE, NARROW)):
        picture, bright = floor_picture(x0, x1)
        t.material(name, picture, smooth=.3, glow=.3 * bright)
    t.surface("road")
    t.surface("fringe", max_speed=0.85, slowdown_time=0.6)
    t.surface("wall")
    t.surface("abyss", reset="Y")


def floor_picture(x0, x1, size=1024):
    """A part of the hall from above: driving direction up, so x falls from bottom to
    top. Also returns how bright it is."""
    u, v = tk.grid(size, round(size * min(1, (x1 - x0) / 100)))
    x, z = x0 + (x1 - x0) * v, AXIS + HALL * (2 * u - 1)
    near = tk.smoothstep((WALL - 8 - x) / 40)         # they begin behind the wall
    grey = tk.blend((.17, .185, .21), (.23, .245, .27), tk.noise(size, 32, 3, height=len(u)))
    near = near * tk.smoothstep((x - MERGE) / (NARROW - MERGE))     # and end where it gets narrow
    bright = near * brightness(x, z) ** 1.4
    # The waves from the two slits, as thin rings
    source = WALL + THICK / 2
    for side in (-1, 1):
        r = np.hypot(x - source, z - AXIS - side * SLIT) / WAVE
        ring = np.exp(-(((r + .5) % 1 - .5) / .05) ** 2)
        bright = np.maximum(bright, ring * (.75 - .6 * near) * tk.smoothstep((WALL - x) / 6) *
                            tk.smoothstep((x + 40) / 60))
    return tk.blend(grey, (.25, .8, .42), .85 * bright), bright


def roads(t, trunk, sides, scenery):
    slab = [(1, .4, -.6), (-1, -.4, -.6)]             # seen from below
    walls = [(trunk, s, None) for s in (-1, 1)]
    for way, other, inner in ((sides[0], sides[1], 1), (sides[1], sides[0], -1)):
        walls += [(way, -inner, None), (way, inner, way.clear_of([other], inner * way.half))]
        low = -.05 * np.any([other.covers(way.offset(k * way.half)) for k in (-1, 0, 1)], 0) \
            if inner < 0 else 0.0                     # against flicker at the fork
        t.add(tk.sweep(way, [(k, 0, low) for k in np.linspace(-1, 1, 5)], "road"),
              tk.sweep(way, slab, "anodized"))
        t.collide(tk.sweep(way, tk.across(), "road"))
    for way, side, mask in walls:
        scenery.rails(way, side, mask)
        t.collide(tk.sweep(way, tk.wall_profile(side, 2.2), "wall", mask=mask, caps=True))
    t.add(tk.sweep(trunk, slab, "anodized"))
    # The floor of the hall has a picture of its own
    x = trunk.p[:, 0]
    end = next(i for i in range(len(x)) if x[i] <= NARROW)
    after = next(i for i in range(len(x)) if x[i] <= MERGE)
    d = trunk.spacing
    begin = next(i for i in range(len(x)) if x[i] <= SLOW)
    t.collide(tk.sweep(trunk.part(0, begin * d), tk.across(8), "road"),
              tk.sweep(trunk.part(end * d, trunk.length), tk.across(8), "road"),
              *fringe_floor(x[begin:end + 1]))
    h, a, b = HEIGHT, AXIS - HALL, AXIS + HALL
    t.add(tk.Mesh("fringes").quad((x[end], h, a), (x[end], h, b), (WALL, h, b), (WALL, h, a),
                                  uv=((0, 0), (1, 0), (1, 1), (0, 1)), cuts=(22, 34)))
    p, n, _, tri, _ = tk.sweep(trunk.part(end * d, after * d), tk.across(20)).data
    uv = np.stack([(p[:, 2] - a) / (2 * HALL), np.clip((p[:, 0] - MERGE) / (NARROW - MERGE), .01, .99)], 1)
    t.add(tk.Mesh("floor").add(p, n, uv, tri))
    t.add(tk.sweep(trunk.part(after * d, trunk.length), tk.across(), "road"))


def fringe_floor(x):
    """What karts touch in the hall. The dark fringes are slow, and nothing is
    higher or lower than the rest. x: its rows."""
    edges = sorted(k + s * (0.5 - DARK) for k in range(-9, 10) for s in (-1, 1))
    z = np.array([place_of(k, x) for k in edges])
    z = np.clip(np.vstack([np.full(len(x), -1e3), z, np.full(len(x), 1e3)]),
                AXIS - HALL, AXIS + HALL)
    floor = tk.Mesh("road"), tk.Mesh("fringe")
    for j in range(len(z) - 1):
        # The first and the last edge are those of a bright fringe
        mesh = floor[0 if j % 2 or j in (0, len(z) - 2) else 1]
        for i in range(len(x) - 1):
            a, b, c, d = ((x[m], HEIGHT, z[n, m]) for m, n in
                          ((i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)))
            corners = [a, b, c, d]
            if abs(a[2] - b[2]) < 1e-6:
                corners.remove(b)
            if abs(c[2] - d[2]) < 1e-6:
                corners.remove(d)
            if len(corners) > 2:
                mesh.add(corners, (0, 1, 0), (0, 0),
                         [(0, k + 2, k + 1) for k in range(len(corners) - 2)])
    return floor


def slits(t):
    """The check lines that create an antikart in the other slit. The lap line makes
    them ready again. They are no part of the lap, see src/tracks/check_slit.hpp."""
    first, x = len(t.checks), WALL + THICK / 2
    t.checks[0] = t.checks[0].replace('other-ids="1"', f'other-ids="1 {first} {first + 1}"')
    end = f'end-p1="{tk.fmt((END, HEIGHT, AXIS - HALL))}" end-p2="{tk.fmt((END, HEIGHT, AXIS + HALL))}"'
    for i, side in enumerate((-1, 1)):
        a, b = ((x, HEIGHT, AXIS + side * SLIT + k * GAP) for k in (-1, 1))
        t.checks.append(
            f'    <check-line kind="slit" active="true" same-group="{first} {first + 1}" '
            f'mirror-id="{first + 1 - i}" p1="{tk.fmt(a)}" p2="{tk.fmt(b)}" {end}/>')


def main():
    t = tk.Track("double_slit", "Double Slit|05 double slit", laps=3,
                 music="SkyVibe-HighFrequency.music")
    trunk, sides, lap = ways()
    scenery = Scenery(t, sys.modules[__name__], trunk, sides, lap)
    materials(t, scenery)
    roads(t, trunk, sides, scenery)
    scenery.build()

    drive_line(t, lap)
    s = lambda x, z: float(lap.nearest([(x, HEIGHT if z > 60 else 0, z)])[0][0])
    # None between fork and hall, where each lap crosses only one of two ways
    t.check_lines([s(205, -58), s(150, AXIS), s(-150, 86), s(-172, -34)])
    slits(t)
    t.start_grid()

    hall = tk.Path3.through([(WALL, HEIGHT, AXIS), (NARROW, HEIGHT, AXIS)], closed=False,
                            spacing=1.0, curve=False)
    # No bananas: computer drivers got stuck at them, and each has 113,000 triangles,
    # which OpenGL draws up to six times per picture
    t.item("item", s(130, -99), (-3.5, 0, 3.5))
    t.item("small-nitro", s(212, -20), (-2, 2))
    t.item("item", s(165, 84), (-3, 3))
    for side, way in zip((-1, 1), sides):
        t.item("small-nitro", way.length - 45, (-2, 2), path=way)
        t.item("item", way.length - 14, 0, path=way)
    t.item("big-nitro", 22, 0, path=hall)
    t.item("item", 82, (-9, 9), path=hall)
    t.item("item", s(-205, 60), (-3, 0, 3))
    t.item("small-nitro", s(-172, -34), (-2.5, 2.5))
    t.item("small-nitro", s(-50, -78), -2)
    # A zipper on each bright fringe, and two on the brightest in the middle
    for order in range(-4, 5):
        line = fringe(order, -8, -20)
        if abs(line.p[-1, 2] - AXIS) < HALL - 5:
            t.zipper(2, path=line)
    t.zipper(2, path=fringe(0, -34, -46))

    t.license("*", "2026 Robson Christie", "to be stated by the owner",
              "Computed by BlenderConversionScripts/generate_double_slit.py. The writing on "
              "signs and books uses the fonts of data/ttf.")
    t.license(" ".join(f"{t.ident}_{x}*" for x in sorted(MESHY)),
              "Robson Christie; created with Meshy (https://www.meshy.ai)",
              "CC-BY 4.0, unless the Meshy plan of the owner gives him the rights "
              "(plan to be stated by the owner)",
              "Generated with Meshy AI from text on 30 December 2026, reduced for the game.")
    t.license("screenshot.jpg", "2026 Robson Christie", "to be stated by the owner",
              "Picture taken in the game")
    t.write()
    tk.validate(t.dir)


if __name__ == "__main__":
    main()
