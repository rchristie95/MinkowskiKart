#!/usr/bin/env python3
"""Generates the race track Gedankenring (stk-assets/tracks/gedankenring).

  python BlenderConversionScripts/generate_gedankenring.py [--fast]

A circuit with the shape of a real one, on which karts pass five thought
experiments of Einstein: light clocks, a ladder that is too long for its barn, a
red light, a train that is struck by two lightnings, and twin clocks on the clock
tower of Bern, next to the patent office. The game moves them with the speed of
light of the race, see src/graphics/thought_experiments.hpp.

The relativity lesson of the tutorial and the demonstrations of the power-ups take
place on the start straight, between the objects lesson_start_gate and
lesson_finish_gate, see src/modes/tutorial_world.cpp.

gedankenring_map.json has the middle of the road and the heights of the ground.
The scenery is in gedankenring_scenery.py. The tools and their pitfalls are
described in doc/track-sketches/TRACKKIT.md. --fast leaves out trees and grass.
"""

import argparse
import json
import math
import shutil
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import trackkit as tk  # noqa: E402
import gedankenring_scenery as scenery  # noqa: E402
import wormhole_mountains as mountains  # noqa: E402
from generate_wormhole_worlds import height_field, on_mesh, sample  # noqa: E402
from wormhole_keep import kept  # noqa: E402

IDENT = "gedankenring"
MAP = Path(__file__).resolve().parent / "gedankenring_map.json"
WIDTH = 12.0
SUN = np.array([150.0, 190.0, 60.0])        # behind the karts on the start straight
SUN_DIRECTION = tuple(tk.unit(SUN))
# Metres of the lap, the start line is at 0
TOWN = (-62.0, 128.0)           # Bern
GATES = (-173.1, 314.7)         # of the relativity lesson


@kept(SUN_DIRECTION, sample)
def sky_side(name, size=1024):
    """One side of the sky box: a clear day, and the Alps."""
    f, right, down = next(s[1:] for s in tk._SKY if s[0] == name)
    a = (np.arange(size) + 0.5) / size * 2 - 1
    x, y = np.meshgrid(a, a)
    if right is None:
        d = np.stack([y, np.full_like(y, f[1]), -x * f[1]], -1)
    else:
        d = np.asarray(f, float) + x[..., None] * np.array(right) + y[..., None] * np.array(down)
    d = tk.unit(d)
    up = d[..., 1]
    c = tk.blend((0.86, 0.91, 0.95), (0.50, 0.72, 0.93), np.clip(up / 0.25, 0, 1))
    c = tk.blend(c, (0.14, 0.38, 0.76), np.clip((up - 0.15) / 0.7, 0, 1) ** 0.8)
    toward = np.array(SUN_DIRECTION)
    sun = np.clip(tk.dot(d, toward), 0, 1)
    c = c + (sun ** 60 * 0.25 + sun ** 1500)[..., None] * np.array([1.0, 0.92, 0.75])
    n = tk.noise(1024, 5, 7, 14)
    k = 0.16 / np.maximum(up + 0.10, 0.03)
    px, pz = d[..., 0] * k + 0.37, d[..., 2] * k + 0.11
    here = sample(n, px, pz)
    lit = np.clip(0.86 + (here - sample(n, px + toward[0] * 0.012, pz + toward[2] * 0.012)) * 5, 0.62, 1.05)
    cover = tk.smoothstep((here - 0.55) / 0.16) * np.clip((up - 0.10) / 0.12, 0, 1) * 0.9
    c = c * (1 - cover[..., None]) + np.array([1.0, 0.99, 0.97]) * (lit * cover)[..., None]
    # The Alps with snow, green hills in front of them, and woods
    a = np.arctan2(d[..., 0], d[..., 2])
    rough = tk.noise(1024, 24, 5, 15)
    around = a / (2 * math.pi)
    for i, (high, wild) in enumerate(((0.165, 0.060), (0.085, 0.028), (0.045, 0.016))):
        ridge = high + wild * sum(np.sin(a * f + p * (i + 1)) / g for f, p, g in ((3, 1.0, 1.6), (7, 2.1, 2.0), (16, 0.7, 3.2), (37, 1.9, 6.0)))
        ridge = ridge + (0.055, 0.014, 0.006)[i] * (sample(rough, around * (2, 3, 6)[i], np.full_like(a, 0.2 * i + 0.1)) - 0.5) * 2
        inside = np.clip(ridge - up, 0, 1)
        if i == 0:
            # Faces of rock and snow, lit from one side
            face = sample(rough, around * 6 + up * 1.7, up * 5) - sample(rough, around * 6 + up * 1.7 + 0.012, up * 5)
            shade = np.clip(0.80 + 7 * face, 0.52, 1.05)
            snow = tk.smoothstep((up - 0.075 + 0.10 * (sample(rough, around * 9, up * 7) - 0.5)) / 0.035)
            color = tk.blend(np.array([0.42, 0.47, 0.56]) * shade[..., None], np.array([0.97, 0.98, 1.0]) * (0.35 + 0.65 * shade)[..., None], snow)
            haze = 0.22 + 0.5 * np.clip((0.09 - up) / 0.09, 0, 1)
        else:
            shade = 0.86 + 0.34 * (sample(rough, around * 14 + i, up * 9) - 0.5)
            color = np.array(((0.36, 0.50, 0.50), (0.20, 0.34, 0.20))[i - 1]) * shade[..., None]
            haze = (0.35, 0.12)[i - 1] + inside * 2
        color = tk.blend(color, (0.78, 0.86, 0.93), np.clip(haze, 0, 1))
        edge = np.clip(inside * size / 2.2, 0, 1)
        c = tk.blend(c, color, edge)
    return np.clip(c, 0, 1)


def make_road(data):
    road = tk.Path3.through(data["line"], smooth=4, width=WIDTH)
    print(f"lap {road.length:.0f} m; radius {1 / np.abs(road.curvature()).max():.1f} m, slope {np.abs(road.slope()).max():.1%}, "
          f"crest radius {-1 / road.bend().min():.0f} m")
    return road


def inside(s, a, b, length):
    """If the metres s are between a and b, which may be before the start."""
    return (np.asarray(s) - a) % length <= b - a


class Ground:
    """The real hills, level next to the road and to the railway."""

    def __init__(self, road, data, gap, railway):
        self.p = road.p
        g = data["ground"]
        self.x, self.z = np.linspace(*g["x"][:2], g["x"][2]), np.linspace(*g["z"][:2], g["z"][2])
        self.h = np.array(g["height"])
        s, length = road.s, road.length
        self.flat = road.half + gap + 3
        self.flat = np.where(inside(s, *TOWN, length), 42.0, self.flat)
        self.flat = tk.gaussian(self.flat, 5, True)
        self.railway = railway          # two ends

    def real(self, x, z):
        i = np.clip(np.searchsorted(self.x, x) - 1, 0, len(self.x) - 2)
        j = np.clip(np.searchsorted(self.z, z) - 1, 0, len(self.z) - 2)
        u = np.clip((x - self.x[i]) / (self.x[i + 1] - self.x[i]), 0, 1)
        v = np.clip((z - self.z[j]) / (self.z[j + 1] - self.z[j]), 0, 1)
        h = self.h
        return (h[j, i] * (1 - u) + h[j, i + 1] * u) * (1 - v) + (h[j + 1, i] * (1 - u) + h[j + 1, i + 1] * u) * v

    def __call__(self, x, z):
        shape = np.shape(x)
        q = np.stack([np.ravel(x), np.ravel(z)], 1).astype(float)
        out = np.empty(len(q))
        for a in range(0, len(q), 1500):
            gx, gz = q[a:a + 1500].T
            d = np.hypot(gx[:, None] - self.p[None, :, 0], gz[:, None] - self.p[None, :, 2])
            near, i = d.min(1), d.argmin(1)
            w = 1 / (d + 0.5) ** 5
            base = (w * self.p[None, :, 1]).sum(1) / w.sum(1)
            far = np.clip(near - self.flat[i], 0, None)
            waves = np.sin(gx * 0.031 + 1.3) * np.cos(gz * 0.027) + 0.5 * np.sin(gx * 0.067 + gz * 0.049)
            hill = self.real(gx, gz) + 2.0 * waves + 2.0 + 16 * tk.smoothstep((near - 110) / 130)
            k = tk.smoothstep(far / 45)
            h = (base - 0.9) * (1 - k) + hill * k
            # The railway, with a hill over the tunnel at both ends
            one, two = self.railway
            way = two - one
            size = np.hypot(way[0], way[2])
            along = ((gx - one[0]) * way[0] + (gz - one[2]) * way[2]) / size
            beside = np.abs((gx - one[0]) * way[2] - (gz - one[2]) * way[0]) / size
            level = one[1] + way[1] * np.clip(along / size, 0, 1)
            open_ = tk.smoothstep((along + 3) / 3) * tk.smoothstep((size + 3 - along) / 3)
            k = tk.smoothstep((13 - beside) / 8) * open_
            h = h * (1 - k) + (level - 0.45) * k
            beyond = np.maximum(-along, along - size)
            k = tk.smoothstep((beyond - 3) / 4) * tk.smoothstep((46 - beyond) / 30) * tk.smoothstep((26 - beside) / 18) * tk.smoothstep((near - 18) / 9)
            out[a:a + 1500] = np.maximum(h, h * (1 - k) + (level + 11) * k)
        return out.reshape(shape)


def materials(t):
    p, q = tk.grid(512, 1024)
    wide, fine = tk.noise(1024, 5, 5, 41)[:, ::2], tk.noise(1024, 200, 2, 42)[:, ::2]
    c = np.array([0.37, 0.37, 0.39]) * (0.84 + 0.22 * wide + 0.22 * (fine - 0.5))[..., None]
    c = c * (1 - 0.24 * np.exp(-((np.abs(p - 0.5) - 0.20) / 0.10) ** 2))[..., None]
    crack = np.abs(tk.noise(1024, 7, 4, 43)[:, ::2] - 0.5) < 0.0035
    c = np.where((crack & (wide > 0.45))[..., None], c * 0.55, c)
    line = np.abs(np.abs(p - 0.5) - 0.475) < 0.008
    c = np.where(line[..., None], np.array([0.93, 0.93, 0.89]) * (0.82 + 0.25 * fine)[..., None], c)
    t.material("road", np.clip(c, 0, 1), smooth=0.25, jpeg=True)
    # Cobbles of the town, in arcs
    u, v = tk.grid(512)
    r = (v + 0.10 * np.abs(np.sin(u * 4 * math.pi))) * 32
    row = np.floor(r)
    x = u * 32 + (row % 2) * 0.5
    gap = np.minimum(np.minimum(x % 1, 1 - x % 1), np.minimum(r % 1, 1 - r % 1))
    tone = np.random.default_rng(5).uniform(0.78, 1.15, (40, 33))[row.astype(int) % 40, np.floor(x).astype(int) % 32]
    flat = np.clip(gap / 0.14, 0, 1)
    c = np.array([0.56, 0.54, 0.50]) * (tone * (0.45 + 0.55 * flat))[..., None]
    t.material("cobbles", np.clip(c, 0, 1), smooth=0.25, normal=tk.normal_map(flat, 3), jpeg=True)
    u, v = tk.grid(64, 256)
    t.material("kerb", np.where(((v * 4).astype(int) % 2)[..., None] == 0, (0.80, 0.08, 0.07), (0.94, 0.94, 0.91)))
    mountains.materials(t)
    shutil.copy(tk.TRACKS / "wormhole_worlds" / "wormhole_worlds_crowd.png", t.dir / f"{IDENT}_crowd.png")
    scenery.materials(t)


def lesson(t, road):
    """The gates and the nitro of the tutorial. The scripts hide the gates in races."""
    t.files["scripting.as"] = lambda path: Path(path).write_text(
        "// The gates are only visible in the relativity lesson of the tutorial.\n"
        "bool isRelativityLesson(Track::TrackObject@ obj)\n{\n    return Track::isRelativityLesson();\n}\n", encoding="utf-8")
    for name, back, s in (("start", (0.02, 0.42, 0.12), GATES[0]), ("finish", (0.04, 0.04, 0.05), GATES[1])):
        c = tk.text_picture(name.upper(), 1024, 160, (0.97, 0.97, 0.95), back, font="title", fill=0.8)
        u, v = tk.grid(1024, 160)
        chequer = ((u * 32).astype(int) + (v * 5).astype(int)) % 2
        if name == "finish":
            c = np.where((np.abs(u - 0.5) > 0.36)[..., None], np.where(chequer[..., None], (0.95, 0.95, 0.95), back), c)
        t.material(f"gate_{name}", c, glow=0.25)
        m = tk.Mesh(f"gate_{name}")
        for side in (False, True):
            m.join(tk.panel(16.0, 2.6, f"gate_{name}", cuts=(12, 2)).moved(tk.turned((0, 7.8, 0.25 if side else -0.25), 180 if side else 0)))
        posts = tk.Mesh("steel")
        for x in (-7.6, 7.6):
            posts.join(tk.box((0.5, 10.6, 0.4), (x, -1.5, 0), "steel", 2, max_edge=2))
        model = t.model(f"lesson_{name}_gate", m, posts)
        p, f = road.at(s % road.length), road.frame(s % road.length)[1][:, 2]
        t.scene.append(f'  <object id="lesson_{name}_gate" type="animation" model="{model}" xyz="{tk.fmt(p)}" '
                       f'hpr="0 {tk.heading(f):.2f} 0" scale="1 1 1" interaction="ghost" if="isRelativityLesson"/>')
    for i, s in enumerate(np.arange(GATES[0] + 31, GATES[1] - 63, 47.2)):
        for kind, x in (("big-nitro", 0.0), ("small-nitro", -1.8), ("small-nitro", 1.8)):
            t.item(kind, (s + (47.2 if x else 0)) % road.length, x)
            t.items[-1] = t.items[-1].replace("/>", ' lesson="true"/>').replace('drop="true"', 'drop="false"')


def build(fast=False, folder=None):
    data = json.loads(MAP.read_text(encoding="utf-8"))
    road = make_road(data)
    s, length = road.s, road.length
    t = tk.Track(IDENT, "Gedankenring|03 gedankenring", folder, laps=1, reverse="N", music="rennfieber.music",
                 designer="Robson Christie (road: OpenStreetMap)")
    t.dir.mkdir(parents=True, exist_ok=True)
    materials(t)

    # ---- road ----
    # Metres from the road to the rail: less where there is something to see
    gap = np.full(len(road), 8.0)
    for a, b, value in ((-70, 330, 3.0), (scenery.BARN - 45, scenery.BARN + 45, 3.0), (scenery.RED - 60, scenery.RED + 8, 4.0), (550, 630, 4.0)):
        gap[inside(s, a, b, length)] = value
    gap = tk.gaussian(gap, 7, True)
    town = inside(s, *TOWN, length)
    t.add(tk.sweep(road, tk.across(6), "road", v=24.0))
    t.surface("road")
    t.surface("grass", max_speed=0.75, slowdown_time=1.0)
    t.surface("wall")
    t.collide(tk.sweep(road, tk.across(6), "road"))
    for side in (-1, 1):
        t.add(tk.sweep(road, tk.kerb_profile(side), "kerb", v=4.0, mask=~town))
        t.add(tk.sweep(road, tk.verge_profile(side, gap - 0.75, 0.0, 0.75), "verge", u=8, mask=~town))
        bank = [(side, side * (gap + a), b) for a, b in ((0, 0.0), (0.6, 0.0), (6, -2.6))]
        t.add(tk.sweep(road, bank if side > 0 else bank[::-1], "grass", u=8, v=8, mask=~town))
        square = [(side, side * a, b) for a, b in ((0, 0.0), (0.02, 0.05), (6, 0.05), (14, 0.04), (24, 0.0), (36, -0.2))]
        t.add(tk.sweep(road, square if side > 0 else square[::-1], "cobbles", u=5, v=5, mask=town, smooth=20, caps=True))
        t.collide(tk.sweep(road, tk.verge_profile(side, gap), "road", mask=town))
        t.collide(tk.sweep(road, tk.verge_profile(side, gap), "grass", mask=~town))
        wave = [(1, gap + x, y) for x, y in ((0.07, 0.36), (0.0, 0.42), (0.0, 0.50), (0.07, 0.56), (0.0, 0.62), (0.0, 0.70), (0.07, 0.76))]
        wave = wave if side > 0 else [(-1, -x, y) for _, x, y in wave[::-1]]
        for profile in (wave, wave[::-1]):
            t.add(tk.sweep(road, profile, "steel", u=1, v=4, mask=~town, smooth=70))
        posts = [road.matrix(q, side * (WIDTH / 2 + gap[road.index(q)] + 0.13)) for q in np.arange(0, length - 1, 3.0) if not town[road.index(q)]]
        t.add(tk.copies(tk.box((0.10, 1.05, 0.14), (0, -0.3, 0), "steel", 1, "lrfbt"), posts))
        posts = [road.matrix(q, side * (WIDTH / 2 + gap[road.index(q)] + 0.13)) for q in np.arange(0, length - 1, 2.4) if town[road.index(q)]]
        t.add(tk.copies(tk.cylinder(0.16, 0.95, "stone", 8), posts))
        t.collide(tk.sweep(road, tk.wall_profile(side, 3.5, 0.4, gap=gap), "wall"))

    # ---- land ----
    railway = scenery.railway(road)
    ground = Ground(road, data, gap, railway)
    low, high = road.p.min(0) - 230, road.p.max(0) + 230
    gx, gz = np.arange(low[0], high[0], 9.0), np.arange(low[2], high[2], 9.0)
    t.add(*height_field(gx, gz, ground, "grass", steep="rock"), chunk=250)
    surface = on_mesh(gx, gz, ground)
    scenery.build(t, road, gap, surface, railway, fast)

    # ---- light ----
    for name, *_ in tk._SKY:
        file = f"{IDENT}_sky_{name}.jpg"
        t.files[file] = lambda path, n=name: tk.write_picture(path, sky_side(n), 92)
    t._far = 1400
    t._sky = '<sky-box texture="' + " ".join(f"{IDENT}_sky_{x[0]}.jpg" for x in tk._SKY) + '"/>'
    t.sun(SUN * 3, diffuse=(255, 243, 222), ambient=(112, 122, 142))

    # ---- racing ----
    t.driveline(road)
    lines = [length * k for k in (0.17, 0.36, 0.52, 0.70, 0.88)]
    t.check_lines(lines, [gap[road.index(q)] + 0.6 for q in lines])
    t.start_grid()
    for q in np.arange(142, length - 95, 126):
        t.item("item", q, (-3.2, 0, 3.2))
    for q in np.arange(79, length - 95, 102):
        t.item("small-nitro", q, (-2.6, 2.6))
    for q in np.arange(189, length - 95, 433):
        t.item("big-nitro", q)
    for i, q in enumerate(np.arange(63, length - 95, 71)):
        t.item("banana", q, (i % 5 - 2) * 1.7)
    for q, x in ((345, 0), (440, 2), (690, 0), (885, 0), (1200, 0), (1290, -2), (1400, -2), (1655, 0), (1885, 2), (2125, 0), (2230, 0), (2330, -2),
                 (2430, 0), (2530, 0), (2650, 2), (2770, 0), (3000, 0), (3060, 0), (3340, 0)):
        t.zipper(q, x)
    lesson(t, road)
    t.end_cameras([(road.at(q, side * 9.0, 3.5), 60) for q, side in ((20, 1), (180, -1), (600, 1), (1215, -1), (1700, 1), (2250, 1), (2700, -1), (3200, -1))])
    t.space = (80.0, 15.0, 60.0)
    t.license("*", "2026 Robson Christie; shape of the road (c) OpenStreetMap contributors",
              "data of the road: ODbL 1.0; own work: to be stated by the owner",
              "Made with BlenderConversionScripts/generate_gedankenring.py. Map data: https://www.openstreetmap.org/copyright . "
              "Heights: SRTM (NASA/USGS, public domain) through https://www.opentopodata.org/")
    t.license(f"wormhole_worlds_m_* {IDENT}_crowd.png", "Robson Christie; created with Meshy (https://www.meshy.ai)",
              "CC-BY 4.0, unless the Meshy plan of the owner includes the rights (plan to be stated by the owner)",
              "The same models as on the track Wormhole")
    t.license("screenshot.jpg", "2026 Robson Christie", "to be stated by the owner", "Picture taken in the game")
    t.write()
    return t


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--fast", action="store_true", help="without trees and grass, for tests")
    parser.add_argument("--folder", help="where to write, for tests")
    options = parser.parse_args()
    track = build(options.fast, options.folder)
    sys.exit(1 if tk.validate(track.dir) else 0)
