#!/usr/bin/env python3
"""Generates the track "Penrose Descent": a closed square staircase that is left
just before it ends, then a road that climbs a wall, crosses to the next wall and
comes back to the floor.

  python BlenderConversionScripts/generate_penrose_descent.py [--folder DIR]

The tools and the coordinates (x right, y up, z forwards) are those of
trackkit.py, see doc/track-sketches/TRACKKIT.md. In the names below "floor" looks
up, "west" is the wall at -x, which looks to +x, and "north" the wall at +z, which
looks to -z.
"""

from __future__ import annotations

import argparse
import math

import numpy as np

import trackkit as tk

IDENT = "penrose_descent"

# The staircase: 140 treads of 3 m around a square
STAIRS = 420.0
TREAD = 3.0
STAIR_RADIUS = 20.0
STAIR_SIDE = (STAIRS + (8 - 2 * math.pi) * STAIR_RADIUS) / 4
STAIR_ENTRY = 34.0          # metres from the corner that is never driven

WEST, NORTH = -80.0, 190.0  # planes of the two roads on walls
FOLD = 20.0                 # radius of the bends between two faces
START_X = -36.0             # of the start straight
START_Z = 105.0             # of the lap line: room for a grid on both sides

WIDTH = 12.0
SLAB = 0.6                  # thickness of the road on the walls
BASE = -12.0                # the floor of the hall, below the road
HALL = 240.0, 140.0, 240.0  # its size, from the corner of the three faces

# Metres on the minimap per metre of height. Both walls fold out to the upper
# left, so that all three faces can be seen.
MINIMAP_TILT = (-0.7, 0.7)


def layout():
    """The centre line and the metres at which its parts begin."""
    pen = tk.Pen((START_X, 0, START_Z), h=180)
    marks = []

    def mark(name):
        marks.append((name, pen.position.copy()))

    mark("start")
    pen.forward(START_Z - STAIR_ENTRY)
    mark("u_turn")
    pen.turn(-180, -START_X / 2)
    mark("stairs")
    pen.forward(STAIR_SIDE - STAIR_RADIUS - STAIR_ENTRY)
    for i in range(3):
        mark(f"corner{i + 1}")
        pen.turn(90, STAIR_RADIUS)
        mark(f"flight{i + 2}")
        pen.forward(STAIR_SIDE - 2 * STAIR_RADIUS)
    mark("exit")            # straight on, where the stairs would turn and close
    pen.forward(STAIR_RADIUS - WEST - FOLD)
    mark("fold1")
    pen.pitch(90, FOLD)
    mark("west")
    pen.forward(10).turn(90, 22)
    mark("weave")           # up, over a hump and down again
    # The hump ends at the height from which the way down on the north wall fits
    rise, dip, radius = math.radians(50), math.radians(35), 30.0
    height = 2 * 20 + 18 + 10 + FOLD
    run = (height - pen.position[1] + 2 * radius * (math.cos(rise) - math.cos(dip))) \
        / math.sin(rise)
    pen.forward(14).turn(-50, radius).forward(run).turn(50, radius)
    pen.forward(16)
    mark("hump")
    pen.turn(35, radius).turn(-35, radius)
    pen.forward(NORTH - FOLD - pen.position[2])
    mark("fold2")
    pen.pitch(90, FOLD)
    mark("north")
    back = 28.0
    pen.forward(START_X + 18 + back - pen.position[0])
    mark("hairpin")
    pen.turn(180, 20)
    mark("back")
    pen.forward(back).turn(-90, 18)
    mark("down")
    pen.forward(10)
    mark("fold3")
    pen.pitch(90, FOLD)
    mark("floor")
    pen.forward(pen.position[2] - START_Z)
    gap = np.linalg.norm(pen.points[-1] - pen.points[0])
    if gap > 0.01:
        raise RuntimeError(f"the lap doesn't close, {gap:.2f} m are missing")
    path = pen.path(closed=True, spacing=1.5, smooth=3.0, width=WIDTH)
    return path, {name: float(path.nearest(p)[0][0]) for name, p in marks}


def undriven_stairs(path, at):
    """The piece between the end and the beginning of the staircase. It is only
    seen: with it the square is closed."""
    pen = tk.Pen(path.at(at["exit"]), forward=(-1, 0, 0))
    pen.turn(90, STAIR_RADIUS).forward(STAIR_ENTRY - STAIR_RADIUS)
    return pen.path(spacing=1.0, width=WIDTH)


def skirt(path, material, plane):
    """Closes the space behind both edges of a road up to a plane of the hall.
    plane: (axis, value), e.g. (1, -12) down to the floor."""
    out = tk.Mesh(material)
    axis, value = plane
    for side in (-1, 1):
        edge = path.offset(side * (path.half + 0.4))
        far = edge.copy()
        far[:, axis] = value
        for a in range(0, len(path) - 1, 16):       # short pictures, see sweep
            b = min(a + 16, len(path) - 1) + 1
            p = np.concatenate([edge[a:b], far[a:b]])
            other = [k for k in range(3) if k != axis]
            along = np.concatenate([path.s[a:b]] * 2) - path.s[a]
            uv = np.stack([along, np.abs(p[:, axis] - value)], 1) / 8
            uv -= np.floor(uv.min(0))
            n = np.concatenate([path.side[a:b] * side] * 2)
            n[:, axis] = 0
            k, i = b - a, np.arange(b - a - 1)
            tri = np.stack([i, i + 1, i + k + 1, i, i + k + 1, i + k], 1)
            # Seen from the outside
            t = p[tri[0]]
            if len(other) and tk.dot(np.cross(t[1] - t[0], t[2] - t[0]), n[0]) < 0:
                tri = tri[:, ::-1]
            out.add(p, tk.unit(n), uv, tri)
    return out


def plane(material, middle_, size, up, forward):
    """A tiled side of the hall, seen from the side of up. size: multiples of 20 m."""
    m = tk.ground(max(size), (0, 0, 0), material, cells=int(max(size) / 10), tile=10)
    # Cut to a rectangle: the cells are 10 m
    p, n, uv, tri, c = m.data
    middle = p[tri].mean(1)
    keep = (np.abs(middle[:, 0]) < size[0] / 2) & (np.abs(middle[:, 2]) < size[1] / 2)
    return tk.Mesh(material).add(p, n, uv, tri[keep], c).moved(
        tk.matrix(middle_, forward, up))


def materials(t):
    n = tk.noise(256, 8, 5, 4)
    fine = tk.noise(256, 32, 3, 5)
    u, v = tk.grid(256)
    line = (np.minimum(u, 1 - u) < 0.012) | (np.minimum(v, 1 - v) < 0.012)
    for name, dark, light in (("floor", (.50, .48, .45), (.58, .56, .53)),
                              ("west", (.44, .47, .52), (.52, .55, .60)),
                              ("north", (.52, .46, .44), (.60, .54, .52))):
        a = tk.blend(dark, light, n)
        a[line] *= 0.72
        t.material(name, a, jpeg=True)
    road = tk.blend((.34, .35, .38), (.44, .45, .48), 0.5 * n + 0.5 * fine)
    a = road.copy()
    a[(np.abs(u - 0.5) < 0.012) & (v < 0.5)] = (.85, .85, .82)
    a[(np.abs(u - 0.5) > 0.47)] = (.85, .85, .82)
    t.material("road", a, jpeg=True)
    # Four treads for each picture. The steps themselves come later.
    a = tk.blend((.56, .54, .50), (.68, .66, .61), 0.5 * n + 0.5 * fine)
    a *= (0.82 + 0.18 * (v * 4 % 1.0))[..., None]
    a[v * 4 % 1.0 < 0.06] = (.30, .29, .28)
    t.material("stairs", a, jpeg=True)
    t.material("stone", tk.blend((.62, .60, .56), (.76, .74, .69), n), jpeg=True)


def build(folder=None):
    t = tk.Track(IDENT, "Penrose Descent|07 penrose descent", folder=folder, laps=3,
                 reverse="Y", music="ravenbridge_mansion.music",
                 minimap_tilt="{:g} {:g}".format(*MINIMAP_TILT))
    path, at = layout()
    length = path.length
    materials(t)

    # Only the walls pull karts towards the road. On the level nothing changes.
    # The staircase has its own surface for its tilted gravity.
    t.surface("floor")
    t.surface("stairs")
    t.surface("walls", gravity=True)
    t.surface("wall")
    on_walls = at["fold1"] - 6.0, at["floor"] + 6.0
    parts = [("floor", "road", at["floor"] + 6.0 - length, at["stairs"]),
             ("stairs", "stairs", at["stairs"], at["exit"]),
             ("floor", "road", at["exit"], on_walls[0]),
             ("walls", "road", *on_walls)]
    for surface, material, a, b in parts:
        piece = path.part(a, b)
        t.add(tk.sweep(piece, tk.across(4), material, v=4 * TREAD))
        t.collide(tk.sweep(piece, tk.across(4), surface))
    for side in (-1, 1):
        t.add(tk.sweep(path, tk.wall_profile(side, 0.9), "stone", v=4.0, u=4.0))
        t.collide(tk.sweep(path, tk.wall_profile(side, 2.4), "wall"))

    # What the road stands on
    closing = undriven_stairs(path, at)
    t.add(tk.sweep(closing, tk.across(4, -0.05), "stairs", v=4 * TREAD))
    t.add(skirt(closing, "stone", (1, BASE)))
    for a, b, plane_ in (       # 2 m longer on the walls, so that no gap is left
            (at["floor"] - length, at["west"], (1, BASE)),
            (at["west"] - 2, at["north"], (0, WEST - SLAB)),
            (at["north"] - 2, at["fold3"] + 2, (2, NORTH + SLAB)),
            (at["fold3"], at["floor"], (1, BASE))):
        t.add(skirt(path.part(a, b), "stone", plane_))

    # The hall, open to the east and south
    x, y, z = HALL
    corner = np.array([WEST - SLAB, BASE, NORTH + SLAB])
    t.add(plane("floor", corner + [x / 2, 0, -z / 2], (x, z), (0, 1, 0), (0, 0, 1)))
    t.add(plane("west", corner + [0, y / 2, -z / 2], (y, z), (1, 0, 0), (0, 0, 1)))
    t.add(plane("north", corner + [x / 2, y / 2, 0], (y, x), (0, 0, -1), (1, 0, 0)))

    t.driveline(path)
    t.check_lines([at["flight2"] + 35, at["flight4"] + 35, at["exit"] + 30,
                   at["weave"] + 45, at["north"] + 35, at["floor"] + 8])
    t.start_grid()

    t.item("item", at["corner1"] - 12, (-3.6, -1.2, 1.2, 3.6))
    t.item("item", at["flight4"] + 20, (-3, 0, 3))
    t.item("item", at["weave"] + 6, (-3.6, -1.2, 1.2, 3.6))
    t.item("item", at["back"] + 10, (-3, 0, 3))
    for name, along, lateral in (("flight2", 30, 2.5), ("flight3", 22, -2.5), ("flight3", 44, 2.5),
                                 ("weave", 60, 3.5), ("hump", 12, 3.5), ("north", 30, -3)):
        t.item("small-nitro", at[name] + along, lateral)
    t.item("big-nitro", at["hairpin"] + 32, 3.5)
    t.item("big-nitro", at["exit"] + 12, -4)
    t.item("banana", at["flight3"] + 60, (0,))
    t.item("banana", at["flight4"] + 50, (-3.5, 3.5))
    t.item("banana", at["north"] + 50, (3,))
    t.item("banana", at["exit"] + 40, (3.5,))
    t.zipper(at["flight3"] + 6)
    t.zipper(at["exit"] + 22)
    t.zipper(at["north"] + 12)

    # From the open side, so that each face has its own brightness
    t.sun((90, 160, -60), diffuse=(255, 246, 228), ambient=(118, 122, 134))
    t.sky(lambda d: tk.blend((.93, .92, .88), (.60, .68, .78),
                             np.clip(d[..., 1] * 1.2 + 0.1, 0, 1)), 256)
    t.space = (40.0, 20.0, 40.0)
    t.license("*", "2026 Robson Christie", "CC-BY-SA 4.0",
              "Made with BlenderConversionScripts/generate_penrose_descent.py")
    t.write()
    marks = ", ".join(f"{k} {v:.0f}" for k, v in at.items())
    print(f"lap {length:.0f} m, highest point {path.p[:, 1].max():.0f} m\n{marks}")
    return t


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--folder", help="other output folder, for tests")
    track = build(parser.parse_args().folder)
    tk.validate(track.dir)
