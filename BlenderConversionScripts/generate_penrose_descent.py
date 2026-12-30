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

INK, PAPER = (.16, .15, .17), (.90, .87, .79)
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


def stairs(path, start, count, materials_, cut=None):
    """Treads, steps and stepped walls on both sides of a level road, from metre
    start. materials_: of treads, steps and walls. cut: points to numbers, where
    they are below 0 nothing is built."""
    tread, riser, wall = (tk.Mesh(m) for m in materials_)
    angle = math.radians(TILT)
    cos, sin = math.cos(angle), math.sin(angle)
    rows = np.array([0.0, 0.5, 1.0])
    low = EDGE - STEP

    def strip(mesh, frames, lines, uv, normal=None):
        """Faces between lines of (lateral, height) that go along the tread. uv: for
        each face the picture coordinates u of its two lines."""
        for (a, b), t in zip(zip(lines, lines[1:]), uv):
            p = np.array([[f[0] + f[1] @ (x, h + y, 0) for x, y in (a, b)]
                          for f, h in frames]).reshape(-1, 3)
            i = np.arange(len(rows) - 1) * 2
            tri = np.concatenate([np.stack([i, i + 2, i + 3], 1), np.stack([i, i + 3, i + 1], 1)])
            n = np.cross(p[2] - p[0], p[3] - p[0]) if normal is None else normal
            coordinates = [[u, 1 - f] for f in rows for u in t]
            mesh.add(p, np.broadcast_to(tk.unit(n), p.shape), coordinates, tri)

    for k in range(count):
        at = [path.frame(start + (k + f) * TREAD) for f in rows]
        frames = [(f, low + STEP * r) for f, r in zip(at, rows)]
        half = float(np.interp(start + k * TREAD, path.s, path.half))
        side, up, ahead = at[1][1].T
        across = np.linspace(-half, half, 5)
        strip(tread, frames, [(x, 0.0) for x in across],
              [(k % 2 / 2, (k % 2 + 1) / 2)] * 4, up * cos - ahead * sin)
        # The step down to the next tread, which looks forwards
        position, m = at[-1]
        for a, b in zip(across, across[1:]):
            corners = [position + m @ (x, y, 0) for x, y in ((b, EDGE), (a, EDGE), (a, low), (b, low))]
            riser.quad(*corners, uv=((b / 3, 0), (a / 3, 0), (a / 3, 1), (b / 3, 1)))
        # Walls: their tops are level for the driver, too
        for sign in (-1, 1):
            a, b, c = half, half + 0.45, 0.9
            profile = [(sign * x, y) for x, y in ((b, -0.3), (b, c), (a, c), (a, -0.3))]
            strip(wall, frames, profile[::sign], [(0, .4), (.4, .6), (.6, 1)])
            corners = [(b, EDGE + c), (a, EDGE + c), (a, low + c - 0.02), (b, low + c - 0.02)]
            corners = [position + m @ (sign * x, y, 0) for x, y in
                       (corners if sign > 0 else [corners[i] for i in (1, 0, 3, 2)])]
            wall.quad(*corners, uv=((0, 0), (.2, 0), (.2, .1), (0, .1)))
            if k % 5 == 2:          # plumb posts, with a ball on each
                upright = tk.matrix(at[-1][0] + m @ (sign * (half + 0.3), 0, 0) - ahead * 0.3,
                                    ahead * cos + up * sin, up * cos - ahead * sin)
                wall.join(tk.box((0.6, 1.35, 0.6), (0, -0.1, 0), faces="lrtfb").moved(upright),
                          tk.sphere(0.3, segments=12, rings=8).moved(
                              upright @ tk.matrix((0, 1.5, 0))))
    return [m if cut is None else clipped(m, cut) for m in (tread, riser, wall)]


def clipped(mesh, cut):
    """The part of a mesh where cut(points) is positive."""
    out = tk.Mesh(mesh.material)
    p, n, uv, tri, _ = mesh.data
    value = cut(p)
    inside = (value[tri] > 0).sum(1)
    out.add(p, n, uv, tri[inside == 3])
    data = np.concatenate([p, n, uv], 1)
    for t in tri[(inside > 0) & (inside < 3)]:
        polygon = []
        for i, j in zip(t, np.roll(t, -1)):
            if value[i] > 0:
                polygon.append(data[i])
            if (value[i] > 0) != (value[j] > 0):
                f = value[i] / (value[i] - value[j])
                polygon.append(data[i] * (1 - f) + data[j] * f)
        q = np.array(polygon)
        out.add(q[:, :3], tk.unit(q[:, 3:6]), q[:, 6:],
                [(0, i, i + 1) for i in range(1, len(q) - 1)])
    return out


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
    # Two treads side by side, each second one is darker. The front edge is at the
    # top. Towards the step behind it a tread gets darker, since less light gets
    # there: from the kart only the front of far treads is seen, so each step shows.
    a = tk.blend((.46, .45, .42), (.62, .60, .55), 0.5 * n + 0.5 * fine)
    a *= (1.05 - 0.30 * v - 0.45 * np.clip((v - 0.75) / 0.25, 0, 1) ** 1.5)[..., None]
    a[(np.abs(u - 0.5) < 0.006) & (v > 0.06)] *= 0.7
    a = np.concatenate([a, a * (0.80, 0.82, 0.86)], 1)
    v2, n2 = np.concatenate([v, v], 1), np.concatenate([n, n], 1)
    edge = v2 < 0.055
    a[edge] = tk.blend((.72, .69, .60), (.84, .81, .72), n2)[edge]
    a[(v2 >= 0.055) & (v2 < 0.075)] *= 0.45
    t.material("tread", a, jpeg=True)
    a = tk.blend((.30, .29, .29), (.40, .39, .37), n) * (1.1 - 0.5 * v)[..., None]
    t.material("riser", a, jpeg=True)
    # The sign: how many storeys the player has gone down
    numbers = [str(k * STOREYS) for k in range(SIGNS - 1)] + ["\u221e"]
    rows = []
    for front in ("\u2212", "+"):
        for k, text in enumerate(numbers):
            rows.append(tk.text_picture((front if k else "") + text, 256, 128, INK, PAPER,
                                        font="title", fill=.8))
    t.material("storeys", np.concatenate([np.concatenate(rows[i::4], 1) for i in range(4)]))
    t.material("board", tk.text_picture("STOREY", 512, 128, INK, PAPER, font="title", fill=.8))
    t.material("stone", tk.blend((.62, .60, .56), (.76, .74, .69), n), jpeg=True)


def storey_sign(t, path):
    """A gate over the lap line. Its number changes each time the player leaves the
    stairs, see SCRIPT."""
    m = path.matrix(0)
    gate = [tk.box((0.9, 8.6, 0.9), (x, -0.5, 0), tile=4) for x in (-7.4, 7.4)]
    gate.append(tk.box((15.7, 0.5, 0.9), (0, 5.7, 0), tile=4))
    gate.append(tk.box((15.7, 0.5, 0.9), (0, 8.1, 0), tile=4))
    t.add(tk.Mesh("stone").join(*gate).moved(m))
    text = tk.Mesh("board").join(tk.panel(8.4, 1.9).moved(tk.matrix((-2.75, 6.2, 0))))
    t.add(tk.Mesh("board").join(*(
        text.moved(tk.matrix((0, 0, z), (0, 0, f))) for z, f in ((-0.3, 1), (0.3, -1)))).moved(m))
    for k in range(SIGNS):
        number = tk.Mesh("storeys")
        for side, z, f in ((0, -0.3, 1), (1, 0.3, -1)):     # down, and up for those who go back
            i = side * SIGNS + k
            x, y = i // 4 / 6, i % 4 / 4
            uv = ((x, y), (x + 1 / 6, y), (x + 1 / 6, y + 1 / 4), (x, y + 1 / 4))
            number.join(tk.panel(5.5, 1.9, uv=uv).moved(
                tk.matrix((0, 0, z), (0, 0, f)) @ tk.matrix((4.2, 6.2, 0))))
        file = t.model(f"storey{k}", number.moved(m))
        t.animate(file, id=f"storey{k}", **{"if": "false"})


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
            t.add(tk.sweep(piece, tk.across(4), material, v=4 * TREAD))
        t.collide(tk.sweep(piece, tk.across(4), surface))
    for side in (-1, 1):
        t.add(tk.sweep(path.part(at["exit"] - length, at["stairs"]),
                       tk.wall_profile(side, 0.9), "stone", v=4.0, u=4.0))
        t.collide(tk.sweep(path, tk.wall_profile(side, 2.4), "wall"))

    # What the road stands on
    closing = undriven_stairs(path, at)
    stone = "tread", "riser", "stone"
    t.add(*stairs(path, at["stairs"], round(DRIVEN / TREAD), stone))
    t.add(*stairs(closing, 0.0, round((STAIRS - DRIVEN) / TREAD), stone,
                  lambda p: np.abs(path.nearest(p)[1]) - WIDTH / 2 - 0.4))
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
