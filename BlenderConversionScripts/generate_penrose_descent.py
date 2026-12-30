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
import os
from pathlib import Path

import numpy as np

import trackkit as tk
import penrose_descent_scenery as art

IDENT = "penrose_descent"

# The staircase: 140 treads of 3 m around a square, 125 of them are driven. Each
# tread goes up by as much as each step goes down, so the square closes. Gravity is
# tilted by the angle of the treads (gravity-tilt in materials.xml), so they feel
# level, and only the steps are left: they go down all the way round.
STAIRS = 420.0
TREAD = 3.0
DRIVEN = 125 * TREAD
TILT = 4.0                  # degrees
STEP = TREAD * math.tan(math.radians(TILT))
# Karts roll on a smooth, level road. This is how far the front edge of each tread
# is above it, so the wheels are up to STEP - EDGE above the stone behind a step.
EDGE = 0.08
# The tops of the side walls go down in steps, too. Three treads share one, so that
# drivers who only see the treads from above notice them.
BLOCK, WALL_TOP = 3, 1.28
STAIR_RADIUS = 20.0
STAIR_SIDE = (STAIRS + (8 - 2 * math.pi) * STAIR_RADIUS) / 4
# From the corner that is never driven to the first tread
STAIR_ENTRY = STAIRS - DRIVEN - (math.pi / 2 - 1) * STAIR_RADIUS
STOREY = 2.9                # metres
STOREYS = round(DRIVEN / TREAD * STEP / STOREY)     # which one lap goes down

WEST, NORTH = -80.0, 190.0  # planes of the two roads on walls
FOLD = 20.0                 # radius of the bends between two faces
START_X = -36.0             # of the start straight
START_Z = 105.0             # of the lap line: room for a grid on both sides

WIDTH = 12.0
SLAB = 0.6                  # thickness of the road on the walls
BASE = -12.0                # the floor of the hall, below the road
HALL = 240.0, 140.0, 240.0  # its size, from the corner of the three faces

TRI_TURN = 30.0             # degrees, of the triangle of three beams
# Name, file, height in metres, triangles, and from which part of the height it is golden
MODELS = (("cat", "cat_sitting", 5.0, 3200, 2), ("small_cat", "cat_sitting", 5.0, 900, 2),
          ("owl", "owl", 3.4, 900, 2), ("leap", "cat_falling", 6.0, 1500, 2),
          ("rings", "armillary", 15.0, 3000, .13), ("lantern", "lantern", 3.6, 420, 2))
SOURCES = Path(os.environ.get("PENROSE_MODELS", tk.ROOT.parent / "meshy" / "penrose"))
SIGNS = 12                  # different numbers of the sign, the last one is infinity

# Track objects can't count, so a script does it: a lap counts if the player was in
# the middle of the stairs and then at their end.
SCRIPT = """// Made by generate_penrose_descent.py: the sign over the lap line counts the
// storeys which the player has gone down.
int laps = 0;
bool was_on_stairs = false;

void onStart()
{
    laps = 0;
    was_on_stairs = false;
    showStoreys(-1);
    checkStoreys();
}

void showStoreys(int before)
{
    if (before >= 0)
        Track::getTrackObject("", "storey" + before).setEnabled(false);
    Track::getTrackObject("", "storey" + laps).setEnabled(true);
}

// With several players at one screen the sign counts for the first one
int getPlayer()
{
    for (int i = 0; i < Track::getNumberOfKarts(); i++)
    {
        if (Track::getKartType(i) == 0)
            return i;
    }
    return 0;
}

bool isNear(Vec3 kart, Vec3 place)
{
    float x = kart.getX() - place.getX();
    float y = kart.getY() - place.getY();
    float z = kart.getZ() - place.getZ();
    return x * x + y * y + z * z < 14.0f * 14.0f;
}

void checkStoreys()
{
    Vec3 kart = Kart::getLocation(getPlayer());
    if (isNear(kart, Vec3(%s)))
        was_on_stairs = true;
    else if (was_on_stairs && isNear(kart,
             Track::isReverse() ? Vec3(%s) : Vec3(%s)))
    {
        was_on_stairs = false;
        if (laps < %d)
        {
            laps++;
            showStoreys(laps - 1);
        }
    }
    Utils::setTimeout("checkStoreys", 0.1f);
}
"""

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


def coping(k):
    """Height of the side walls of the stairs above the road, after k treads."""
    return WALL_TOP - STEP * (BLOCK - k % BLOCK)


def stairs(path, start, count, materials_, cut=None):
    """Treads, steps and stepped walls on both sides of a level road, from metre
    start. materials_: of treads, steps and walls. cut: points to numbers, where
    they are below 0 nothing is built."""
    tread, riser, wall = (tk.Mesh(m) for m in materials_)
    posts = tk.Mesh("plain")
    angle = math.radians(TILT)
    cos, sin = math.cos(angle), math.sin(angle)
    rows = np.array([0.0, 0.5, 1.0])
    low = EDGE - STEP

    def strip(mesh, frames, lines, uv, normal=None, v=(0.0, 1.0)):
        """Faces between lines of (lateral, height) that go along the tread. uv: for
        each face the picture coordinates u of its two lines. v: at its front and back."""
        for (a, b), t in zip(zip(lines, lines[1:]), uv):
            p = np.array([[f[0] + f[1] @ (x, h + y, 0) for x, y in (a, b)]
                          for f, h in frames]).reshape(-1, 3)
            i = np.arange(len(rows) - 1) * 2
            tri = np.concatenate([np.stack([i, i + 2, i + 3], 1), np.stack([i, i + 3, i + 1], 1)])
            n = np.cross(p[2] - p[0], p[3] - p[0]) if normal is None else normal
            coordinates = [[u, v[1] + (v[0] - v[1]) * f] for f in rows for u in t]
            mesh.add(p, np.broadcast_to(tk.unit(n), p.shape), coordinates, tri)

    for k in range(count):
        at = [path.frame(start + (k + f) * TREAD) for f in rows]
        frames = [(f, low + STEP * r) for f, r in zip(at, rows)]
        half = float(np.interp(start + k * TREAD, path.s, path.half))
        side, up, ahead = at[1][1].T
        across = np.linspace(-half, half, 5)
        strip(tread, frames, [(x, 0.0) for x in across],
              [(i / 4, (i + 1) / 4) for i in range(4)], up * cos - ahead * sin,
              (k % 2 / 2, (k % 2 + 1) / 2))
        # The step down to the next tread, which looks forwards
        position, m = at[-1]
        for a, b in zip(across, across[1:]):
            corners = [position + m @ (x, y, 0) for x, y in ((b, EDGE), (a, EDGE), (a, low), (b, low))]
            u, w = (b / half + 1) / 2, (a / half + 1) / 2
            riser.quad(*corners, uv=((u, 0), (w, 0), (w, 1), (u, 1)))
        # Walls: their tops are level for the driver, too
        c = coping(k + .5) - STEP / 2 - low
        for sign in (-1, 1):
            a, b = half, half + 0.5
            profile = [(sign * x, y) for x, y in ((a, -0.3), (a, c), (b, c), (b, -0.3))]
            strip(wall, frames, profile[::sign], [(0, .41), (.41, .59), (.59, 1)])
            if k % BLOCK < BLOCK - 1 and k < count - 1:
                continue
            top = coping(k + .5) + STEP / 2
            corners = [(b, top), (a, top), (a, top - BLOCK * STEP - 0.02), (b, top - BLOCK * STEP - 0.02)]
            corners = [position + m @ (sign * x, y, 0) for x, y in
                       (corners if sign > 0 else [corners[i] for i in (1, 0, 3, 2)])]
            wall.quad(*corners, uv=((.42, 0), (.58, 0), (.58, .2), (.42, .2)))
            if k // BLOCK % 2:      # plumb posts, with a ball on each
                upright = tk.matrix(at[-1][0] + m @ (sign * (half + 0.3), WALL_TOP - .9, 0) - ahead * 0.4,
                                    ahead * cos + up * sin, up * cos - ahead * sin)
                posts.join(post(0).moved(upright))
    return [m if cut is None else art.clipped(m, cut) for m in (tread, riser, wall, posts)]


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
            away = np.abs(p[:, axis] - value)
            uv = np.stack([along / 8, 1 - away / 12 if material == "arcade" else away / 8], 1)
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


def numbers():
    """The picture with all numbers of the sign: storeys that the player has gone
    down, and up for those who drive the other way round."""
    texts = [str(k * STOREYS) for k in range(SIGNS - 1)] + ["\u221e"]
    rows = []
    for front in ("\u2212", "+"):
        for k, text in enumerate(texts):
            rows.append(tk.text_picture((front if k else "") + text, 256, 128, art.INK,
                                        (.92, .88, .77), font="title", fill=.8))
    return np.concatenate([np.concatenate(rows[i::4], 1) for i in range(4)])


def storey_sign(t, path):
    """A gate over the lap line. Its number changes each time the player leaves the
    stairs, see SCRIPT."""
    m = path.matrix(0)
    stone, plain = tk.Mesh("stone"), tk.Mesh("plain")
    for x in (-7.9, 7.9):
        stone.join(tk.box((1.8, 18, 1.8), (x, BASE, 0), tile=4, faces="lrfb", max_edge=5))
        for y, w, h in ((5.0, 2.3, .5), (8.6, 2.5, .6), (9.2, 1.9, .5)):
            plain.join(tk.box((w, h, w), (x, y, 0), tile=2))
    stone.join(tk.box((14, 3.1, 1.2), (0, 5.5, 0), tile=4, max_edge=5))
    for y in (5.3, 8.6):
        plain.join(tk.box((14, 0.45, 1.7), (0, y, 0), tile=2, max_edge=5))
    t.add(stone.moved(m), plain.moved(m))
    for x in (-7.9, 7.9):
        statue(t, "owl", m @ tk.matrix((x, 9.6, 0)), 1.1)
    for x in (-7.9, 7.9):
        for z, f in ((-.95, 1), (.95, -1)):
            t.add(*art.place_all(art.flag(0, 1.5, 3.6), m @ tk.matrix((x, 4.9, z), (0, 0, f))))
    t.add(tk.sweep(path.part(-.8, .8), [(-.93, 0, .02), (0, 0, .02), (.93, 0, .02)], "line", v=1.6))
    text = tk.Mesh("board").join(tk.panel(8.4, 1.9).moved(tk.matrix((-2.75, 6.2, 0))))
    t.add(tk.Mesh("board").join(*(
        text.moved(tk.matrix((0, 0, z), (0, 0, f))) for z, f in ((-0.65, 1), (0.65, -1)))).moved(m))
    for k in range(SIGNS):
        number = tk.Mesh("storeys")
        for side, z, f in ((0, -0.65, 1), (1, 0.65, -1)):     # down, and up for those who go back
            i = side * SIGNS + k
            x, y = i // 4 / 6, i % 4 / 4
            uv = ((x, y), (x + 1 / 6, y), (x + 1 / 6, y + 1 / 4), (x, y + 1 / 4))
            number.join(tk.panel(5.5, 1.9, uv=uv).moved(
                tk.matrix((0, 0, z), (0, 0, f)) @ tk.matrix((4.2, 6.2, 0))))
        file = t.model(f"storey{k}", number.moved(m))
        t.animate(file, id=f"storey{k}", **{"if": "false"})


def statue(t, name, matrix, scale=1.0):
    """A copy of one of the models. It becomes a part of the scenery, which is faster
    than an object of its own."""
    m = matrix.copy()
    m[:3, :3] = m[:3, :3] * scale
    t.add(*art.place_all(t.statues[name], m))


def load_models(t):
    """The models which were made with Meshy. Their files are not in the repository."""
    t.statues = {"tree": art.apple_tree(np.random.default_rng(1)),
                 "far_tree": art.apple_tree(np.random.default_rng(1), False)}
    for name, file, size, polygons, split in MODELS:
        glb = SOURCES / f"{file}.glb"
        if not glb.exists():
            raise SystemExit(f"{glb} is missing. Set PENROSE_MODELS to the folder with the models.")
        mesh, _, _ = tk.glb_to_mesh(glb, size=size, axis="y", polygons=polygons, turn=180)
        p, n, _, tri, _ = mesh.data
        # They have no picture of their own: they get the lines of the stone from
        # the side to which each triangle looks. What is low is a bit darker.
        p, n, tri = p[tri].reshape(-1, 3), n[tri].reshape(-1, 3), np.arange(tri.size).reshape(-1, 3)
        side = np.repeat(np.abs(n.reshape(-1, 3, 3).sum(1)).argmax(1), 3)
        uv = np.choose(side[:, None], (p[:, [2, 1]], p[:, [0, 2]], p[:, [0, 1]])) * 5 / size
        shade = np.clip(.72 + .22 * n[:, 1] + .12 * p[:, 1] / size, .5, 1)
        color = np.outer(shade, np.ones(3))
        high = p[tri].mean(1)[:, 1] > split * size
        parts = [tk.Mesh("plain").add(p, n, uv, tri[~high], color)]
        if name == "lantern":
            parts = [tk.Mesh("dark").add(p, n, uv, tri, color),
                     tk.cylinder(.070 * size, .115 * size, "glass", 6, top=.096 * size).moved(
                         tk.matrix((0, .585 * size, 0)))]
        elif high.any():
            parts.append(tk.Mesh("gold").add(p, n, uv, tri[high], color))
        t.statues[name] = parts


def post(kind):
    """Stands on the walls beside the road: a ball, a pyramid or a cone for the
    three directions of gravity."""
    m = tk.box((0.62, 1.35, 0.62), (0, -0.1, 0), "plain", 2, "lrfb")
    m.join(tk.box((0.76, 0.12, 0.76), (0, 1.2, 0), tile=2))
    top = (tk.sphere(.32, segments=8, rings=5).moved(tk.matrix((0, 1.6, 0))),
           tk.cylinder(.46, .75, segments=4, top=0).moved(tk.turned((0, 1.32, 0), 45)),
           tk.cylinder(.36, .8, segments=8, top=0).moved(tk.matrix((0, 1.32, 0))))[kind]
    return m.join(top)


def edges(t, path, at):
    """Walls, posts and lanterns beside the road. Their colour tells the direction of
    gravity, and stripes on the outer side of a bend show it from far away."""
    middle = lambda a, b: (at[a] + at[b]) / 2
    faces = [("red", 0, at["exit"], middle("fold1", "west")),
             ("teal", 1, middle("fold1", "west"), middle("fold2", "north")),
             ("ochre", 2, middle("fold2", "north"), middle("fold3", "floor")),
             ("red", 0, middle("fold3", "floor") - path.length, at["stairs"])]
    lamps = 0
    for color, kind, a, b in faces:
        piece = path.part(a, b)
        turn = tk.dot(np.cross(piece.t[:-1], piece.t[1:]), piece.up[:-1]) / np.diff(piece.s)
        for side in (-1, 1):
            q = [(1, 0, -.3), (1, 0, .9), (1, .5, .9), (1, .5, -.3)]
            q = q if side > 0 else [(-1, -x, y) for _, x, y in q[::-1]]
            bend = turn * -side > 1 / 60
            for k in range(1, 4):
                bend[k:] |= bend[:-k]
                bend[:-k] |= bend[k:]
            for name, mask in ((f"edge_{color}", ~bend), (f"edge_{color}_bend", bend)):
                t.add(tk.sweep(piece, q, name, v=4.0, mask=mask))
        for k, s in enumerate(np.arange(a + 5, b - 2, 12.0)):
            for side in (-1, 1):
                m = path.matrix(s, side * (WIDTH / 2 + .25))
                t.add(post(kind).moved(m))
                if (k + (side > 0) * 2) % 4 == 0 and abs(s) > 12:
                    statue(t, "lantern", m @ tk.matrix((0, 1.3, 0)))
                    lamps += 1
    for k in range(3, round(DRIVEN / TREAD), 14):      # they lean with gravity on the stairs
        side = 1 if k // 14 % 2 else -1
        m = path.matrix(at["stairs"] + (k + .5) * TREAD, side * (WIDTH / 2 + .28))
        angle = math.radians(TILT)
        up = m[:3, 1] * math.cos(angle) - m[:3, 2] * math.sin(angle)
        ahead = m[:3, 2] * math.cos(angle) + m[:3, 1] * math.sin(angle)
        statue(t, "lantern", tk.matrix(m[:3, 3] + up * (coping(k + .5) - .05), ahead, up))
        lamps += 1
    return lamps


class Site:
    """Puts buildings on the three faces, and leaves out what would stand in the
    way of karts and cameras."""
    UP = {"floor": (0, 1, 0), "west": (1, 0, 0), "north": (0, 0, -1)}

    def __init__(self, t, path):
        self.t, self.path = t, path.resampled(3.0)
        self.used = []          # (face, u, v, radius)
        self.left_out = 0

    @staticmethod
    def point(face, u, v, lift=0.0):
        """u, v: x and z on the floor, y and z on the west wall, x and y on the north
        wall. lift: metres above that face."""
        return np.array({"floor": (u, BASE + lift, v), "west": (WEST - SLAB + lift, u, v),
                         "north": (u, v, NORTH + SLAB - lift)}[face], float)

    def stand(self, face, u, v, looks, lift=0.0):
        """Matrix of something that stands on a face, its front looks to looks."""
        return tk.matrix(self.point(face, u, v, lift), -np.asarray(looks, float), self.UP[face])

    def hang(self, face, u, v, up, lift=0.0):
        """Matrix of something on a wall, for another direction of gravity."""
        return tk.matrix(self.point(face, u, v, lift), -np.asarray(self.UP[face], float), up)

    def free(self, parts, height=9.0, margin=1.2):
        points = []
        for m in parts:
            p, _, _, tri, _ = m.data
            q = p[tri]
            n = int(np.clip(np.abs(q - np.roll(q, 1, 1)).max() / 3, 1, 8))
            for i in range(n + 1):
                for j in range(n + 1 - i):
                    points.append((q * (np.array([i, j, n - i - j]) / n)[:, None]).sum(1))
        points = np.unique(np.round(np.concatenate(points), 1), axis=0)
        close = np.zeros(len(points), bool)
        for k in range(0, len(points), 4000):
            s, side, up = self.path.nearest(points[k:k + 4000])
            close[k:k + 4000] = (np.abs(side) < WIDTH / 2 + margin) & (up > -.5) & (up < height)
        return not close.any()

    def add(self, parts, matrix=None, name="", check=True):
        if matrix is not None:
            parts = art.place_all(parts, matrix)
        if check and not self.free(parts):
            self.left_out += 1
            if name:
                print(f"left out, it is in the way: {name}")
            return False
        self.t.add(*parts)
        return True

    def reserve(self, face, u, v, radius):
        self.used.append((face, u, v, radius))

    def town(self, face, box, step, height, accent, seed, looks=None, fill=1.0, size=(7, 12), roof=None):
        """Houses in a rectangle (u0, v0, u1, v1). height: function of u and v."""
        rng = np.random.default_rng(seed)
        for u in np.arange(box[0] + step / 2, box[2], step):
            for v in np.arange(box[1] + step / 2, box[3], step):
                a, b = u + rng.uniform(-.14, .14) * step, v + rng.uniform(-.14, .14) * step
                w, d = rng.uniform(*size, 2)
                r = max(w, d) * .62
                go = rng.random() < fill
                h = height(a, b) * rng.uniform(.75, 1.2)
                if not go or h < 5 or any(f == face and math.hypot(a - x, b - y) < r + q for f, x, y, q in self.used):
                    continue
                up = np.array(self.UP[face], float)
                ways = [x for x in np.concatenate([np.eye(3), -np.eye(3)]) if abs(x @ up) < .5]
                front = np.asarray(looks, float) if looks is not None else ways[rng.integers(4)]
                place = self.point(face, a, b)
                near = np.linalg.norm(self.path.p - place, axis=1).min() < 28
                parts = art.house(rng, w, d, h, accent, roof, near)
                if self.add(parts, self.stand(face, a, b, front)):
                    self.reserve(face, a, b, r)


def scenery(t, path, at):
    """The hall and what stands in it. On each face people walk another way up, so
    its houses, doors and trees do, too."""
    site = Site(t, path)
    rng = np.random.default_rng(11)
    X, Y, Z = np.eye(3)
    x, y, z = HALL
    low = np.array([WEST - SLAB, BASE, NORTH + SLAB])
    court = STAIR_SIDE / 2      # middle of the staircase, x and z

    # The three faces: one tiling each, with its middle where it can be seen
    floor = art.penrose_floor("floor", 5.0, (low[0], low[2] - z, low[0] + x, low[2]), (court, court), cuts=1)
    t.add(floor.moved(tk.matrix((0, BASE, 0))))
    west = art.penrose_floor("west", 5.0, (-low[2], -(BASE + y), z - low[2], -BASE), (-100, -62), 18)
    t.add(west.moved(tk.matrix((low[0], 0, 0), (0, -1, 0), X)))
    north = art.penrose_floor("north", 5.0, (low[0], BASE, low[0] + x, BASE + y), (20, 68), 9)
    t.add(north.moved(tk.matrix((0, 0, low[2]), Y, -Z)))

    # ---- The two open sides: great arcades, each arch has another sky ----
    end = low[2] - z            # z of the southern side
    site.add(art.window_bay(60, 78, 46, 38, 0, 6, "night"), tk.matrix((-36, BASE, end), -Z), "great window")
    for k, (sky_, turned) in enumerate(((1, 0), (0, 1), (3, 0), (2, 0), (1, 1))):
        site.add(art.window_bay(30, 62, 19, 34, sky_, 5, upside_down=turned),
                 tk.matrix((24 + 30 * k, BASE, end), -Z), "southern arcade")
    site.add([tk.box((15, 62, 5), tile=4, faces="b", max_edge=8).using("stone"),
              *art.opening(1, 5, 11, .6)], tk.matrix((1.5, BASE, end), -Z))
    east = low[0] + x
    for k, (sky_, turned) in enumerate(((3, 0), (0, 0), (2, 1), (1, 0), (0, 1), (3, 1), (2, 0))):
        site.add(art.window_bay(30, 62, 19, 34, sky_, 5, upside_down=turned),
                 tk.matrix((east, BASE, -5 + 30 * k), X), "eastern arcade")
    for place in (*(tk.matrix((9 + 30 * k, BASE, end + 2.6), -Z) for k in range(6)),
                  *(tk.matrix((east - 2.6, BASE, -20 + 30 * k), X) for k in range(8))):
        t.add(*art.place_all(art.flag(0, 4.6, 15), place @ tk.matrix((0, 45, -.4))))
    for k in range(5):
        statue(t, ("small_cat", "owl")[k % 2], tk.matrix((9 + 30 * k, BASE + 62, end), -Z), 2.2)
        statue(t, ("owl", "small_cat")[k % 2], tk.matrix((east, BASE + 62, 10 + 30 * k), X), 2.2)
    for u, v in ((east - 4, end + 4), (low[0] + 7, end + 5)):      # towers at their ends
        tower(t, tk.matrix((u, BASE, v)), 10, (30, 22, 18), accent=0)

    # ---- The court of the staircase: a tower, and on it the golden crystal ----
    m = tk.matrix((court, BASE, court))
    top = tower(t, m, 15, (22, 15, 11), accent=None, steps=True)
    t.model("crystal", art.quasicrystal(6.5))
    t.animate(f"{IDENT}_crystal.spm", m[:3, 3] + [0, top + 8.5, 0], (18, 0, 0),
              curves={"RotY": [(0, 0), (40, 360)]})
    site.reserve("floor", court, court, 26)
    wall = art.arch_wall(9.2, 13.5, 6, 6.5, 1.6, segments=8)
    for k in range(16):         # a ring of arches around it
        a = 2 * math.pi * (k + .5) / 16
        out = np.array([math.sin(a), 0, math.cos(a)])
        t.add(wall.moved(m @ tk.matrix(out * 23, -out)))
    t.add(art.ring(16, 24, .8, 13.5).moved(m))

    # ---- Impossible triangles ----
    # One is made of straight beams. It is whole only for those who wait at the start.
    t.add(*art.real_triangle(path.at(-9, 0, 2.2), path.at(60, 0, 15.5), 96, 25, 5.2, TRI_TURN))
    # The others are plates that the stairs lead through
    for name, along in (("flight1", at["stairs"] + 22), ("flight3", at["flight3"] + 50)):
        m = path.matrix(along) @ tk.matrix((0, 7.6, 0))
        site.add(art.flat_triangle(8.2, 2.7, 2.4), m, name)
    for name, along in (("west", at["weave"] + 24), ("north", at["north"] + 26), ("down", at["back"] + 22)):
        portal(t, path.matrix(along), {"west": 1}.get(name, 2))

    # ---- Landmarks on the walls ----
    # Portal at the end of the first stairs, for those who walk on the floor
    m = site.hang("north", 4, BASE, Y)
    site.add([*art.window_bay(34, 40, 17, 18, 1, 5)], m @ tk.matrix((0, 0, -2.4)), "northern portal")
    site.add(art.flight(20, 24, .6, .6), m @ tk.matrix((0, 0, -17)))
    site.reserve("floor", 4, NORTH - 10, 22)
    site.reserve("north", 4, 8, 26)
    # Round window
    rose(t, site.hang("north", 100, 62, Y))
    site.reserve("north", 100, 62, 26)
    # A cat sits in the hairpin of the north wall, trees around it
    statue(t, "cat", site.stand("north", 9, 68, -X), 3.5)
    for u in (-16, -8):
        statue(t, "tree", site.stand("north", u, 68 + (3 if u > 20 else 0), X), 1.25)
    site.reserve("north", 6, 68, 24)
    # Sphere of rings above the climb on the west wall
    m = site.stand("west", 100, 62, Z)
    site.add([art.ring(12, 9, 3.0, 0), art.ring(12, 7.4, 2.0, 3.0)], m, "pedestal")
    statue(t, "rings", m @ tk.matrix((0, 5, 0)), 1.0)
    site.reserve("west", 100, 62, 13)
    for u, v in ((72, 6), (112, 160), (60, 176)):
        statue(t, "leap", site.stand("west", u, v, -Z), 1.2)
        site.reserve("west", u, v, 5)

    # ---- Stairs from face to face. Their steps are as high as deep, so people use
    # them with two directions of gravity ----
    for face, u, v, up, n, w in (("west", BASE, 24, Y, 26, 7), ("west", BASE, 120, Y, 34, 8),
                                 ("west", BASE, -34, Y, 40, 8), ("north", 60, BASE, Y, 44, 10),
                                 ("north", 130, BASE, Y, 30, 8), ("north", -62, BASE, Y, 38, 8)):
        run = .55
        m = site.hang(face, u, v, up)
        if site.add(art.flight(n, w, run, run), m @ tk.matrix((0, 0, -n * run)), f"stairs {face} {u} {v}"):
            r = w * .7
            site.reserve("floor", *((WEST + n * run / 2, v) if face == "west" else (u, NORTH - n * run / 2)), n * run / 2 + 2)
            site.reserve(face, *((n * run / 2 + BASE, v) if face == "west" else (u, n * run / 2 + BASE)), n * run / 2 + 2)
    for u, n in ((34, 30), (70, 34), (118, 26)):        # between the two walls
        m = tk.matrix((WEST - SLAB, u, NORTH + SLAB), Z, X) @ tk.matrix((0, 0, -n * .55))
        if site.add(art.flight(n, 7, .55, .55), m, f"stairs in the corner {u}"):
            site.reserve("west", u, NORTH - n * .27, n * .3 + 2)
            site.reserve("north", WEST + n * .27, u, n * .3 + 2)

    # ---- Balconies and doors for those who walk another way up ----
    for face, places in (("west", ((36, 70), (36, 84), (36, 98), (50, 112), (24, 150), (40, 150), (64, 128), (64, 150), (80, 28), (80, 44), (96, 20), (110, 100))),
                         ("north", ((-60, 40), (-60, 56), (-62, 70), (-12, 30), (24, 40), (44, 44), (44, 60), (44, 76), (60, 100), (76, 100), (-20, 104), (0, 104), (20, 104), (62, 30), (76, 24)))):
        for k, (u, v) in enumerate(places):
            other = X if face == "north" else Z
            up = (Y, other, Y, -other)[k % 4]
            if site.add(art.balcony(4.4, 2.2, (0, 1, 2)[k % 3]), site.hang(face, u, v, up)):
                site.reserve(face, u, v, 3.2)

    # ---- Towns ----
    here = lambda a, b: lambda u, v: a + b * (.5 + .5 * math.sin(u * .13 + v * .09))
    site.town("floor", (-79, 38, -45, 168), 15, here(20, 13), 0, 1, X)
    site.town("floor", (-79, -44, -46, 12), 15, here(8, 3), 0, 2)
    site.town("floor", (-24, 132, 156, 188), 16, lambda u, v: 14 + (v - 130) * .42, 0, 3, -Z)
    site.town("floor", (124, -20, 154, 130), 15, here(15, 8), 0, 4, -X)
    site.town("floor", (28, -46, 122, -10), 16, here(13, 9), 0, 5, Z)
    site.town("west", (100, -46, 127, 84), 14, here(11, 10), 1, 6)
    site.town("west", (30, -44, 98, 14), 15, here(8, 8), 1, 7, fill=.7)
    site.town("west", (26, 52, 92, 176), 15, here(8, 8), 1, 8, fill=.75)
    site.town("west", (108, 84, 127, 188), 14, here(9, 9), 1, 9)
    site.town("north", (-60, 102, 156, 127), 14, here(10, 10), 2, 10)
    site.town("north", (44, 20, 156, 100), 16, here(9, 9), 2, 12, fill=.7)
    site.town("north", (-78, 0, -46, 78), 15, here(8, 6), 2, 13, fill=.6)

    # ---- Trees with apples: they fall three ways here ----
    count, near = 0, []
    for face, box, step in (("floor", (-28, 40, -8, 128), 12), ("floor", (10, 10, 104, 104), 15),
                            ("west", (28, 10, 124, 180), 13), ("north", (-50, 8, 150, 124), 14)):
        for u in np.arange(box[0], box[2], step):
            for v in np.arange(box[1], box[3], step):
                a, b = u + rng.uniform(-3, 3), v + rng.uniform(-3, 3)
                m = site.stand(face, a, b, X if face != "west" else Z)
                away = np.linalg.norm(site.path.p - m[:3, 3], axis=1).min()
                # The road is high above the floor, so trees beside it stand on pillars
                pillar = face == "floor" and away < 26
                ground, m = m, m @ tk.matrix((0, 11.4 if pillar else 0, 0))
                if any(f == face and math.hypot(a - p, b - q) < r + 2 for f, p, q, r in site.used):
                    continue
                if site.free([tk.box((5, 7, 5)).moved(m)]):
                    size = rng.uniform(1.0, 1.5)
                    if pillar:
                        t.add(*art.place_all([
                            tk.box((3.2, 11, 3.2), tile=4, faces="lrfb", max_edge=6).using("stone"),
                            tk.box((4.2, .7, 4.2), (0, 10.3, 0), "plain", 2),
                            tk.box((5.2, .5, 5.2), (0, 10.9, 0), "plain", 2)], ground))
                    away = np.linalg.norm(site.path.p - m[:3, 3], axis=1).min()
                    statue(t, "tree" if away < 24 else "far_tree", m, size)
                    if away < 15:
                        near.append((face, m, size))
                    site.reserve(face, a, b, 3)
                    count += 1
    falling_apples(t, near)
    print(f"{count} trees, {site.left_out} things left out")


def falling_apples(t, trees):
    """Now and then an apple falls from a tree beside the road, down for its tree."""
    model = t.model("apple", tk.sphere(.30, "apple", 10, 7))
    for face in ("floor", "west", "north"):
        for k, (_, m, size) in enumerate([x for x in trees if x[0] == face][::2][:6]):
            high = m[:3, 3] + m[:3, :3] @ (1.0 * size, 3.4 * size, -1.0 * size)
            fall = 3.1 * size
            wait = 1.2 + k * .7
            time = math.sqrt(2 * fall / 9.8)
            steps = [(0.0, 0.0), (wait, 0.0)]
            steps += [(wait + time * f, fall * f * f) for f in (.25, .5, .75, 1)]
            steps += [(wait + 3.0, fall), (wait + 3.04, 0.0), (8.5, 0.0)]
            axis = int(np.abs(m[:3, 1]).argmax())
            t.animate(model, high, curves={f"Loc{'XYZ'[axis]}": [
                (s, high[axis] - d * m[axis, 1]) for s, d in steps]})


def tower(t, m, radius, storeys, accent=0, steps=False):
    """A tower of eight sides, each storey smaller than the last. Returns its height."""
    y, r, sides = 0.0, radius, 8
    parts = []
    for k, h in enumerate(storeys):
        width = 2 * r * math.tan(math.pi / sides)
        hole = width * .56
        up = tk.matrix((0, y, 0))
        parts += art.place_all(art.drum(sides, r, h, hole, h * .82 - hole / 2, 1.6), up)
        # Dark inside, so that nobody looks through the back of the walls
        parts.append(tk.cylinder(r - 2.6, h, "dark", 8, tile=4).moved(up))
        parts.append(art.ring(sides, (r + 1.4) / math.cos(math.pi / sides), .9, h - .4).moved(up))
        y += h + .5
        q = [(math.sin(a) * (r + 1.2) / math.cos(math.pi / 8), y, math.cos(a) * (r + 1.2) / math.cos(math.pi / 8))
             for a in 2 * math.pi * (np.arange(sides + 1) + .5) / sides]
        parts.append(art.railing(q, 1.2))
        if steps and k == 0:            # stairs around the lowest storey
            for i in range(8):
                a = 2 * math.pi * i / sides
                out = np.array([math.sin(a), 0, math.cos(a)])
                along = np.array([math.cos(a), 0, -math.sin(a)])
                f = art.flight(10, 2.6, .5, width / 10.5)
                parts += art.place_all(f, tk.matrix(out * (r + 1.6) - along * width / 2 + [0, i % 4 * 5.0, 0], along))
        r *= .70
    if accent is not None:
        a = np.radians(np.linspace(0, 90, 7))
        r /= .70
        dome = tk.lathe([(math.cos(b) * r * 1.02, math.sin(b) * r * 1.15) for b in a], "dome", 16, 10, 4)
        parts.append(dome.moved(tk.matrix((0, y - .4, 0))).tinted((art.RED, art.TEAL, art.OCHRE)[accent]))
        parts.append(tk.cylinder(.4, 6, "gold", 6, top=.05).moved(tk.matrix((0, y + r * 1.1, 0))))
    t.add(*art.place_all(parts, m))
    return y


def portal(t, m, color):
    """A gate on a road that runs on a wall, with a small impossible triangle."""
    parts = []
    for x in (-8.0, 8.0):
        parts.append(tk.box((2.2, 11, 2.2), (x, -1, 0), "stone", 4, "lrfb", max_edge=4))
        for y, w, h in ((0, 2.7, .8), (9.6, 2.8, .7), (10.3, 2.3, .5)):
            parts.append(tk.box((w, h, w), (x, y, 0), "plain", 2))
        parts.append(tk.cylinder(.9, 2.2, "plain", 4, top=0).moved(tk.turned((x, 10.8, 0), 45)))
        for f in (1, -1):
            parts += art.place_all(art.flag(color, 1.7, 5.2), tk.matrix((x, 8.8, -1.15 * f), (0, 0, f)))
    parts.append(tk.box((13.8, 1.2, 1.4), (0, 8.2, 0), "stone", 4, max_edge=4))
    parts += art.place_all(art.flat_triangle(1.7, .85, .8), tk.matrix((0, 12.6, 0)))
    t.add(*art.place_all(parts, m))


def rose(t, m):
    """A round window with the galaxy, framed by a ring with ten bars."""
    a = np.linspace(0, 2 * math.pi, 41)
    r = 19.0
    p = np.stack([np.sin(a) * r, np.cos(a) * r, 0 * a - .1], 1)
    uv = np.stack([.875 + np.sin(a) * .122, .37 - np.cos(a) * .27], 1)
    glass = tk.Mesh("skies")
    for f0, f1 in ((0, .5), (.5, 1)):
        i = np.arange(40)
        q = np.concatenate([p * [f0, f0, 1], p * [f1, f1, 1]])
        c = np.array([.875, .37])
        w = np.concatenate([c + (uv - c) * f0, c + (uv - c) * f1])
        glass.add(q, (0, 0, -1), w, np.concatenate([np.stack([i, i + 41, i + 42], 1), np.stack([i, i + 42, i + 1], 1)]))
    parts = [glass, tk.torus(r + .6, 1.3, "plain", 40, 8, 4), tk.torus(r * .52, .5, "plain", 30, 6, 4),
             tk.torus(r + 3.2, .7, "gold", 40, 6, 4)]
    bar = tk.box((.8, r * .48, .8), (0, r * .52, 0), "plain", 2, "lrb", max_edge=5)
    for k in range(10):
        turn = np.eye(4)
        c, s = math.cos(k * math.pi / 5), math.sin(k * math.pi / 5)
        turn[:2, :2] = [[c, s], [-s, c]]
        parts.append(bar.moved(turn))
    t.add(*art.place_all(parts, m))


def build(folder=None):
    t = tk.Track(IDENT, "Penrose Descent|07 penrose descent", folder=folder, laps=3,
                 reverse="Y", music="ravenbridge_mansion.music",
                 minimap_tilt="{:g} {:g}".format(*MINIMAP_TILT))
    path, at = layout()
    length = path.length
    art.materials(t, numbers())
    load_models(t)

    # Only the walls pull karts towards the road. On the level nothing changes.
    # The staircase has its own surface for its tilted gravity.
    t.surface("floor")
    t.surface("stairs", gravity_tilt=TILT)
    t.surface("walls", gravity=True)
    t.surface("wall")
    on_walls = at["fold1"] - 6.0, at["floor"] + 6.0
    parts = [("floor", "road", at["floor"] + 6.0 - length, at["stairs"]),
             ("stairs", "stairs", at["stairs"], at["exit"]),
             ("floor", "road", at["exit"], on_walls[0]),
             ("walls", "road", *on_walls)]
    for surface, material, a, b in parts:
        piece = path.part(a, b)
        if material != "stairs":
            t.add(tk.sweep(piece, tk.across(4), material, v=24.0))
        t.collide(tk.sweep(piece, tk.across(4), surface))
    edges(t, path, at)
    # The upper part, which isn't seen, leans over the road: karts that are pushed
    # against a wall sometimes roll up on it, and got over a straight one.
    for side in (-1, 1):
        lean = [(1, 0, -.4), (1, 0, 1.3), (1, -.5, 3.4), (1, .4, 3.0), (1, .4, -.4)]
        lean = lean if side > 0 else [(-1, -x, y) for _, x, y in lean[::-1]]
        t.collide(tk.sweep(path, lean, "wall"))

    # What the road stands on
    closing = undriven_stairs(path, at)
    stone = "tread", "riser", "edge_red"
    t.add(*stairs(path, at["stairs"], round(DRIVEN / TREAD), stone))
    t.add(*stairs(closing, 0.0, round((STAIRS - DRIVEN) / TREAD), stone,
                  lambda p: np.abs(path.nearest(p)[1]) - WIDTH / 2 - 0.4))
    t.add(skirt(closing, "arcade", (1, BASE)))
    for a, b, plane_ in (       # 2 m longer on the walls, so that no gap is left
            (at["floor"] - length, at["west"], (1, BASE)),
            (at["west"] - 2, at["north"], (0, WEST - SLAB)),
            (at["north"] - 2, at["fold3"] + 2, (2, NORTH + SLAB)),
            (at["fold3"], at["floor"], (1, BASE))):
        t.add(skirt(path.part(a, b), "arcade" if plane_[0] == 1 else "stone", plane_))

    scenery(t, path, at)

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
    stair_pad = t.pads.pop().using("zipper_stairs")
    t.zipper(at["exit"] + 22)
    t.zipper(at["north"] + 12)
    # Karts touch the zipper instead of the road, so it needs the same gravity. The
    # one on the stairs gets its own material for that.
    file, on_stairs = t.textures["zipper"], f"{IDENT}_zipper_stairs.png"
    line = t.materials[file]
    t.materials[file] = line.replace("<material ", '<material has-gravity="Y" ', 1)
    t.materials[on_stairs] = line.replace(file, on_stairs).replace(
        "<material ", f'<material gravity-tilt="{TILT}" ', 1)
    t.textures["zipper_stairs"], t.files[on_stairs] = on_stairs, t.files[file]
    t.statics.append(f'    <static-object model="{t.model("zipper_stairs", stair_pad)}" '
                     'xyz="0 0 0" hpr="0 0 0" interaction="ghost-texture"/>')

    storey_sign(t, path)
    t.files["scripting.as"] = SCRIPT % (*(tk.fmt(path.at(s)).replace(" ", ", ") for s in (
        at["flight3"] + 30, at["stairs"] - 5, at["exit"] + 5)), SIGNS - 1)

    # From the open side, so that each face has its own brightness
    t.sun((90, 160, -60), diffuse=(236, 220, 194), ambient=(116, 122, 140))
    t.sky(art.sky, 1024)
    t.space = (40.0, 20.0, 40.0)
    owner = "to be stated by the owner"
    t.license("*", "2026 Robson Christie", owner,
              "Procedural: made with BlenderConversionScripts/generate_penrose_descent.py")
    t.license("*_v_plain_*.spm, *_v_dark_*.spm, *_v_gold_*.spm",
              "2026 Robson Christie; the statues of cats and owls, the lanterns and the sphere "
              "of rings in them were created with Meshy (https://www.meshy.ai)",
              "CC-BY 4.0, unless the Meshy plan of the owner gives him the rights "
              "(plan to be stated by the owner)",
              "Shapes generated with Meshy AI in December 2026, from texts. Their pictures and "
              "everything else in these files are procedural, as above.")
    t.license("screenshot.jpg", "2026 Robson Christie", owner,
              "Picture taken in the game, December 2026")
    # What there is only little of doesn't need small pieces
    few = ("flags", "gold", "glass", "skies", "apple", "rail", "dome", *art.TRI)
    t.visual = [(art.near_zero(m), 200.0 if m.material in few else chunk) for m, chunk in t.visual]
    t.write()
    marks = ", ".join(f"{k} {v:.0f}" for k, v in at.items())
    print(f"lap {length:.0f} m, highest point {path.p[:, 1].max():.0f} m\n{marks}")
    return t


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--folder", help="other output folder, for tests")
    track = build(parser.parse_args().folder)
    tk.validate(track.dir)
