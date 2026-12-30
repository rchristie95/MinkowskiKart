#!/usr/bin/env python3
"""Makes the race track Karticle Kollider: one lap is the life of a proton at CERN.

  python BlenderConversionScripts/generate_karticle_kollider.py

LINAC > Booster > PS > flyover > SPS > LHC from point 2 clockwise to point 1 > ramp
up to the LINAC. LHC and SPS have the shape of the real tunnels, 1 : 32.6, from
OpenStreetMap (doc/track-sketches/cern_osm.json). PS and Booster are much larger
than that, because the PS would have a radius of 3 m. The SPS is 25 m further
inside than in reality, so that both roads and a detector have room at point 1.

Plan coordinates are those of the game: x is east, z is north.
"""
import json
import math

import numpy as np

import trackkit as tk

WIDTH = 11.0
NARROW = 7.5                # at the collimators of points 3 and 7
DECK = 6.5                  # metres that each of the first three rings goes down
SCALE = 130.0 / 4243.0
SPS_INWARDS = 25.0

GREY = (0.55, 0.56, 0.58)


# --------------------------------------------------------------------------- #
# Layout
# --------------------------------------------------------------------------- #
class Plan:
    """The centre line from above, in steps of about half a metre, with names for places."""

    def __init__(self, x, z):
        self.points = [np.array([x, z], float)]
        self.marks = {}

    def to(self, x, z):
        a, b = self.points[-1], np.array([x, z], float)
        n = max(1, int(np.linalg.norm(b - a) / 0.5))
        self.points += list(a + (b - a) * np.linspace(0, 1, n + 1)[1:, None])
        return self

    def arc(self, x, z, degrees):
        """Around x, z. degrees > 0 to the left."""
        c = np.array([x, z], float)
        d = self.points[-1] - c
        a = math.radians(degrees) * np.linspace(
            0, 1, max(2, int(abs(math.radians(degrees)) * np.linalg.norm(d) / 0.5)))[1:, None]
        self.points += list(c + d * np.cos(a) + np.array([-d[1], d[0]]) * np.sin(a))
        return self

    def along(self, points):
        for p in points:
            self.to(*p)
        return self

    def mark(self, name):
        self.marks[name] = len(self.points) - 1
        return self

    def path(self, smooth):
        q = np.array(self.points)
        path = tk.Path3.through(np.c_[q[:, 0], q[:, 0] * 0, q[:, 1]], smooth=smooth,
                                width=WIDTH, curve=False)
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
        total = s[-1] + np.linalg.norm(q[0] - q[-1])
        return path, {k: metre(path, q[i], s[i] / total * path.length)
                      for k, i in self.marks.items()}


def metre(path, point, about, window=20.0):
    """Metre of the road next to a point (x, z). about: chooses the right level at crossings."""
    away = np.abs((path.s - about + path.length / 2) % path.length - path.length / 2)
    d = np.hypot(path.p[:, 0] - point[0], path.p[:, 2] - point[1])
    return float(path.s[np.argmin(np.where(away < window, d, np.inf))])


def tunnels():
    """The LHC clockwise from point 2 to point 1, its eight points, and the middle of the SPS."""
    d = json.loads((tk.ROOT / "doc/track-sketches/cern_osm.json").read_text(encoding="utf-8"))
    lhc = np.array(d["lhc"])
    c = (lhc.max(0) + lhc.min(0)) / 2
    lhc = (lhc - c) * SCALE
    points = {int(k): (np.array(v) - c) * SCALE for k, v in d["points"].items()}
    angle = lambda q: np.arctan2(q[..., 1], q[..., 0])
    turn = (angle(points[2]) - angle(lhc)) % (2 * np.pi)
    end = (angle(points[2]) - angle(points[1])) % (2 * np.pi)
    order = np.argsort(turn)
    ring = lhc[order][turn[order] < end]
    # The map has some points twice, a little beside each other
    keep = [0]
    for i in range(1, len(ring)):
        if np.linalg.norm(ring[i] - ring[keep[-1]]) > 1.5:
            keep.append(i)
    sps = (np.array(d["sps"]) - c) * SCALE
    return ring[keep], points, (sps.max(0) + sps.min(0)) / 2, float(np.ptp(sps, 0).mean() / 2)


def layout():
    ring, points, sps, r_sps = tunnels()
    sps = sps + (0, SPS_INWARDS)
    r_psb, r_ps, r_end = 20.0, 26.0, 20.0
    z0 = -240.0                                 # LINAC
    z1 = -190.0                                 # from the Booster to the PS
    x_ps = -64.0                                # exit of the PS
    x_sps = sps[0] - r_sps                      # entry of the SPS
    z_sps = sps[1] - r_sps                      # its lowest point, where it is left
    p2 = ring[0]
    d2 = ring[4] - ring[0]
    d2 = d2 / np.linalg.norm(d2)
    corner = np.array([p2[0] - d2[0] * (p2[1] - z_sps) / d2[1], z_sps])
    # Round the corner between the straight from the SPS and the LHC
    bend = math.atan2(d2[1], -d2[0])
    r_in = 36.0
    cut = r_in * math.tan(bend / 2)
    z_end = points[1][1] - 1.5
    ring = ring[ring[:, 1] > z_end - 2]
    ring = ring[~((ring[:, 0] < 12) & (ring[:, 1] < -100))]
    x_end = -18.0
    z_ramp = z_end - 2 * r_end
    r_east = (z_ramp - z0) / 2
    x_east = 112.0

    plan = Plan(50, z0)
    plan.to(0, z0).mark("booster over").to(-20, z0).arc(-20, z0 - r_psb, 270)
    plan.to(0, z0).mark("booster under").to(0, z1 - 22).arc(-22, z1 - 22, 90)
    plan.to(x_ps, z1).mark("ps over").to(x_ps - r_ps, z1).arc(x_ps - r_ps, z1 - r_ps, 270)
    plan.to(x_ps, z1).mark("ps under").to(x_ps, z1 + 16)
    plan.to(x_sps, z_sps - 18).to(x_sps, z_sps).mark("sps over").to(x_sps, sps[1])
    plan.arc(*sps, -90).mark("sps top").arc(*sps, -180)
    plan.to(x_sps, z_sps).mark("sps under").to(corner[0] + cut, z_sps)
    plan.arc(corner[0] + cut, z_sps + r_in, -math.degrees(bend))
    plan.along(ring).to(12, z_end).to(x_end, z_end).mark("lhc end")
    plan.arc(x_end, z_end - r_end, 180).mark("ramp").to(x_east, z_ramp)
    plan.mark("ramp end").arc(x_east, z_ramp - r_east, -180).mark("linac")
    path, at = plan.path(smooth=5.0)
    for k in range(2, 9):
        at[k] = metre(path, points[k], at["sps under"] + 60 + (k - 2) * 105, 90)
    at[1] = metre(path, (-6, z_end), at["lhc end"])

    c, length = at, path.length
    path.set(height=[
        (0, 3 * DECK), (c["booster over"] + 8, 3 * DECK),
        (c["booster under"] - 8, 2 * DECK), (c["ps over"] + 8, 2 * DECK),
        (c["ps under"] - 8, DECK), (c["sps over"] + 8, DECK),
        (c["sps under"] - 12, 0), (c[2] + 14, 0), (c[3], 3), (c[4] - 24, 7), (c[4] + 24, 7),
        (c[5], 4), (c[6] - 38, 6), (c[6] + 38, 6), (c[7], 1.5), (c[8], 0),
        (c["lhc end"] + 10, 0), (length - 75, 3 * DECK)])
    path.p[:, 1] = tk.gaussian(path.p[:, 1], 6.0 / path.spacing, True)
    path.set(width=[(0, WIDTH)] + [x for k in (3, 7) for x in (
        (c[k] - 24, WIDTH), (c[k] - 7, NARROW), (c[k] + 7, NARROW), (c[k] + 24, WIDTH))])
    # Lean into the corners, 5 degrees in the LHC and 12 in the small rings
    k = path.curvature()
    bank = np.sign(k) * np.minimum(12.0, 57.0 * np.sqrt(np.abs(k)))
    bank = tk.gaussian(bank, 10.0 / path.spacing, True)
    level = tk.keys(path.s, [(0, 0), (c["booster over"], 0), (c["booster over"] + 22, 1),
                             (c[6] - 45, 1), (c[6] - 25, 0), (c[6] + 45, 0), (c[6] + 65, 1),
                             (c["linac"] - 20, 1), (c["linac"] + 5, 0)], length)
    path.bank = bank * level
    return path.update(), at


def dump_line(road, at):
    """Straight on at point 6, where the road bends to the right."""
    s = at[6] - 12
    p, m = road.frame(s)
    pen = tk.Pen(p, tk.heading(m[:, 2]))
    pen.forward(8).turn(-14, 60).forward(50)
    dump = pen.path(smooth=3.0, width=8.0)
    # On the level of the road as long as they overlap, then down into the rock
    on, side, _ = road.nearest(dump.p)
    apart = np.abs(side) - road.half[0] - dump.half
    end = dump.s[np.argmax(apart > 0)]
    dump.p[:, 1] = [road.at(x)[1] for x in on]
    drop = tk.keys(dump.s, [(end, 0), (dump.length, -5)])
    dump.p[:, 1] = np.where(dump.s < end, dump.p[:, 1], dump.p[np.argmax(apart > 0), 1] + drop)
    return dump.update(), end


def close_corner(t, road, dump):
    """Left of the entry of the dump line, the walls of the two roads end a metre apart."""
    def edge(path, other):
        path = path.resampled(1.0)
        free = path.clear_of([other], -path.half, 0)
        return path.offset(-path.half), free
    a, free_a = edge(road, dump)
    b, free_b = edge(dump, road)
    i = np.flatnonzero(free_a[:-1] & ~free_a[1:])[0]
    k = np.flatnonzero(~free_b[:-1] & free_b[1:])[0]
    line = tk.Path3.through([a[i - 1], a[i], b[k + 2], b[k + 3]], False, spacing=0.5, width=0.0)
    t.add(tk.sweep(line, tk.wall_profile(-1, 1.0), "concrete", u=4, v=4, caps=True))
    t.collide(tk.sweep(line, tk.wall_profile(-1, 3.5), "wall", caps=True))


# --------------------------------------------------------------------------- #
# Track
# --------------------------------------------------------------------------- #
def materials(t):
    u, v = tk.grid(256)
    n = tk.noise(256, 8, 5, 3)
    road = tk.blend((0.36, 0.37, 0.39), (0.47, 0.48, 0.5), n)
    road[(np.abs(u - 0.5) < 0.008) & (v < 0.4)] = (0.85, 0.85, 0.8)
    road[(np.abs(u - 0.5) > 0.475) & (np.abs(u - 0.5) < 0.488)] = (0.85, 0.85, 0.8)
    t.material("road", road, smooth=0.3, normal=tk.normal_map(n, 4))
    t.material("concrete", tk.blend((0.6, 0.6, 0.6), (0.72, 0.72, 0.71), tk.noise(128, 4, 4, 5)))
    line = (u % 0.25 < 0.01) | (v % 0.25 < 0.01)
    t.material("ground", np.where(line[..., None], (0.36, 0.38, 0.41), (0.29, 0.31, 0.34)))
    stripes = ((u + v) * 4 % 1 < 0.5)[..., None]
    t.material("warning", np.where(stripes, (0.9, 0.7, 0.05), (0.1, 0.1, 0.1))[:128, :128])
    t.material("blue", (0.12, 0.3, 0.75), smooth=0.4)
    t.material("detector", (0.75, 0.32, 0.3), smooth=0.2, double=True)
    t.material("copper", (0.8, 0.5, 0.3), smooth=0.5, double=True)


def sign(t, name, text, matrix, width=9.0, height=2.0):
    """A board that drivers read, with its back in concrete."""
    t.material(name, tk.text_picture(text, 512, round(512 * height / width),
                                     (0.95, 0.96, 1.0), (0.07, 0.1, 0.18), font="title"))
    t.add(tk.panel(width, height, name).moved(matrix))
    t.add(tk.box((width, height, 0.15), (0, 0, 0.1), "concrete", faces="all").moved(matrix))


def scenery(t, road, dump, at):
    """Grey boxes that show where things are going to be."""
    t.add(tk.ground(720, (0, -3.2, -60), "ground", 36, 20))
    # Decks and pillars of everything that is off the ground
    slab = [(1, 0.4, -0.02), (1, 0.4, -0.55), (-1, -0.4, -0.55), (-1, -0.4, -0.02)]
    t.add(tk.sweep(road, slab[::-1], "concrete", u=4, v=4))
    t.add(tk.sweep(dump, slab[::-1], "concrete", u=4, v=4))
    pillars = []
    for s in np.arange(6, road.length, 14):
        for side in (-1, 1):
            p = road.at(s, side * 4.2, -0.5)
            h = p[1] + 3.2
            # Not on another road below
            d = np.hypot(road.p[:, 0] - p[0], road.p[:, 2] - p[2])
            if h > 1 and not np.any((d < 8.5) & (road.p[:, 1] < p[1] - 3)):
                pillars.append(tk.matrix((p[0], -3.2, p[2]), scale=(1, h, 1)))
    t.add(tk.copies(tk.cylinder(0.55, 1, "concrete", 10), pillars))
    # Dipole magnets on the outer side of the arcs
    magnets = []
    for s in np.arange(at[2] + 24, at[1] - 30, 9.0):
        m = road.matrix(s, -(road.half[0] + 2.4), 0)
        free = np.linalg.norm(dump.p - m[:3, 3], axis=1).min() > dump.half[0] + 4.5
        if free and min(abs(s - at[k]) for k in (3, 4, 5, 6, 7, 8)) > 26:
            magnets.append(m)
    t.add(tk.copies(tk.box((2.2, 2.2, 7.6), (0, 0, 0), "blue"), magnets))
    # Detectors: open barrels round the road
    for k, name in ((1, "ATLAS"), (2, "ALICE"), (5, "CMS"), (8, "LHCb")):
        for x in (-9, 0, 9):
            t.add(tk.torus(9.0, 0.9, "detector", 24, 8).moved(road.matrix(at[k] + x, 0, 2.5)))
        sign(t, f"sign{k}", f"{name} · POINT {k}", road.matrix(at[k] - 12, 0, 7.6))
    # Collimators at points 3 and 7: jaws in the space that the narrow road leaves
    for k in (3, 7):
        part = road.part(at[k] - 26, at[k] + 26)
        for side in (-1, 1):
            fill = WIDTH / 2 - part.half + 0.4
            q = [(1, 0.4, 1.02), (1, 0.4 + fill, 1.02)]
            q = q if side > 0 else [(-1, -x, y) for _, x, y in q[::-1]]
            t.add(tk.sweep(part, q, "warning", u=2, v=2))
        sign(t, f"sign{k}", f"COLLIMATOR · POINT {k}", road.matrix(at[k] - 24, 0, 6.6))
    # Radio cavities at point 4
    for x in range(-24, 25, 12):
        t.add(tk.torus(7.6, 0.7, "copper", 24, 8).moved(road.matrix(at[4] + x, 0, 1.5)))
    sign(t, "sign4", "RF CAVITIES · POINT 4", road.matrix(at[4] - 32, 0, 7.6))
    sign(t, "sign6", "BEAM DUMP · POINT 6", dump.matrix(34, 0, 5.2), 7.5, 1.6)
    for name, s, text in (("linac", 10, "LINAC"), ("booster", at["booster over"] + 14, "BOOSTER"),
                          ("ps", at["ps over"] + 12, "PROTON SYNCHROTRON"),
                          ("sps", at["sps over"] + 14, "SUPER PROTON SYNCHROTRON"),
                          ("lhc", at["sps under"] + 14, "LHC")):
        sign(t, name, text, road.matrix(s, 0, 6.0))
    for s in [10, at["booster over"] + 14, at["ps over"] + 12, at["sps over"] + 14,
              at["sps under"] + 14, at[3] - 24, at[7] - 24]:
        for side in (-1, 1):
            t.add(tk.box((0.4, 7.2, 0.4), (side * 6.2, -0.2, 0.3), "concrete").moved(road.matrix(s)))
    # Lap line
    u, v = tk.grid(128, 16)
    t.material("line", np.where((((u * 16).astype(int) + (v * 2).astype(int)) % 2)[..., None], 0.95, 0.05)
               * np.ones(3))
    t.add(tk.sweep(road.part(0, 2), [(-1, 0, 0.03), (1, 0, 0.03)], "line", v=2))


def racing(t, road, dump, at):
    t.driveline(road)
    top = at["sps top"]
    t.check_lines([(at["ps over"] + at["ps under"]) / 2, top, at[4] - 45, at[7] + 35, at["ramp end"]])
    t.start_grid(columns=3, across=3.0, rows=4.5)
    four = (-3.9, -1.3, 1.3, 3.9)
    for s in (at["booster under"] + 20, top - 12, (at[2] + at[3]) / 2, (at[5] + at[6]) / 2 - 8,
              at[8] - 38, at["ramp"] + 45):
        t.item("item", s, four)
    t.item("big-nitro", at[5], 0)
    t.item("big-nitro", (at["ps over"] + at["ps under"]) / 2 - 10, 3.6)
    for s, x in ((at[2] - 4, (-1.5, 1.5)), (at[8], (-1.5, 1.5)), (at[1] + 4, (-1.5, 1.5)),
                 (at[7] + 2, 0), (at["booster over"] + 60, (-3, -1)), (top + 40, (2, 3.6)),
                 (at["ramp end"] + 50, (1.5, 3.5))):
        t.item("small-nitro", s, x)
    for s, x in ((at["ps under"] + 26, 2.5), (at[3] + 45, -3.0), (at[6] + 48, 0.5), (at["ramp"] + 90, -2.0)):
        t.item("banana", s, x)
    for x in (-18, -6, 6, 18):                  # between the cavities
        t.zipper(at[4] + x - 3, 0.0, 3.6, 6.0)
    t.zipper(at["ramp"] + 12, 0.0, 3.6, 6.0)


def main():
    road, at = layout()
    dump, apart = dump_line(road, at)
    t = tk.Track("karticle_kollider", "Karticle Kollider|04 karticle kollider", laps=2, reverse="Y",
                 music="xeon.music", designer="Robson Christie (tunnel map: OpenStreetMap)")
    materials(t)
    t.surface("road")
    t.surface("stop", reset="Y")                # rescues at once
    wall = dict(surface="road", wall=1.0, wall_material="concrete", fence=2.5)
    t.road(road, [dump], "road", **wall)
    t.road(dump, [road], "road", minor=True, **wall)
    close_corner(t, road, dump)
    # Whoever goes down the dump line, or gets over a wall, comes back
    end = dump.matrix(dump.length - 5)
    t.collide(tk.panel(9.4, 4, "stop").moved(end))
    t.collide(tk.ground(720, (0, -3.1, -60), "stop", 24))
    t.add(tk.box((9, 5, 5), (0, -0.7, 7), "warning").moved(end))
    scenery(t, road, dump, at)
    racing(t, road, dump, at)
    t.sky(lambda d: tk.blend((0.8, 0.84, 0.9), (0.4, 0.52, 0.72), np.clip(d[..., 1], 0, 1)), 256)
    t.sun((120, 180, -90), diffuse=(255, 245, 230), ambient=(120, 124, 135))
    t.end_cameras([(road.at(20, 12, 5), 1000)])
    t.license("*", "2026 Robson Christie", "CC-BY-SA 4.0",
              "Made with BlenderConversionScripts/generate_karticle_kollider.py")
    t.license("quads.xml, *_road_*.spm", "2026 OpenStreetMap contributors, Robson Christie", "ODbL 1.0",
              "Shape of LHC and SPS from OpenStreetMap, https://www.openstreetmap.org/copyright")
    t.write()
    slope, k = np.abs(road.slope()), np.abs(road.curvature())
    print(f"lap {road.length:.0f} m, steepest {100 * slope.max():.1f} % at metre "
          f"{road.s[slope.argmax()]:.0f}, tightest {1 / k.max():.1f} m at metre {road.s[k.argmax()]:.0f}")
    for a, b in (("booster over", "booster under"), ("ps over", "ps under"), ("sps over", "sps under")):
        print(f"{a[:-5]}: {road.at(at[a])[1] - road.at(at[b])[1]:.2f} m between the roads")
    print({k: round(v) for k, v in at.items()}, "dump apart at", round(apart))
    return tk.validate(t.dir)


if __name__ == "__main__":
    raise SystemExit(1 if main() else 0)
