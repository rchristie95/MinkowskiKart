"""Everything round the machine of the track Karticle Kollider: tunnels, the small
accelerators, the control room, the land with its fields and mountains, signs and
light. Used by generate_karticle_kollider.py.

The models that were made with Meshy AI are not in the repository, see MODELS.
"""
import math
import os
from pathlib import Path

import numpy as np

import karticle_kollider_machine as machine
import trackkit as tk
from karticle_kollider_machine import (BLUE, GOLD, GREEN, IRON, NAVY, ORANGE, RED, SILVER,
                                       WHITE, WITH_YOU, YELLOW)

MODELS = Path(os.environ.get("KOLLIDER_MODELS", tk.ROOT.parent / "meshy" / "kollider"))
GROUND = -3.2
COPPER = (0.98, 0.66, 0.46)
# Each machine has its own colour: edges of the road, tunnels, signs
LINAC, BOOSTER, PS, SPS, LHC, RAMP = ((1.0, 0.5, 0.18), (0.2, 1.0, 0.45), (1.0, 0.8, 0.12),
                                      (1.0, 0.2, 0.16), (0.2, 0.6, 1.0), (0.75, 0.4, 1.0))
HAZE = np.array((0.42, 0.42, 0.5))         # of the land far away
PROTON = np.array((-41.0, 34.0, 42.0))       # the sculpture in the middle of the LHC
BOTTLE = np.array((106.0, GROUND, -204.0))
TOWERS = ((22.0, -205.0), (56.0, -203.0))   # for cooling
JET = np.array((238.0, GROUND, -172.0))      # the fountain in the lake
LAKE = np.array([(178, 160), (190, 60), (172, -20), (184, -110), (230, -190), (330, -230), (470, -240),
                 (470, 210), (330, 230)], float)


def mirrored(profile):
    return [(-k, -x, y) for k, x, y in profile[::-1]]


# --------------------------------------------------------------------------- #
# Materials
# --------------------------------------------------------------------------- #
def materials(t):
    size = 512
    u, v = tk.grid(size)
    n, fine = tk.noise(size, 6, 6, 21), tk.noise(size, 64, 3, 22)
    # Concrete from boards of 2 x 1 m, with the holes of its anchors and stains of water
    seam = np.minimum(np.abs((u * 2 + 0.5) % 1 - 0.5) / 2, np.abs((v * 4 + 0.5) % 1 - 0.5) / 4)
    hole = np.hypot(((u * 4 + 0.5) % 1 - 0.5) / 4, ((v * 4) % 1 - 0.5) / 4) < 0.006
    tone = 0.6 + 0.16 * n + 0.07 * fine
    tone *= 1 - 0.3 * np.exp(-(seam / 0.0025) ** 2)
    streak = tk.noise(size, 16, 3, 23)[0][None] ** 3 * np.clip(1 - v, 0, 1)
    tone *= 1 - 0.18 * streak
    tone[hole] = 0.3
    concrete = np.stack([tone, tone * 0.985, tone * 0.95], -1)
    normal = tk.normal_map(0.4 * n + 0.3 * fine - np.exp(-(seam / 0.003) ** 2), 3)
    t.material("concrete", concrete, smooth=0.12, normal=normal)
    # Tunnels shine a little by themselves, which saves many lights
    t.material("vault", concrete * (1.0, 0.97, 0.9), smooth=0.12, normal=normal, glow=np.full((8, 8), 0.07))
    # Road: slabs of 8 m, worn in two lanes, with lines
    n, fine = tk.noise(size, 5, 6, 31), tk.noise(size, 96, 2, 32)
    tone = 0.46 + 0.08 * n + 0.04 * fine
    lane = np.exp(-((np.abs(u - 0.5) - 0.2) / 0.07) ** 2)
    tone *= 1 - 0.16 * lane * (0.6 + 0.4 * n)
    joint = np.minimum(v, 1 - v) < 0.003        # slow light bends them, so they must not stand out
    tone[joint] = 0.37
    road = np.stack([tone * 0.96, tone, tone * 1.06], -1)
    worn = 0.8 + 0.2 * tk.smoothstep((n + fine - 0.7) / 0.4)
    for line in ((np.abs(u - 0.5) < 0.009) & (v < 0.42), np.abs(np.abs(u - 0.5) - 0.47) < 0.007):
        road[line] = (np.array((0.86, 0.86, 0.8)) * worn[..., None])[line]
    t.material("road", road, smooth=0.28 + 0.12 * lane, normal=tk.normal_map(0.5 * fine + 0.5 * n - 0.8 * joint, 1.2))
    # Land. The colour comes from the field, the picture is only light and dark
    n = tk.noise(256, 24, 4, 41)
    clump = tk.noise(256, 4, 3, 42)
    grass = 0.62 + 0.38 * n * (0.6 + 0.4 * clump)
    t.material("grass", np.stack([grass * 0.97, grass, grass * 0.9], -1))
    u, v = tk.grid(256)
    row = 0.5 + 0.5 * np.cos(u * 2 * np.pi * 8 + (n - 0.5) * 1.5)
    crop = 0.42 + 0.58 * row * (0.7 + 0.3 * n)
    t.material("crop", np.repeat(crop[..., None], 3, 2))
    leaf = tk.noise(128, 16, 3, 43) ** 1.3
    t.material("leaves", np.repeat((0.45 + 0.55 * leaf)[..., None], 3, 2))
    t.material("water", (0.1, 0.17, 0.3), smooth=0.55)
    # Fronts of houses: two windows of three have light
    house = np.ones((128, 128, 3)) * 0.93
    window = (np.abs((u[::2, ::2] * 4) % 1 - 0.5) < 0.2) & (np.abs((v[::2, ::2] * 2) % 1 - 0.55) < 0.26)
    on = (np.floor(u[::2, ::2] * 4) + 2 * np.floor(v[::2, ::2] * 2)) % 3 > 0
    house[window] = (0.12, 0.13, 0.18)
    house[window & on] = (1.0, 0.75, 0.35)
    t.material("house", house, glow=(window & on) * 0.55)
    t.material("glass", np.ones((8, 8, 4)) * (0.55, 0.75, 0.95, 0.09), "blend")
    t.material("screens", screens(), "glow")
    t.material("web", web(), "glow")


def screens():
    """The wall of screens in the control room."""
    from PIL import Image, ImageDraw
    w, h = 1024, 256
    image = Image.new("RGB", (w, h), (8, 10, 16))
    d = ImageDraw.Draw(image)
    rng = np.random.default_rng(5)
    letters = lambda x, y, text, size, color: d.text((x, y), text, color, tk._font("Cantarell-Regular.otf", size))
    for i, (color, title) in enumerate(((((255, 150, 50)), "BEAM 1"), ((80, 190, 255), "BEAM 2"),
                                        ((90, 255, 150), "LUMINOSITY"), ((255, 90, 80), "KART LOSSES"))):
        x = 10 + i * 170
        d.rectangle((x, 8, x + 160, 122), (16, 22, 36), (60, 75, 100))
        letters(x + 8, 12, title, 18, color)
        y = np.cumsum(rng.normal(0, 5, 76)) if i > 1 else np.minimum(np.arange(76) * 1.3, 52) + rng.normal(0, 1, 76)
        y = 112 - (y - y.min()) / max(np.ptp(y), 1) * 66
        d.line([(x + 5 + 2 * k, float(q)) for k, q in enumerate(y)], color, 3)
        d.rectangle((x, 130, x + 160, 246), (14, 18, 30), (60, 75, 100))
        for k in range(18):
            q = rng.integers(8, 90)
            d.rectangle((x + 8 + k * 8, 238 - q, x + 13 + k * 8, 238), tuple(int(c * 0.8) for c in color))
    d.rectangle((694, 8, 1014, 246), (10, 26, 44), (90, 120, 160))
    letters(710, 14, "MACHINE MODE", 24, (150, 170, 200))
    letters(710, 48, "STABLE KARTS", 42, (90, 255, 150))
    letters(710, 104, "E = 6800 GeV", 34, (255, 190, 70))
    d.ellipse((880, 150, 966, 236), None, (80, 170, 255), 5)
    d.ellipse((845, 160, 885, 200), None, (255, 80, 70), 4)
    letters(710, 160, "NEXT PROTON\n25 ns", 22, (230, 235, 245))
    return np.asarray(image, float) / 255


def web(size=512):
    """Racks of the computer centre with their lamps."""
    u, v = tk.grid(size)
    rng = np.random.default_rng(9)
    unit = rng.random((48, 64))[(v * 48).astype(int), (u * 64).astype(int)]
    c = np.ones((size, size, 3)) * (0.035, 0.05, 0.085)
    rack = (u * 8) % 1
    c[(rack < 0.05) | (rack > 0.95)] = (0.15, 0.2, 0.28)
    lamp = (np.hypot((u * 64) % 1 - 0.5, (v * 48) % 1 - 0.5) < 0.3) & (unit > 0.6)
    colors = np.array([(0.25, 0.8, 1.0), (0.3, 1.0, 0.6), (0.25, 0.8, 1.0), (1.0, 0.65, 0.2)])
    c[lamp] = colors[(unit * 1000).astype(int) % 4][lamp]
    return c


def board(t, name, lines, color, back=(0.05, 0.07, 0.12), size=(512, 128), font="title"):
    """Picture with lines of text (text, share of the height), with a frame in its colour."""
    w, h = size
    out = np.ones((h, w, 3)) * back
    y = 0.08
    for i, (text, share) in enumerate(lines):
        a, b = int(y * h), int((y + share) * h)
        mask = tk.text_mask(text, w - 24, b - a, font=font if i == 0 else "sans", bold=0 if i == 0 else 0.02)
        out[a:b, 12:w - 12] = tk.blend(out[a:b, 12:w - 12], color if i == 0 else (0.95, 0.96, 1.0), mask)
        y += share
    for q in (np.s_[:4], np.s_[-4:], np.s_[:, :4], np.s_[:, -4:]):
        out[q] = color
    t.material(name, out, "glow")
    return name


# --------------------------------------------------------------------------- #
# Tunnels
# --------------------------------------------------------------------------- #
SPRING, MIDDLE, WIDE, RISE = 4.4, -1.35, 9.0, 5.0       # of the vault


def vault_line(a0, a1, grow=0.0, segments=14):
    """Points of the vault, from the angle a0 (0: right foot) to a1 (180: left foot)."""
    a = np.radians(np.linspace(a0, a1, max(2, round(segments * (a1 - a0) / 180) + 1)))
    return [(MIDDLE + (WIDE + grow) * math.cos(x), SPRING + (RISE + grow) * math.sin(x)) for x in a]


def vault(t, road, s0, s1, color, open_=True, side=1, turf=True, inner="vault"):
    """Tunnel over the road. The magnets stand at its closed left side (side=1; -1: right).
    open_: the other side has only ribs, so that the rest of the machine can be seen."""
    p = machine.level(road.part(s0, s1)).resampled(4)
    turn = (lambda q: q) if side > 0 else mirrored
    line = lambda q: turn([(0, x, y) for x, y in q])
    low = min(-1.4, GROUND - 0.4 - p.p[:, 1].min()) if turf else -1.4
    first = 58 if open_ else 0
    inside, outside = vault_line(first, 180), vault_line(first, 180, 0.6)
    if not open_:
        inside, outside = [(inside[0][0], -1.2)] + inside, [(outside[0][0], low)] + outside
    t.add(tk.sweep(p, line(inside + [(inside[-1][0], -1.4)]), inner, u=4, v=4))
    shell = tk.sweep(p, line((outside + [(outside[-1][0], low)])[::-1]), "grass" if turf else "concrete", u=6, v=6)
    t.add(shell.tinted((0.4, 0.55, 0.27)) if turf else shell)
    x, y = inside[0]
    if open_:                                       # beam at the edge of the roof
        q = [(x + 0.9, y - 0.7), (x + 0.9, y + 0.5), (x - 0.3, y + 0.75), (x - 0.3, y - 0.7), (x + 0.9, y - 0.7)]
        t.add(tk.sweep(p, line(q[::-1]), "concrete", u=4, v=4))
        t.add(tk.sweep(p, line([(x - 0.32, y - 0.25), (x - 0.32, y - 0.45)]), "lamp").tinted(color))
    # Ribs go all the way round
    rib, glow = tk.Mesh("concrete"), tk.Mesh("lamp")
    a, b = ([(q[0][0], -0.8)] + q + [(q[-1][0], -1.4)] for q in (vault_line(0, 180, 0.05, 12), vault_line(0, 180, -0.45, 12)))
    k = [side, 1]
    for q0, q1, r1, r0 in zip(a, a[1:], b[1:], b):
        q0, q1, r0, r1 = (np.array(x) * k for x in (q0, q1, r0, r1))
        uv = ((0, 0), (0.4, 0), (0.4, 0.1), (0, 0.1))
        mid = np.array([MIDDLE * side - (r0[0] + r1[0]) / 2, 3 - (r0[1] + r1[1]) / 2, 0])
        for z in (-0.35, 0.35):
            machine.quad(rib, (*q0, z), (*q1, z), (*r1, z), (*r0, z), (0, 0, z), uv)
        machine.quad(rib, (*r0, -0.35), (*r1, -0.35), (*r1, 0.35), (*r0, 0.35), mid, uv)
        machine.quad(rib, (*q0, -0.35), (*q1, -0.35), (*q1, 0.35), (*q0, 0.35), -mid, uv)
        if min(r0[1], r1[1]) > SPRING - 0.1:        # a line of light in the colour of the ring
            g0, g1 = (np.array([MIDDLE * side, SPRING]) + (r - [MIDDLE * side, SPRING]) * 0.97 for r in (r0, r1))
            machine.quad(glow, (*g0, -0.1), (*g1, -0.1), (*g1, 0.1), (*g0, 0.1), mid, uv)
    every = 8.0
    places = [p.matrix(s) for s in np.arange(0.4, p.length, every)]
    t.add(tk.copies(rib, places), tk.copies(glow, places).tinted(color))
    # Lamps, between the ribs
    lamps = [p.matrix(s, side * x, y) for s in np.arange(0.4 + every / 2, p.length, every) for x, y in ((-3.6, 8.75),)]
    t.add(tk.copies(tk.box((0.5, 0.16, 3.2), (0, 0, 0), "lamp"), lamps).tinted((1.0, 0.93, 0.8)))
    for s in np.linspace(0, p.length, max(1, round(p.length / 65)) * 2 + 1)[1::2]:
        t.light(p.at(s, side * -2.0, 4.6), [int(255 * (0.55 + 0.45 * c)) for c in tk.blend(color, (1, 0.9, 0.75), 0.6)], 28, 2.1)
    installations(t, p, color, side, line)
    return p


def installations(t, p, color, side, line):
    """Cable trays, the helium line and a stripe on the closed wall of a vault."""
    wall = MIDDLE - WIDE
    q = [(wall + 0.02, 1.75), (wall + 0.02, 1.35)]
    t.add(tk.sweep(p, line(q[::-1])[::-1], "paint", u=4, v=4).tinted(color))
    pipe = p.beside(side * (wall + 0.75), 4.1).resampled(4)
    t.add(tk.tube(pipe, 0.36, "steel", 8, v=4, u=2).tinted(SILVER))
    t.add(tk.tube(p.beside(side * (wall + 0.5), 3.35).resampled(4), 0.13, "paint", 5).tinted(RED))
    bands = [pipe.matrix(s) for s in np.arange(2, pipe.length, 7)]
    t.add(tk.copies(machine.turned_part([(0.42, -0.14), (0.42, 0.14)], "paint", None, 8, 0), bands).tinted(WHITE))
    hooks = [p.matrix(s, side * (wall + 0.55), 3.0) for s in np.arange(2, p.length, 7)]
    t.add(tk.copies(tk.box((0.9, 0.12, 0.2), (0, 0, 0), "steel"), hooks).tinted(IRON))
    # Three trays with bundles of cables under the vault
    for k, (x, y) in enumerate(((wall + 0.8, 5.45), (wall + 1.45, 6.45))):
        q = [(x - 0.45, y + 0.16), (x - 0.45, y), (x + 0.45, y), (x + 0.45, y + 0.16)]
        t.add(tk.sweep(p, line(q), "steel", u=2, v=2, smooth=1).two_sided().tinted((0.62, 0.65, 0.7)))
        for j, c in enumerate([(0.05, 0.05, 0.06), ORANGE, (0.75, 0.12, 0.1), (0.1, 0.35, 0.8), (0.08, 0.5, 0.25)]):
            if (j + k) % 4:
                a = x - 0.33 + 0.16 * j         # only the lower half is seen
                t.add(tk.sweep(p, line([(a + 0.1, y - 0.02), (a, y - 0.14), (a - 0.1, y - 0.02)]), "paint", u=4, v=4).tinted(c))


def monorail(t, road, s0, s1):
    """A small train for inspections hangs below the roof and goes to and fro."""
    p = machine.level(road.part(s0, s1))
    x, y = 2.4, 8.1
    q = [(0, x - 0.2, y), (0, x + 0.2, y), (0, x + 0.2, y + 0.35), (0, x - 0.2, y + 0.35), (0, x - 0.2, y)]
    t.add(tk.sweep(p, q[::-1], "steel", u=2, v=2, smooth=1).tinted(IRON))
    parts = []
    for i, z in enumerate((-2.5, 0.0, 2.5)):
        c = RED if i != 1 else SILVER
        parts += [tk.box((0.95, 0.85, 2.1), (0, -1.35, z), "paint", 2).tinted(c),
                  tk.box((0.12, 0.55, 0.3), (0, -0.55, z), "steel").tinted(IRON),
                  tk.box((0.97, 0.22, 1.2), (0, -0.95, z), "lamp").tinted((0.3, 0.8, 1.0) if i == 1 else (1, 0.85, 0.5))]
    parts.append(tk.box((0.5, 0.14, 7.2), (0, -1.45, 0), "lamp").tinted((1.0, 0.7, 0.3)))
    model = t.model("train", *parts)
    s = np.linspace(5, p.length - 5, 12)
    at = np.array([p.at(a, x, y) for a in s])
    turn = np.degrees(np.unwrap([math.atan2(p.frame(a)[1][0, 2], p.frame(a)[1][2, 2]) for a in s]))
    time = (s - s[0]) / 3.0
    end = time[-1] * 2 + 4
    curves = {}
    for name, value in (("LocX", at[:, 0]), ("LocY", at[:, 1]), ("LocZ", at[:, 2]), ("RotY", turn)):
        go = list(zip(time, value))
        curves[name] = go + [(end - 2 - a, b) for a, b in go[::-1]] + [(end, value[0])]
    t.animate(model, at[0], (0, turn[0], 0), curves=curves)


# --------------------------------------------------------------------------- #
# Light along the road, and earth beside it
# --------------------------------------------------------------------------- #
def edges(t, road, dump, at):
    """Lines of light in both walls, in the colour of the ring."""
    length = road.length
    sections = [(at["linac"] + 6, length + at["booster over"] + 6, LINAC),
                (at["booster over"] + 6, at["booster under"] + 20, BOOSTER),
                (at["booster under"] + 20, at["ps under"] + 25, PS), (at["ps under"] + 25, at["sps under"] + 8, SPS),
                (at["sps under"] + 8, at["lhc end"] + 4, LHC), (at["lhc end"] + 4, at["linac"] + 6, RAMP)]
    for a, b, color in sections:
        p = road.part(a, b)
        s = (p.s[:-1] + a) % length
        for side in (-1, 1):
            free = p.clear_of([dump], side * p.half, 0)
            for k in (3, 7):                        # the jaws have their own
                free &= np.abs(s - at[k]) > 27
            q = [(1, -0.03, 0.68), (1, -0.03, 0.8)]
            t.add(tk.sweep(p, q if side > 0 else mirrored(q), "lamp", mask=free).tinted(color))
    # In the dump line everything is red
    q = [(1, -0.03, 0.68), (1, -0.03, 0.8)]
    p = dump.part(20, dump.length - 5)
    for side in (-1, 1):
        free = p.clear_of([road], side * p.half, 0)
        t.add(tk.sweep(p, q if side > 0 else mirrored(q), "lamp", mask=free).tinted((1, 0.1, 0.05)))


def embankment(t, road, dump, at, vaults):
    """The LHC lies on earth. Where there is no vault, also on its outer side."""
    a, b = at[2] + 27, at[1] - 26
    p = road.part(a, b)
    s = p.s[:-1] + a
    free = np.ones(len(s), bool)
    for k in machine.DETECTORS:
        x, y = at[k] - machine.DETECTORS[k][2], at[k] + machine.DETECTORS[k][3]
        free &= (s < x - 0.5) | (s > y + 0.5)
    rise = p.p[:, 1] - GROUND
    for side in (1, -1):
        mask = free.copy()
        start = 0.42 if side > 0 else 4.95
        if side < 0:
            mask &= (s < at[6] - 26) | (s > at[6] + 62)
            for x, y in vaults:
                mask &= (s < x) | (s > y)
        q = [(1, start, 0.35 if side > 0 else 0.05), (1, start + 1.6, 0.3 if side > 0 else 0.0),
             (1, start + 1.6 + 0.9 * rise, 0.55 - 0.45 * rise), (1, start + 2.2 + 2.0 * rise, -rise - 0.6)]
        m = tk.sweep(p, q if side > 0 else mirrored(q), "grass", u=6, v=6, mask=mask, smooth=60)
        t.add(m.tinted((0.42, 0.58, 0.28)))


# --------------------------------------------------------------------------- #
# From the bottle to the LHC: the beam of the small machines, with their magnets
# --------------------------------------------------------------------------- #
def injectors(t, road, at, quadrupole):
    length = road.length
    a, b = at["linac"] - length + 4, at["sps under"] + 40
    s = np.arange(a, b, 3.2)
    side = tk.keys(s, [(a, -8.2), (44, -8.2), (66, 8.2), (at["ps under"] + 16, 8.2), (at["ps under"] + 46, -8.0), (b, -8.0)])
    middle = 1 - np.clip(np.abs(side) / 8.0, 0, 1) ** 2
    lift = 2.1 + 4.4 * middle
    frames = [road.frame(x) for x in s]
    point = lambda x, y: np.array([p + m[:, 0] * i + m[:, 1] * j for (p, m), i, j in zip(frames, x, y)])

    def light(points, color=WITH_YOU, shift=0.0, wide=1.0):
        path = tk.Path3(points, False, 1.0, up="transport")
        phase = path.s / machine.BUNCHES + shift
        white, color = tk.blend(color, (1, 1, 1), 0.6), np.array(color)
        for radius, c, n in ((0.11, white, 3), (0.38 * wide, color * 0.42, 5)):
            machine.flow(t, *machine.running(path, radius, phase, 1, c, n))
    # From the bottle into the linac, and at the other end into the ground
    first = point(side[:1], lift[:1])[0]
    top = BOTTLE + (0, 37.0, 0)
    w = np.linspace(0, 1, 40)[:, None]
    d = frames[0][1][:, 2]
    c1, c2 = top + (0, 6, 0), first - d * 26 + (0, 9, 0)
    feed = (1 - w) ** 3 * top + 3 * w * (1 - w) ** 2 * c1 + 3 * w ** 2 * (1 - w) * c2 + w ** 3 * first
    way = np.arange(2.5, 34.0, 2.5)
    p = point(side, lift)
    last = p[-1] + tk.unit((p[-1] - p[-4]) * (1, 0, 1)) * way[:, None] - tk.Y * 6.0 * tk.smoothstep((way - 6) / 24)[:, None]
    light(np.concatenate([feed[:-1], p, last]))
    steel = tk.Path3.through(np.concatenate([feed, p[1:2]]), False, 1.0, curve=False, up="transport")
    t.add(tk.tube(steel, 0.5, "steel", 12, v=3, u=2).tinted(COPPER))
    # The Booster has four rings on top of each other
    ring = (s > at["booster over"] + 18) & (s < at["booster under"] + 14)
    x = np.clip((s[ring] - s[ring][0]) / 12, 0, 1) * np.clip((s[ring][-1] - s[ring]) / 12, 0, 1)
    for k, y in enumerate((0.75, 2.85, 3.9)):
        light(point(side[ring], lift[ring] + (y - lift[ring]) * tk.smoothstep(x)), shift=0.25 * k + 0.2, wide=0.7)
    # Floors for the magnets
    for x0, x1, k in ((a + 2, 47, -1), (at["booster over"] + 22, at["booster under"] - 8, 1),
                      (at["ps over"] + 12, at["ps under"] - 6, 1), (at["sps over"] + 12, at["sps under"] - 6, -1)):
        path = road.part(x0, x1)
        q = [(1, 0.4, 0.02), (1, 4.7, 0.02), (1, 4.7, -0.5)]
        under = [(1, 4.7, -0.5), (1, 0.4, -0.5)]
        t.add(tk.sweep(path, q if k > 0 else mirrored(q), "floor", u=4, v=4),
              tk.sweep(path, under if k > 0 else mirrored(under), "concrete", u=4, v=4))
        t.add(tk.tube(path.beside(k * 10.1, 0.95).resampled(4), 0.05, "paint", 4).tinted(YELLOW),
              tk.tube(path.beside(k * 10.1, 0.5).resampled(4), 0.05, "paint", 4).tinted(YELLOW))
        post = [path.matrix(x, k * 10.1, 0) for x in np.arange(1, path.length, 4)]
        t.add(tk.copies(tk.box((0.08, 1.0, 0.08), (0, 0, 0), "paint", faces="lrfb"), post).tinted(YELLOW))

    def row(parts, x0, x1, step, lateral, skip=None, turn=False):
        places = [road.matrix(x, lateral, 0.0, back=turn) for i, x in enumerate(np.arange(x0, x1, step))
                  if skip is None or i % skip[0] != skip[1]]
        for m in parts:
            t.add(tk.copies(m, places))
    row(tank(), a + 7, 40, 9.4, -8.2)
    row(stack(), at["booster over"] + 32, at["booster under"] - 4, 5.6, 8.2)
    row(cshape(), at["ps over"] + 18, at["ps under"] - 12, 7.2, 8.2)
    row(red_dipole(), at["sps over"] + 20, at["sps under"] - 14, 7.6, -8.0, (4, 3))
    places = [road.matrix(x, -8.0, 0.0) for i, x in enumerate(np.arange(at["sps over"] + 20, at["sps under"] - 14, 7.6))
              if i % 4 == 3]
    t.add(tk.copies(quadrupole, places))


def tank():
    """8.4 m of a linear accelerator: a copper tank, open to the road, with the drift
    tubes on their stems inside."""
    y, r = 2.1, 1.45
    parts = []
    path = tk.Path3([(0, y, -4.2), (0, y, 0), (0, y, 4.2)], False)
    a = np.radians(np.linspace(140, 400, 15))
    for radius, material, color, k in ((r, "steel", (0.78, 0.8, 0.84), 1), (r - 0.08, "winding", COPPER, -1)):
        q = [(0, radius * math.sin(x), radius * math.cos(x)) for x in a][::k]
        parts.append(tk.sweep(path, q, material, u=3, v=3).tinted(color))
    for z in (-4.2, -1.4, 1.4, 4.2):
        w = 0.14
        parts.append(machine.turned_part([(r + 0.22, z - w), (r + 0.22, z + w)], "paint", ORANGE, 14, y))
        for zz, k in ((z - w, 1), (z + w, -1)):
            q = [(r + 0.22, zz), (r - 0.1, zz)]
            parts.append(machine.turned_part(q if k < 0 else q[::-1], "paint", ORANGE, 14, y))
    drift = [(0.12, -0.36), (0.38, -0.3), (0.42, 0.0), (0.38, 0.3), (0.12, 0.36)]
    for z in np.arange(-3.4, 3.5, 1.7):
        parts.append(machine.turned_part([(q, z + k) for q, k in drift], "steel", COPPER, 8, y))
        parts.append(tk.lathe([(0.07, 0), (0.07, 1.4)], "steel", 4).tinted(COPPER).moved(tk.matrix((0, y + 0.35, z))))
        parts.append(tk.cylinder(0.16, 0.35, "steel", 8).tinted(SILVER).moved(tk.matrix((0, y + r, z))))
    for z in (-2.6, 2.6):
        parts.append(tk.box((1.7, 0.75, 0.5), (0, 0, z), "paint", 4).tinted(BLUE))
    parts.append(tk.box((0.8, 0.5, 1.6), (0, y + r + 0.35, 0), "paint", 4).tinted(WHITE))
    return parts


def stack():
    """Magnet with four openings above each other."""
    dark, light = (0.07, 0.36, 0.25), (0.25, 0.62, 0.45)
    parts = [tk.box((0.6, 5.0, 3.0), (0.75, 0, 0), "paint", 4).tinted(dark)]
    for y, h in ((0.0, 0.5), (1.0, 0.6), (2.05, 0.6), (3.1, 0.6), (4.15, 0.75)):
        parts.append(tk.box((1.5, h, 3.0), (-0.12, y, 0), "paint", 4).tinted(light))
    for y in (0.75, 1.8, 2.85, 3.9):
        # The coils go round the ends, with the pipe between them
        for z in (-1.62, 1.62):
            for d in (-0.34, 0.2):
                parts.append(tk.box((1.25, 0.15, 0.5), (-0.12, y + d, z), "winding", 0.5).tinted(COPPER))
        parts.append(machine.turned_part([(0.16, -2.8), (0.16, 2.8)], "steel", SILVER, 8, y))
    for z in (-1.3, 1.3):                           # belts and a lamp
        parts.append(tk.box((1.62, 4.95, 0.16), (-0.12, 0, z), "paint", 4).tinted(WHITE))
    parts.append(tk.box((0.5, 0.22, 0.5), (-0.4, 4.95, 0), "lamp").tinted(BOOSTER))
    return parts


def cshape():
    """Magnet like a C, open to the road."""
    y = 2.1
    parts = [tk.box((0.9, 3.3, 5.2), (0.8, 0.4, 0), "paint", 4).tinted(YELLOW)]
    for h in (0.4, 2.55):
        parts.append(tk.box((1.7, 1.15, 5.2), (-0.35, h, 0), "paint", 4).tinted((0.95, 0.6, 0.08)))
        parts.append(tk.box((1.3, 0.3, 5.9), (-0.35, h + (1.15 if h < 1 else -0.3), 0), "winding", 0.6).tinted(COPPER))
    for z in (-1.7, 1.7):
        parts.append(tk.box((1.6, 0.4, 0.6), (0.1, 0, z), "paint", 4).tinted(IRON))
    parts.append(machine.turned_part([(0.24, -3.6), (0.24, 3.6)], "steel", SILVER, 10, y).tinted((0.6, 0.6, 0.6)))
    return parts


def red_dipole():
    y = 2.1
    parts = [tk.box((2.1, 0.8, 6.2), (0, 0.7, 0), "paint", 4).tinted(RED),
             tk.box((2.1, 0.8, 6.2), (0, 2.7, 0), "paint", 4).tinted(RED),
             tk.box((0.6, 1.2, 6.2), (-0.75, 1.5, 0), "paint", 4).tinted((0.5, 0.08, 0.06))]
    for h in (1.5, 2.35):
        parts.append(tk.box((1.2, 0.35, 6.9), (0.2, h, 0), "winding", 0.6).tinted(COPPER))
    for z in (-2.2, 2.2):
        parts.append(tk.box((1.7, 0.7, 0.5), (0, 0, z), "paint", 4).tinted(NAVY))
    parts.append(tk.box((2.14, 0.14, 6.22), (0, 3.0, 0), "paint", 4).tinted(WHITE))
    return parts


# --------------------------------------------------------------------------- #
# Landmarks
# --------------------------------------------------------------------------- #
def control_room(t, road, desk, people):
    """A bridge over the start: glass, a wall of screens, and the crew behind desks."""
    m = road.matrix(14.0, 0, 6.6)
    w, h, d = 27.0, 5.6, 10.0
    add = lambda *meshes: t.add(*(x.moved(m) for x in meshes))
    add(tk.box((w + 1, 0.7, d + 1.5), (0, 0, d / 2), "concrete", 4, max_edge=4),
        tk.box((w + 2.4, 0.5, d + 2.6), (0, h + 0.7, d / 2 - 0.5), "concrete", 4, max_edge=4),
        tk.box((0.5, h, d), (-w / 2, 0.7, d / 2), "paint", 4, max_edge=4).tinted(NAVY),
        tk.box((0.5, h, d), (w / 2, 0.7, d / 2), "paint", 4, max_edge=4).tinted(NAVY))
    screen = tk.Mesh("screens")
    y0, y1, z = 1.6, h + 0.3, d - 0.4
    machine.quad(screen, (-w / 2 + 1, y1, z), (w / 2 - 1, y1, z), (w / 2 - 1, y0, z), (-w / 2 + 1, y0, z), (0, 0, -1),
                 ((0, 0), (1, 0), (1, 1), (0, 1)))
    add(screen, tk.box((w, h, 0.3), (0, 0.7, d - 0.1), "paint", 4, max_edge=4).tinted((0.16, 0.2, 0.3)))
    add(tk.box((w - 1, 0.1, d - 1), (0, h + 0.55, d / 2), "lamp", faces="d").tinted((0.1, 0.13, 0.2)))
    for x in np.linspace(-10, 10, 5):
        add(tk.box((2.6, 0.06, 0.5), (x, h + 0.45, 2.6), "lamp", faces="d").tinted((1.0, 0.95, 0.8)))
    glass = tk.Mesh("glass")
    machine.quad(glass, (-w / 2, h + 0.7, -0.6), (w / 2, h + 0.7, -0.6), (w / 2, 0.7, 0.3), (-w / 2, 0.7, 0.3), (0, 0, -1),
                 ((0, 0), (1, 0), (1, 1), (0, 1)))
    add(glass)
    for x in np.linspace(-w / 2, w / 2, 8):
        q = np.array([(x, 0.7, 0.25), (x, h + 0.7, -0.65)])
        add(machine.bar(q, 0.1, "steel", WHITE, 6))
    # The name below the windows, in light
    board(t, "title", [("KARTICLE KOLLIDER", 0.84)], (1.0, 0.72, 0.25), (0.03, 0.05, 0.12), (1024, 96))
    title = tk.panel(18, 1.7, "title")
    add(title.moved(tk.matrix((0, -0.8, -0.98))), tk.box((18.4, 1.9, 0.2), (0, -0.9, -0.86), "paint", 4).tinted(NAVY))
    add(tk.box((w + 1, 0.12, 0.12), (0, 0.76, -0.8), "lamp").tinted(LINAC))
    back = tk.panel(w - 1, 4.4, "house", ((0, 0), (2, 0), (2, 0.5), (0, 0.5)))
    add(back.moved(tk.matrix((0, 1.3, d + 0.1), (0, 0, -1))))
    for x in (-9.0, 9.0):                           # two towers with stairs carry it
        y = m[1, 3] - GROUND
        add(tk.box((3.2, y + 0.3, 6.0), (x * 1.33, -y, d / 2), "concrete", 4, max_edge=4))
    model = t.model("desk", desk)
    for x in (-7.6, 0, 7.6):
        q = m @ tk.matrix((x, 0.7, 4.6), (0, 0, -1))
        t.place(model, q[:3, 3], tk.hpr(q[:3, 2]))
    for x, z, a in ((-10.6, 1.4, 170), (-3.9, 1.3, 200), (3.6, 1.5, 165), (10.4, 1.3, 190)):
        q = m @ tk.turned((x, 0.7, z), a)
        people.append((q[:3, 3], a + tk.heading(m[:3, 2])))


def bottle(t):
    """All protons of a lap come from one bottle of hydrogen."""
    profile = [(5.6, 0), (6.0, 0.6), (6.0, 25), (5.6, 28), (4.2, 30.6), (2.2, 32.2), (1.7, 33), (1.7, 34.6)]
    m = tk.matrix(BOTTLE)
    body = tk.lathe(profile, "paint", 32, 9, 9)
    t.add(body.tinted((0.8, 0.1, 0.1)).moved(m))
    t.add(tk.lathe([(6.06, 8.6), (6.06, 9.4)], "paint", 32, 9, 0.3).tinted(WHITE).moved(m),
          tk.lathe([(6.06, 22.0), (6.06, 22.8)], "paint", 32, 9, 0.3).tinted(WHITE).moved(m))
    t.add(tk.cylinder(1.1, 2.6, "steel", 12).tinted(GOLD).moved(m @ tk.matrix((0, 34.4, 0))),
          tk.torus(2.2, 0.35, "steel", 20, 8).tinted(SILVER).moved(m @ tk.matrix((0, 36.4, 0), (0, 1, 0.001))))
    # The label goes round the bottle twice
    w, h = 1024, 512
    label = np.ones((h, w, 3)) * (0.96, 0.95, 0.9)
    for text, y0, y1, color in (("H₂" if tk._has("SigmarOne.otf", "₂") else "H2", 20, 270, (0.75, 0.06, 0.06)),
                                ("HYDROGEN", 270, 390, (0.1, 0.12, 0.2)),
                                ("one bottle = 10,000 years of laps", 400, 490, (0.1, 0.12, 0.2))):
        mask = tk.text_mask(text, w, y1 - y0, font="title" if y0 < 390 else "sans", fill=0.86)
        label[y0:y1] = tk.blend(label[y0:y1], color, mask)
    t.material("label", label, smooth=0.3, glow=0.12)
    t.add(tk.lathe([(6.05, 9.4), (6.05, 22.0)], "label", 32, 2, 1).moved(m @ tk.turned(h=20)))
    t.add(tk.cylinder(8.5, 1.0, "concrete", 24, tile=4).moved(m))
    for a in range(0, 360, 60):                     # lamps on the ground light it up
        q = m @ tk.turned(h=a) @ tk.matrix((0, 0.2, 11))
        t.add(tk.box((1.4, 0.9, 0.8), (0, 0, 0), "lamp").tinted((1, 0.85, 0.7)).moved(q))
    t.light(BOTTLE + (-9, 19, 9), (255, 190, 170), 26, 2.2)


def generator(t, mesh):
    """In the middle of the Booster: a tower for high voltage, with sparks."""
    x, z, y = -20.0, -260.0, 9.0
    t.add(tk.cylinder(6.0, y - GROUND, "concrete", 28, 7.5, tile=4).moved(tk.matrix((x, GROUND, z))),
          tk.lathe([(7.9, y - 0.9), (7.9, y)], "paint", 28, 6, 0.3).tinted(YELLOW).moved(tk.matrix((x, 0, z))),
          tk.lathe([(7.9, y), (0, y)], "floor", 28, 6, 2).moved(tk.matrix((x, 0, z))))
    t.add(tk.torus(7.0, 0.14, "lamp", 32, 6).tinted(BOOSTER).moved(tk.matrix((x, y + 0.1, z), (0, 1, 0.001))))
    # The insulators are darker between their plates, or they look like stacked paper
    p, n, uv, tri, _ = mesh.data
    r = np.hypot(p[:, 0], p[:, 2])
    dark = np.where((p[:, 1] > 3.0) & (r < 1.1), 0.3 + 0.7 * np.clip((r - 0.55) / 0.42, 0, 1), 1.0)
    model = t.model("generator", tk.Mesh(mesh.material).add(p, n, uv, tri, np.repeat(dark[:, None], 3, 1)))
    for k, a in enumerate((30, 150, 270)):
        q = tk.turned((x, y, z), a) @ tk.matrix((0, 0, 4.4))
        t.place(model, q[:3, 3], (0, a, 0))
    # Sparks jump between the three towers
    rng = np.random.default_rng(3)
    for k in range(3):
        sparks = tk.Mesh("flash")
        a, b = (np.array((x + 4.4 * math.sin(math.radians(q)), y + 15.2 - 3 * (k % 2), z + 4.4 * math.cos(math.radians(q))))
                for q in (30 + 120 * k, 150 + 120 * k))
        for j in range(3):
            w = np.linspace(0, 1, 13)[:, None]
            jag = rng.normal(0, 0.5, (13, 3)) * np.sin(w * np.pi)
            line = tk.Path3(a + (b - a) * w + jag + tk.Y * np.sin(w * np.pi) * j * 0.7, False, 1.0, up="transport")
            for radius, c in ((0.05, 1.0), (0.22, 0.35)):
                m = tk.tube(line, radius, "flash", 5)
                p, n, uv, tri, _ = m.data
                sparks.add(p, n, uv * 0 + (0.5, -(0.01 + 0.33 * j)), tri, np.array((0.65, 0.75, 1.0)) * c)
        t.moving_picture(sparks, dy=1 / (1.1 + 0.37 * k))
    t.light((x, y + 12, z), (150, 200, 255), 24, 1.0)


def antimatter(t, mesh, people):
    """In the middle of the PS."""
    x, z, y = -90.0, -216.0, 4.0
    m = tk.matrix((x, 0, z))
    t.add(tk.cylinder(13.0, y - GROUND, "concrete", 32, tile=4).moved(tk.matrix((x, GROUND, z))),
          tk.lathe([(13.0, y), (0, y)], "floor", 32, 12, 3).moved(m))
    for r in (12.6, 7.4):
        t.add(tk.torus(r, 0.12, "lamp", 40, 6).tinted(PS if r > 9 else (0.8, 0.3, 1.0)).moved(tk.matrix((x, y + 0.08, z), (0, 1, 0.001))))
    model = t.model("trap", mesh)
    t.place(model, (x, y, z), (0, 200, 0))
    # A crane like an umbrella above it, as wide as the ring
    top = y + 19
    for i in range(6):
        a = math.radians(i * 60 + 20)
        d = np.array((math.sin(a), 0, math.cos(a)))
        c = np.array((x, 0, z))
        foot, high, hub = c + d * 14.2 + (0, GROUND, 0), c + d * 14.2 + (0, top - 4, 0), c + (0, top, 0)
        t.add(machine.bar([foot, high], 0.38, "paint", YELLOW, 8), machine.bar([high, hub], 0.3, "paint", YELLOW, 8),
              machine.bar([high - (0, 3, 0), c + d * 6 + (0, top - 1.7, 0)], 0.16, "paint", YELLOW, 6))
    t.add(machine.bar([(x, top, z), (x, y + 11, z)], 0.09, "steel", IRON, 6),
          tk.cylinder(1.6, 1.2, "paint", 12).tinted(YELLOW).moved(tk.matrix((x, top - 0.6, z))),
          tk.torus(13.9, 0.25, "paint", 48, 6).tinted(YELLOW).moved(tk.matrix((x, top - 4, z), (0, 1, 0.001))))
    board(t, "antimatter", [("ANTIMATTER", 0.5), ("handle with care: opposites attract", 0.34)], (0.9, 0.45, 1.0),
          size=(512, 128))
    for a in range(0, 360, 60):
        q = tk.turned((x, top - 7.4, z), a + 50) @ tk.matrix((0, 0, 14.4), (0, 0, -1))
        t.add(tk.panel(9, 2.25, "antimatter").moved(q), tk.panel(9, 2.25, "antimatter").moved(q @ tk.turned((0, 0, 0.1), 180)))
    for a in (80, 215, 330):
        q = tk.turned((x, y, z), a) @ tk.matrix((0, 0, 10.5))
        people.append((q[:3, 3], a))
    t.light((x, y + 9, z), (230, 170, 255), 25, 1.9)


def computer_centre(t, people):
    """In the middle of the SPS."""
    x, z = -23.0, -70.0
    m = tk.turned((x, GROUND, z), 20)
    t.add(tk.cylinder(20, 1.2, "concrete", 36, tile=4).moved(m))
    t.add(tk.lathe([(20.05, 1.0), (20.05, 1.2)], "lamp", 40).tinted(SPS).moved(m))
    for k, (w, h, d, turn) in enumerate(((17, 9, 17, 0), (12, 6, 12, 45), (7, 5, 7, 0))):
        y = (1.2, 10.8, 17.4)[k]
        c = m @ tk.turned((0, y, 0), turn)
        t.add(tk.box((w, h, d), (0, 0, 0), "web", faces="lrfb", uv=((0, 0), (w / 9, 0), (w / 9, h / 9), (0, h / 9)), max_edge=4).moved(c),
              tk.box((w + 0.8, 0.6, d + 0.8), (0, h, 0), "steel", 4).tinted(SILVER).moved(c),
              tk.box((w + 0.84, 0.12, d + 0.84), (0, h + 0.2, 0), "lamp").tinted((0.4, 0.8, 1.0)).moved(c))
    t.add(tk.cylinder(0.14, 9, "steel", 6).tinted(SILVER).moved(m @ tk.matrix((0, 23, 0))),
          tk.sphere(0.5, "lamp", 10, 6).tinted((1, 0.15, 0.1)).moved(m @ tk.matrix((0, 32, 0))))
    board(t, "webworld", [("THE WEB", 0.48), ("was invented here, to share cat pictures of physics", 0.34)],
          (0.35, 0.85, 1.0), size=(768, 160))
    for a in range(0, 360, 90):
        q = m @ tk.turned((0, 11.3, 0), a) @ tk.matrix((0, 0, 10.6), (0, 0, -1))
        t.add(tk.panel(15, 3.1, "webworld").moved(q), tk.box((15.4, 3.4, 0.3), (0, -0.15, 0.2), "paint", 4).tinted(NAVY).moved(q))


def proton(t):
    """The sculpture in the middle: three quarks, held together by gluons, that turn."""
    parts = []
    corner = [np.array((math.sin(a), 0.35 * math.cos(3 * a + 1), math.cos(a))) * 6.4 for a in np.radians((0, 120, 240))]
    colors = (1.0, 0.16, 0.12), (0.12, 0.85, 0.25), (0.15, 0.35, 1.0)
    u, v = tk.grid(512, 256)
    for letter in "ud":                             # two of its quarks are up, one is down
        mask = np.tile(tk.text_mask(letter, 128, 256, font="title", fill=0.55), (1, 4))
        t.material("quark_" + letter, tk.blend((0.86, 0.86, 0.86), (1.6, 1.6, 1.6), mask), smooth=0.4, glow=0.06 + 0.1 * mask)
    for c, color, letter in zip(corner, colors, "uud"):
        parts += [tk.lathe([(3 * math.cos(a), 3 * math.sin(a)) for a in np.radians(np.linspace(-89.9, 89.9, 17))],
                           "quark_" + letter, 28).tinted(color).moved(tk.matrix(c))]
    for i in range(3):                              # springs
        a, b = corner[i], corner[(i + 1) % 3]
        w = np.linspace(0, 1, 118)
        f = tk.basis(b - a)
        turns = w * 2 * np.pi * 9
        swell = 0.55 + 0.5 * np.sin(w * np.pi)
        q = a + (b - a) * w[:, None] + (f[:, :1] * (np.cos(turns) * swell) + f[:, 1:2] * (np.sin(turns) * swell)).T
        m = tk.tube(tk.Path3(q, False, 1.0, up="transport"), 0.2, "lamp", 4)
        p, n, uv, tri, _ = m.data
        k = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
        parts.append(tk.Mesh("lamp").add(p, n, uv, tri, tk.blend(colors[i], colors[(i + 1) % 3], k) * 0.8 + 0.2))
    model = t.model("proton", *parts)
    k = 1.9
    t.animate(model, PROTON, scale=k, curves={"RotY": [(0, 0), (24, 360)]})
    # A shell of thin rings stands still round it
    for h, tilt in ((0, 0), (60, 1), (120, 1), (0, 1)):
        up = (math.sin(math.radians(h)), 0, math.cos(math.radians(h))) if tilt else (0, 1, 0.001)
        t.add(tk.torus(11.5, 0.17, "lamp", 48, 4).tinted((1.0, 0.72, 0.3)).moved(tk.matrix(PROTON, up, scale=k)))
    base = tk.matrix((PROTON[0], GROUND, PROTON[2]))
    t.add(tk.lathe([(13.5, 0), (13.5, 1.0), (12.7, 1.0), (12.7, 0.4)], "concrete", 40, 20, 1, smooth=False).moved(base),
          tk.lathe([(12.7, 0.45), (0, 0.45)], "water", 40).moved(base),
          tk.lathe([(12.68, 0.8), (12.68, 0.55)], "lamp", 40).tinted((0.4, 0.7, 1.0)).moved(base),
          tk.cylinder(2.4, PROTON[1] - GROUND - 11.4 * k, "concrete", 16, 1.0, tile=4).moved(base))
    t.light(PROTON + (4, 2, -22), (255, 230, 200), 34, 2.0)


def cold_store(t, road, at, coldbox):
    """In the hairpin after ATLAS: tanks of liquid helium."""
    x, z = -18.0, -148.0
    model = t.model("coldbox", coldbox)
    t.add(tk.cylinder(12.5, 2.6, "concrete", 32, tile=4).moved(tk.matrix((x, GROUND, z))))
    t.add(tk.lathe([(12.55, 2.35), (12.55, 2.55)], "lamp", 36).tinted((0.5, 0.9, 1.0)).moved(tk.matrix((x, GROUND, z))))
    for a in (0, 120, 240):
        q = tk.turned((x, GROUND + 2.6, z), a + 20) @ tk.matrix((0, 0, 6.2))
        t.place(model, q[:3, 3], (0, a + 20, 0))
    board(t, "helium", [("1.9 K", 0.52), ("colder than space. bring a jacket", 0.34)], (0.5, 0.9, 1.0), size=(512, 144))
    for a in range(0, 360, 90):
        q = tk.turned((x, 9.4, z), a + 10) @ tk.matrix((0, 0, 3.4), (0, 0, -1))
        t.add(tk.panel(7.5, 2.1, "helium").moved(q))
    t.add(tk.box((6.6, 2.5, 6.6), (0, 0, 0), "paint", 4).tinted(NAVY).moved(tk.turned((x, 9.2, z), 10)),
          tk.cylinder(0.5, 9.9, "steel", 8).tinted(IRON).moved(tk.matrix((x, -0.6, z))))
    # Other tanks near the points of the LHC, inside of the ring
    for k, s in ((4, at[4] - 40), (6, at[6] + 40), (8, at[8] - 48)):
        p = road.at(s, 25)
        t.place(model, (p[0], GROUND, p[2]), (0, 40 * k, 0), 1.15)


def cooling_towers(t):
    for x, z in TOWERS:
        q = [(11.5, 0), (9.6, 5), (8.1, 11), (7.6, 16), (7.9, 20), (8.7, 25)]
        m = tk.matrix((x, GROUND, z))
        t.add(tk.lathe(q, "concrete", 32, 12, 6).moved(m), tk.lathe([(r - 0.4, y) for r, y in q[::-1][:4]], "concrete", 32, 12, 4).moved(m),
              tk.lathe([(8.8, 23.6), (8.95, 24.8)], "paint", 32, 12, 0.3).tinted(RED).moved(m),
              tk.lathe([(8.5, 21.2), (8.7, 22.4)], "paint", 32, 12, 0.3).tinted(WHITE).moved(m))
        t.particles("karticle_kollider_steam.xml", (x, 21, z), clip=180)
        for a in range(0, 360, 90):
            p = m @ tk.turned(h=a) @ tk.matrix((0, 25.2, 8.7))
            t.add(tk.sphere(0.28, "lamp", 8, 5).tinted((1, 0.1, 0.08)).moved(p))


def fountain(t):
    """Outside of the bend after the ramp: a jet of water as high as the one in Lake
    Geneva, some sailing boats, and the masts that bring the power."""
    high, rng = 74.0, np.random.default_rng(21)
    m = tk.matrix(JET)
    grey = (0.62, 0.66, 0.72)
    rod = lambda radius, *p: tk.tube(tk.Path3(p, False, 1.0, up="transport"), radius, "steel", 4, u=2, v=4).tinted(grey)
    t.add(tk.cylinder(4.5, 0.9, "concrete", 16, tile=4).moved(m), tk.cylinder(0.7, 1.8, "steel", 8).tinted(SILVER).moved(m),
          tk.lathe([(4.56, 0.5), (4.56, 0.8)], "lamp", 16).tinted((0.5, 0.8, 1.0)).moved(m))
    size = 128
    streak = tk.noise(size, 16, 4, 51)[:1] * 0.6 + tk.noise(size, 8, 5, 52) * 0.7
    t.material("spray", np.repeat(np.clip(streak * 1.5 - 0.45, 0, 1)[..., None], 3, 2), "add")
    up, down = tk.Mesh("spray"), tk.Mesh("spray")

    def skin(mesh, line, half, level, repeat):
        """Two crossed bands along a line, brightest in the middle of their width."""
        d = tk.unit(np.gradient(line, axis=0))
        for side in (np.cross(d, (0.0, 0, 1)), np.cross(d, (1.0, 0, 0))):
            side = tk.unit(side)
            p = np.concatenate([line + side * (half * x)[:, None] for x in (-1, 0, 1)])
            k = len(line)
            c = np.concatenate([level * 0, level, level * 0])[:, None] * (0.86, 0.94, 1.0)
            v = np.linspace(0, repeat, k)
            uv = np.stack([np.repeat((0, 0.5, 1.0), k), np.tile(v, 3)], 1)
            i = np.arange(k - 1)
            tri = np.concatenate([np.stack([i + a, i + a + 1, i + a + k + 1, i + a, i + a + k + 1, i + a + k], 1).reshape(-1, 3)
                                  for a in (0, k)])
            mesh.join(tk.Mesh("spray").add(p, (0, 1, 0), uv, tri, c).two_sided())
    w = np.linspace(0, 1, 12)
    skin(up, JET + (0, 1.5, 0) + np.stack([w ** 3 * 3, w * high, w * 0], 1), 1.0 + 3.4 * w ** 1.5, 1.0 - 0.35 * w ** 4, 3)
    # The wind takes the water to the south
    for k, (wide, level) in enumerate(((4.5, 0.75), (8.0, 0.4), (11.0, 0.22))):
        line = JET + (0, 1.5, 0) + np.stack([3 + w * (2 + 3 * k), high * (1 - w ** 1.8) + 1.5 * np.sin(w * 3.1), -w * (9 + 8 * k)], 1)
        skin(down, line, 3.0 + wide * w ** 0.7, level * np.sin(np.clip(w * 0.9 + 0.1, 0, 1) * math.pi) ** 0.7, 3)
    t.moving_picture(up, dy=0.5)
    t.moving_picture(down, dy=-0.3)
    # Boats with a lamp in the mast
    for x, z, h in ((206, -128, 30), (214, -96, 60), (252, -128, 10), (236, -62, 80), (204, -52, 35), (262, -198, 50)):
        q = tk.turned((x, GROUND + 0.1, z), h, rng.uniform(0.9, 1.3))
        sail = tk.Mesh("paint")
        for a, b, c in (((0, 1.6, -3.2), (0, 1.6, 0.3), (0, 10.5, 0.3)), ((0, 1.2, 0.8), (0, 1.0, 4.2), (0, 9.0, 0.8))):
            sail.add([a, b, c], (1, 0, 0), ((0, 0), (1, 0), (1, 2)), [[0, 2, 1]], (1.0, 0.95, 0.88))
        hull = tk.lathe([(0.2, 0.0), (1.0, 0.4), (1.25, 1.1), (0, 1.1)], "paint", 8, 2, 1).tinted(rng.choice([RED, NAVY, WHITE]))
        t.add(sail.two_sided().moved(q), hull.moved(q @ np.diag((1, 1, 3.6, 1))),
              tk.box((0.12, 9.8, 0.12), (0, 1, 0.5), "steel", faces="lrfb").moved(q),
              tk.box((0.35, 0.35, 0.35), (0, 10.8, 0.5), "lamp").tinted((1, 0.85, 0.5)).moved(q))
    # Masts from the south-east to the linac
    places = [(196, -292, 40), (150, -290, 85), (98, -287, 92), (46, -286, 92)]
    tips = []
    for x, z, h in places:
        q = tk.turned((x, GROUND, z), h)
        for sx in (-1, 1):
            for sz in (-1, 1):
                t.add(rod(0.22, (sx * 3.2, 0, sz * 3.2), (sx * 1.95, 12, sz * 1.95), (sx * 0.7, 24, sz * 0.7), (0, 38, 0)).moved(q))
            for low, a, b in ((0, 3.2, 2.36), (8, 2.36, 1.53), (16, 1.53, 0.7)):
                for k in (-1, 1):
                    t.add(rod(0.12, (k * a, low, sx * a), (0, low + 4, sx * (a + b) / 2), (-k * b, low + 8, sx * b)).moved(q))
        for y, wide in ((24, 9.0), (30, 6.5)):
            t.add(tk.box((2 * wide, 0.5, 0.5), (0, y, 0), "steel", 4).tinted(grey).moved(q))
        t.add(tk.sphere(0.6, "lamp", 6, 4).tinted((1, 0.12, 0.08)).moved(q @ tk.matrix((0, 38.2, 0))))
        tips.append([(q @ [sx * wide * 0.95, y - 1.6, 0, 1])[:3] for y, wide in ((24, 9.0), (30, 6.5)) for sx in (-1, 1)])
        for tip in tips[-1]:
            t.add(tk.cylinder(0.28, 1.7, "paint", 5).tinted((0.5, 0.25, 0.15)).moved(tk.matrix(tip)))
    for a, b in zip(tips, tips[1:]):
        for p, q in zip(a, b):
            w = np.linspace(0, 1, 9)[:, None]
            t.add(tk.tube(tk.Path3(p + (q - p) * w - tk.Y * 14 * w * (1 - w), False, 1.0, up="transport"), 0.09, "paint", 3).tinted((0.1, 0.1, 0.12)))


def ramp(t, road, at):
    """Up to the linac again: hoops of light, closer and closer, and jokes to read."""
    a, b = at["ramp"] + 22, at["ramp end"] + 6
    s = b - (b - a) * np.linspace(1, 0, 9) ** 1.35
    for i, x in enumerate(s):
        color = tk.blend(RAMP, LINAC, np.array(i / 8))
        m = road.matrix(x)
        t.add(machine.ring("lamp", 6, 7.4, 7.6, -0.14, 0.14, color, 0.0, faces="ifb").moved(m @ tk.matrix((0, -3.0, 0))),
              machine.ring("steel", 6, 7.6, 8.2, -0.45, 0.45, (0.4, 0.42, 0.5), 0.0).moved(m @ tk.matrix((0, -3.0, 0))))


SIGNS = [   # name, place, metres after it, side, lines, colour
    ("quench", "booster under", 44, 1, [("MIND THE QUENCH", 0.5), ("magnets may stop without warning", 0.34)], PS),
    ("higgs", "ps under", 40, -1, [("LOST: 1 HIGGS", 0.5), ("found 2012. thank you!", 0.34)], SPS),
    ("limit", "sps over", 26, 1, [("SPEED LIMIT  c", 0.5), ("strictly enforced by the universe", 0.34)], SPS),
    ("holes", "lhc end", 20, 1, [("SMALL BLACK HOLES", 0.5), ("please do not feed", 0.34)], RAMP),
    ("ramp", "ramp", 34, -1, [("NEXT PROTON: 25 ns", 0.5), ("have your charge ready", 0.34)], RAMP),
    ("anti", "ramp end", 24, -1, [("KEEP RIGHT", 0.5), ("antikarts keep left", 0.34)], LINAC),
    ("coffee", "linac", 24, 1, [("0 DAYS", 0.5), ("since the last coffee was spilled", 0.34)], LINAC)]


def signs(t, road, at):
    for name, place, more, side, lines, color in SIGNS:
        board(t, "s_" + name, lines, color, size=(512, 144))
        m = road.matrix(at[place] + more, side * 9.4, 2.4) @ tk.turned(h=side * 20)
        face = tk.panel(8.0, 2.25, "s_" + name)
        t.add(face.moved(m), face.moved(m @ tk.turned((0, 0, 0.34), 180)),      # for both directions
              tk.box((8.2, 2.45, 0.2), (0, -0.1, 0.14), "paint", 4).tinted(NAVY).moved(m))
        for x in (-3.2, 3.2):
            y = m[1, 3] - GROUND
            t.add(tk.box((0.22, y, 0.22), (x, -y, 0.2), "steel").tinted(IRON).moved(m))


# --------------------------------------------------------------------------- #
# Land
# --------------------------------------------------------------------------- #
def clip(polygon, normal, limit):
    """The part of a convex polygon where normal * point <= limit."""
    out = []
    for a, b in zip(polygon, np.roll(polygon, -1, 0)):
        x, y = a @ normal - limit, b @ normal - limit
        if x <= 0:
            out.append(a)
        if x * y < 0:
            out.append(a + (b - a) * x / (x - y))
    return np.array(out).reshape(-1, 2)


def flat(mesh, polygon, y, turn, tile, color, cell=24.0):
    """A level polygon in pieces of a square grid, as large faces look bent at high speed."""
    low, high = np.floor(polygon.min(0) / cell), np.ceil(polygon.max(0) / cell)
    c, s = math.cos(turn), math.sin(turn)
    for i in np.arange(low[0], high[0]):
        a = clip(clip(polygon, np.array((1.0, 0)), (i + 1) * cell), np.array((-1.0, 0)), -i * cell)
        for j in np.arange(low[1], high[1]) if len(a) > 2 else ():
            q = clip(clip(a, np.array((0, 1.0)), (j + 1) * cell), np.array((0, -1.0)), -j * cell)
            if len(q) < 3:
                continue
            uv = q @ np.array([(c, s), (-s, c)]) / tile
            tri = np.stack([np.zeros(len(q) - 2, int), np.arange(1, len(q) - 1), np.arange(2, len(q))], 1)
            e = q[1] - q[0], q[2] - q[0]
            if e[0][0] * e[1][1] - e[0][1] * e[1][0] > 0:
                tri = tri[:, ::-1]
            mesh.add(np.c_[q[:, 0], np.full(len(q), y), q[:, 1]], tk.Y, uv - np.round(uv.mean(0)), tri, color)


def tree(seed):
    """A round tree, 7 m high."""
    rng = np.random.default_rng(seed)
    crown = tk.Mesh("leaves")
    for x, y, z, r in ((0, 4.2, 0, 2.6),):
        p, n, uv, tri, _ = tk.sphere(r, "leaves", 7, 4).data
        shift = np.sin(p @ rng.normal(0, 1.6, (3, 3)) + rng.random(3) * 6).sum(1, keepdims=True)
        p = p * (1 + 0.07 * shift)
        shade = 0.55 + 0.45 * np.clip((p[:, 1:2] / r + 1) / 2, 0, 1)
        crown.add(p + (x, y, z), n, uv * (3, 2), tri, np.repeat(shade, 3, 1))
    trunk = tk.lathe([(0.3, 0), (0.18, 3.0)], "leaves", 3).tinted((0.42, 0.3, 0.22))
    return [crown, trunk]


def fir(seed):
    crown = tk.Mesh("leaves")
    for y, r, h in ((1.2, 2.3, 3.6), (3.2, 1.8, 3.4), (5.2, 1.25, 3.4)):
        p, n, uv, tri, _ = tk.lathe([(r, y), (0, y + h)], "leaves", 6, 4, 2).data
        crown.add(p, n, uv, tri, np.where(p[:, 1:2] < y + 0.1, 0.5, 1.0) * np.ones(3))
    return [crown, tk.lathe([(0.25, 0), (0.25, 1.6)], "leaves", 3).tinted((0.4, 0.28, 0.2))]


def houses(t, places):
    """Farmhouses with wide roofs. places: x, z, heading, size."""
    for i, (x, z, h, k) in enumerate(places):
        m = tk.turned((x, GROUND, z), h, k)
        w, d, y = 9.0, 7.0, 5.0
        colors = (1.0, 0.95, 0.85), (0.95, 0.85, 0.7), (0.9, 0.92, 0.95), (0.95, 0.75, 0.6)
        walls = tk.box((w, y, d), (0, 0, 0), "house", faces="lrfb")
        gable = tk.Mesh("paint")
        roof = tk.Mesh("paint")
        for s in (-1, 1):
            machine.quad(roof, (-w / 2 - 0.9, y + 3.3, 0), (w / 2 + 0.9, y + 3.3, 0), (w / 2 + 0.9, y - 0.6, s * (d / 2 + 0.9)),
                         (-w / 2 - 0.9, y - 0.6, s * (d / 2 + 0.9)), (0, 1, s), ((0, 0), (2, 0), (2, 1), (0, 1)))
            p = np.array([(s * w / 2, y, -d / 2), (s * w / 2, y, d / 2), (s * w / 2, y + 2.9, 0)])
            gable.add(p, (s, 0, 0), ((0, 0), (1, 0), (0.5, 1)), [[0, 1, 2]] if s < 0 else [[0, 2, 1]])
        t.add(walls.tinted(colors[i % 4]).moved(m), gable.tinted(colors[i % 4]).moved(m),
              roof.two_sided().tinted(((0.55, 0.22, 0.16), (0.42, 0.2, 0.17), (0.35, 0.25, 0.22))[i % 3]).moved(m),
              tk.box((0.9, 2.6, 0.9), (2.2, y + 1.4, 1.2), "paint", 4).tinted((0.6, 0.5, 0.45)).moved(m))


def church(t, x, z, h):
    m = tk.turned((x, GROUND, z), h)
    houses(t, [(x, z, h, 1.5)])
    q = m @ tk.matrix((-8.8, 0, 0))
    t.add(tk.box((4.6, 17, 4.6), (0, 0, 0), "paint", 4, max_edge=5).tinted((0.95, 0.92, 0.84)).moved(q),
          tk.cylinder(3.7, 11, "paint", 4, 0.0).tinted((0.3, 0.36, 0.42)).moved(q @ tk.turned((0, 17, 0), 45)))
    for a in range(0, 360, 90):
        t.add(tk.panel(1.3, 2.4, "lamp").tinted((1, 0.75, 0.4)).moved(q @ tk.turned(h=a) @ tk.matrix((0, 12.5, 2.34), (0, 0, -1))))


def land(t, road, dump, cow):
    rng = np.random.default_rng(12)
    # Fields: the cells of random points. Each has its own direction and crop
    step = 74.0
    seeds = np.array([(x + rng.uniform(-26, 26), z + rng.uniform(-26, 26)) for x in np.arange(-444, 445, step)
                      for z in np.arange(-500, 389, step)])
    kinds = [("grass", (0.4, 0.56, 0.26), 12), ("grass", (0.5, 0.62, 0.3), 12), ("crop", (0.92, 0.75, 0.32), 9),
             ("crop", (0.45, 0.6, 0.28), 14), ("crop", (0.95, 0.85, 0.2), 10), ("crop", (0.5, 0.36, 0.27), 12),
             ("grass", (0.36, 0.5, 0.24), 12)]
    meshes = {"grass": tk.Mesh("grass"), "crop": tk.Mesh("crop")}
    edge = np.array([(-460, -520), (460, -520), (460, 400), (-460, 400)], float)
    path = np.concatenate([road.p, dump.p])[:, [0, 2]]
    room = np.concatenate([np.full(len(road.p), 23.0), np.full(len(dump.p), 11.0)])
    special = [(PROTON[0], PROTON[2], 17), (BOTTLE[0], BOTTLE[2], 15), (-20, -260, 12), (-90, -216, 17), (-23, -70, 23),
               (-18, -148, 15)] + [(x, z, 15) for x, z in TOWERS]

    def free(p, margin=0.0):
        p = np.asarray(p, float)
        inside = np.sum((np.roll(LAKE, -1, 0) - LAKE)[:, 0] * (p - LAKE)[:, 1]
                        - (np.roll(LAKE, -1, 0) - LAKE)[:, 1] * (p - LAKE)[:, 0] < 3) == len(LAKE)
        return not inside and np.all(np.hypot(*(path - p).T) > room + margin) and \
            all(math.hypot(p[0] - x, p[1] - z) > r + margin for x, z, r in special)
    bushes = []
    for i, c in enumerate(seeds):
        q = edge
        for j in np.argsort(np.hypot(*(seeds - c).T))[1:14]:
            d = seeds[j] - c
            q = clip(q, d, d @ (seeds[j] + c) / 2)
        name, color, tile = kinds[rng.integers(len(kinds))]
        away = np.clip((np.hypot(*c) - 230) / 260, 0, 1)
        color = np.array(color) * rng.uniform(0.85, 1.1)
        flat(meshes[name], q, GROUND, rng.uniform(0, math.pi), tile, np.clip(tk.blend(color, HAZE, np.array(away * 0.6)), 0, 1))
        if np.hypot(c[0], c[1] + 50) < 270:                      # hedges and trees at the borders
            for a, b in zip(q, np.roll(q, -1, 0)):
                if rng.random() < 0.42 and a[0] + a[1] * 0.37 < b[0] + b[1] * 0.37:
                    for w in np.arange(0, np.linalg.norm(b - a), 6.5):
                        p = a + (b - a) / np.linalg.norm(b - a) * w + rng.normal(0, 0.8, 2)
                        if free(p):
                            bushes.append((p, rng.uniform(0.35, 1.1)))
    for m in meshes.values():
        t.add(m, chunk=200.0)
    # Groups of trees
    for _ in range(18):
        c = rng.uniform((-220, -300), (170, 200))
        for _ in range(rng.integers(5, 14)):
            p = c + rng.normal(0, 11, 2)
            if free(p):
                bushes.append((p, rng.uniform(0.8, 1.7)))
    kinds = [tree(1), tree(2), fir(3)]
    greens = [(0.34, 0.5, 0.22), (0.45, 0.56, 0.22), (0.22, 0.4, 0.26), (0.62, 0.5, 0.2)]
    for k, parts in enumerate(kinds):
        mine = [(p, s) for i, (p, s) in enumerate(bushes) if (0, 2, 1, 2)[i % 4] == k]
        places = [tk.turned((p[0], GROUND - 0.1, p[1]), rng.uniform(0, 360), s) for p, s in mine]
        colors = [greens[2] if k == 2 else greens[rng.choice(4, p=(0.45, 0.3, 0.1, 0.15))] for _ in mine]
        t.add(tk.copies(parts[0], places, colors), tk.copies(parts[1], places), chunk=150.0)
    print(len(bushes), "trees")
    # Lake, hills all round
    lake = tk.Mesh("water")
    flat(lake, LAKE[::-1], GROUND + 0.12, 0, 40, (1, 1, 1))
    t.add(lake)
    a = np.linspace(0, 2 * np.pi, 121)
    ridge = 22 + 13 * np.sin(a * 5 + 1) + 9 * np.sin(a * 11 + 2) + 5 * np.sin(a * 23)
    hill = tk.Mesh("grass")
    for r0, r1, y0, y1, c0, c1 in ((385, 455, 0.0, 0.75, 0.55, 0.75), (455, 520, 0.75, 1.0, 0.75, 0.9)):
        p = np.concatenate([np.stack([np.sin(a) * r, GROUND - 1 + ridge * y, np.cos(a) * r - 60], 1) for r, y in ((r0, y0), (r1, y1))])
        c = np.concatenate([np.tile(tk.blend((0.3, 0.45, 0.28), HAZE, np.array(k * 0.8)), (len(a), 1)) for k in (c0, c1)])
        i, k = np.arange(120), len(a)
        uv = np.stack([np.tile(a * 30 % 4, 2), np.repeat((0, 4), k)], 1)
        n = np.concatenate([np.stack([-np.sin(a), 2 + 0 * a, -np.cos(a)], 1)] * 2)
        hill.add(p, tk.unit(n), uv, np.stack([i, i + k, i + k + 1, i, i + k + 1, i + 1], 1), c)
    t.add(hill)
    # A village left of the flyover, and farms
    spots = [(-128, -128, 20), (-146, -140, 70), (-118, -146, -15), (-160, -120, 110), (-138, -104, 160), (-172, -142, 30),
             (-150, -166, 5), (-182, -112, 80), (-196, -134, 45), (-168, -92, 20), (68, 38, 60), (82, 22, 100), (-62, 38, 15),
             (-76, 54, 80), (72, -40, 140), (58, -62, 30), (170, -150, 0), (182, -168, 60), (40, -300, 20), (62, -314, 80),
             (-90, 190, 30), (-60, 204, 120), (40, 182, 70), (-200, 20, 20), (-214, 44, 70), (-150, -290, 40), (-170, -270, 10)]
    houses(t, [(x, z, h, 0.95 + 0.25 * ((i * 5) % 3)) for i, (x, z, h) in enumerate(spots) if free((x, z), -9)])
    church(t, -152, -124, 200)
    model = t.model("cow", cow)
    count = 0
    for c in ((66, 8), (-70, 20), (-30, 78), (52, 74), (-150, -60), (-84, -120)):
        for _ in range(3):
            p = c + rng.normal(0, 7, 2)
            if free(p, -4):
                t.place(model, (p[0], GROUND, p[1]), (0, rng.uniform(0, 360), 0))
                count += 1
    print(count, "cows")
    # Magnets that wait for their turn, beside the ramp
    yard = [tk.turned((x, GROUND + 2.15, z), 90) for x in (84, 93) for z in np.arange(-187, -178, 3.4)]
    for m in machine.dipole():
        t.add(tk.copies(m, yard))


# --------------------------------------------------------------------------- #
# Sky: the sun has just set behind the Jura, the Alps in the east still have light
# --------------------------------------------------------------------------- #
def sky(d):
    x, y, z = d[..., 0], d[..., 1], d[..., 2]
    high = np.degrees(np.arcsin(np.clip(y, -1, 1)))
    az = np.arctan2(x, z)
    west = 0.5 - 0.5 * x / np.maximum(np.hypot(x, z), 1e-6)
    ramp = lambda *stops: np.stack([np.interp(high, [s[0] for s in stops], [s[1][k] for s in stops]) for k in range(3)], -1)
    sunset = ramp((0, (1.0, 0.62, 0.3)), (5, (1.0, 0.52, 0.34)), (13, (0.86, 0.42, 0.46)), (26, (0.5, 0.33, 0.55)),
                  (48, (0.2, 0.22, 0.48)), (90, (0.07, 0.1, 0.27)))
    east = ramp((0, (0.62, 0.48, 0.6)), (7, (0.55, 0.42, 0.62)), (16, (0.34, 0.32, 0.58)), (34, (0.17, 0.21, 0.46)),
                (90, (0.07, 0.1, 0.27)))
    c = tk.blend(east, sunset, tk.smoothstep(west * 1.15 - 0.1))
    glow = np.exp(-((az + 1.75) / 0.5) ** 2 - (high / 12) ** 2)
    c = c + glow[..., None] * np.array((0.35, 0.22, 0.05))

    def fractal(u, v, seed, octaves=5):
        """Noise on a plane that repeats after 8 in u, with (u, v) of any size."""
        rng = np.random.default_rng(seed)
        out, weight, total, f = np.zeros_like(u), 1.0, 0.0, 1
        for _ in range(octaves):
            table = rng.random((64, 8 * f))
            a, b = u * f, v * f
            i, j = np.floor(a).astype(int), np.floor(b).astype(int)
            s, q = tk.smoothstep(a - i), tk.smoothstep(b - j)
            g = lambda k, m: table[(j + m) % 64, (i + k) % (8 * f)]
            out += weight * ((g(0, 0) * (1 - s) + g(1, 0) * s) * (1 - q) + (g(0, 1) * (1 - s) + g(1, 1) * s) * q)
            total, weight, f = total + weight, weight * 0.5, f * 2
        return out / total
    turn = (az / (2 * np.pi) + 0.5) * 8
    # Long clouds, pink from below
    cloud = tk.smoothstep((fractal(turn, high / 5.5 + 3, 5, 6) - 0.54) / 0.2) * tk.smoothstep((high - 4) / 8) * (1 - tk.smoothstep((high - 34) / 22))
    c = tk.blend(c, tk.blend((0.72, 0.42, 0.6), (1.0, 0.6, 0.42), west), cloud * 0.6)
    # Stars and a thin moon
    rng = np.random.default_rng(8)
    star = rng.random(x.shape)
    c = c + (np.clip((star - 0.9994) / 0.0006, 0, 1) * tk.smoothstep((high - 24) / 14))[..., None]
    moon = tk.unit(np.array((-0.72, 0.42, 0.55)))
    dark = tk.unit(moon + (-0.012, 0.007, -0.004))
    disk = np.clip((0.03 - np.arccos(np.clip(d @ moon, -1, 1))) / 0.0012, 0, 1)
    shade = np.clip((0.0285 - np.arccos(np.clip(d @ dark, -1, 1))) / 0.0012, 0, 1)
    c = tk.blend(c, (1.0, 0.97, 0.9), disk * (1 - shade))
    # Mountains: snow in the last sun in the south and east, dark forest in the west
    ridges = lambda seed, f, k: 1 - np.abs(2 * fractal(turn * f, high * 0 + k, seed, 6) - 1)
    peak = 4.2 + 8.0 * ridges(3, 2, 0.5) ** 2.2 + 2.4 * np.exp(-((az - 1.9) / 0.16) ** 2)
    peak = peak * tk.smoothstep((1.15 - np.abs(az - 1.95)) / 0.5) + 1.0
    rough = fractal(turn * 8 + high * 0.35, high * 0.5, 14, 4)
    lit = tk.smoothstep((rough - 0.42) / 0.16)
    snow = tk.smoothstep((high - peak * 0.38 + (rough - 0.5) * 3) / 1.2)
    rock = tk.blend((0.27, 0.26, 0.42), (0.52, 0.36, 0.46), lit)
    white = tk.blend((0.5, 0.45, 0.68), (1.0, 0.66, 0.6), lit)
    alps = tk.blend(tk.blend(rock, white, snow), (0.52, 0.42, 0.56), np.clip(1 - high / np.maximum(peak * 0.7, 1), 0, 1) * 0.7)
    c = tk.blend(c, alps, np.clip((peak - high) / 0.12, 0, 1))
    jura = 3.2 + 2.6 * fractal(turn * 2, high * 0 + 7.5, 25, 5) + 1.6 * np.cos(az + 1.6)
    c = tk.blend(c, tk.blend((0.3, 0.24, 0.36), (0.19, 0.19, 0.3), np.clip(high / 5, 0, 1)), np.clip((jura - high) / 0.12, 0, 1))
    grey = c.mean(-1, keepdims=True)
    return tk.blend(grey + (c - grey) * 0.68, HAZE, np.clip(-high / 1.5 + 0.2, 0, 1))


STEAM = """<?xml version="1.0"?>
<particles emitter="box" box_x="4" box_y="1" box_z="4">
    <spreading angle="12"/>
    <velocity  x="0.0008" y="0.0032" z="0.0004"/>
    <material  file="smoke.png"/>
    <rate      min="5" max="8"/>
    <lifetime  min="5000" max="7000"/>
    <size      min="5.0" max="8.0" x-increase-factor="1.4" y-increase-factor="1.4"/>
    <color     min="205 175 185" max="235 205 205"/>
</particles>
"""


def build(t, road, dump, at):
    """Everything. Returns the parts of the LHC that lie in a vault."""
    def model(name, size, axis, polygons=None):
        """A model from Meshy. Blender needs some seconds to reduce it, so the result is kept."""
        kept = MODELS / f"{name}_{polygons}.npz"
        if polygons and kept.exists():
            with np.load(kept) as d:
                m, picture = tk.Mesh(name).add(d["p"], d["n"], d["uv"], d["tri"]), d["picture"]
            low, high = m.bounds()
            m = m.moved(np.diag([size / (high - low)["xyz".index(axis)]] * 3 + [1.0]))
        else:
            m, picture, _ = tk.glb_to_mesh(MODELS / f"{name}.glb", size, axis, polygons, material=name)
            if polygons:
                p, n, uv, tri, _ = m.data
                np.savez_compressed(kept, p=p, n=n, uv=uv, tri=tri, picture=picture)
        if name == "generator":                 # its white burnt out in the evening sun
            white = picture.min(-1, keepdims=True) > 0.55 * picture.max()
            picture = np.where(white, picture * (0.6, 0.61, 0.65), picture).astype(picture.dtype)
        t.material(name, picture, smooth=0.25)
        return m
    people = []
    vaults = [(at[2] + 30, at[3] - 28), (at[3] + 28, at[4] - 30), (at[4] + 30, at[5] - 28),
              (at[5] + 28, at[6] - 28), (at[7] + 28, at[8] - 27), (at[8] + 29, at[1] - 27)]
    for i, (a, b) in enumerate(vaults):
        vault(t, road, a, b, LHC, open_=i != 1)
    monorail(t, road, *vaults[3])
    vault(t, road, at["sps over"] + 42, at["sps under"] - 70, SPS)
    vault(t, road, at["ps over"] + 24, at["ps under"] - 24, PS, side=-1, turf=False)
    edges(t, road, dump, at)
    embankment(t, road, dump, at, vaults)
    injectors(t, road, at, model("quadrupole", 3.0, "z", 560))
    control_room(t, road, model("desk", 6.2, "x", 1000), people)
    bottle(t)
    generator(t, model("generator", 17.0, "y", 1800))
    antimatter(t, model("trap", 9.0, "x", 2400), people)
    computer_centre(t, people)
    proton(t)
    cold_store(t, road, at, model("coldbox", 8.0, "y", 900))
    cooling_towers(t)
    fountain(t)
    ramp(t, road, at)
    signs(t, road, at)
    land(t, road, dump, model("cow", 3.4, "z", 320))
    # The crew: on the gangways of the halls, and beside the magnets
    for k, (_, _, before, after, _) in machine.DETECTORS.items():
        for s, side in ((-before + 5, 1), (-before + 8, -1)):
            people.append((road.at(at[k] + s, side * 15.0, 5.25), tk.heading(road.frame(at[k] + s)[1][:, 0] * -side
                                                                              - road.frame(at[k] + s)[1][:, 2])))
    for s, x in ((at["booster over"] + 28, 9.4), (at["ps over"] + 15, 9.3), (at["sps over"] + 15, -9.3), (at[3] + 21, -9.9),
                 (at[4] + 27, -9.6), (at[7] + 21, -9.9), (30, -10.0), (-30, -10.0)):
        people.append((road.at(s, x, 0.03), tk.heading(road.frame(s)[1][:, 0] * -np.sign(x) - road.frame(s)[1][:, 2])))
    crew = t.model("physicist", model("physicist", 2.3, "y", 420))
    for p, h in people:
        t.place(crew, p, (0, h, 0))
    tug = t.model("tug", model("tug", 6.5, "z", 1300))
    for s, x in ((at[4] + 41, -8.3), (at[8] - 37, -8.3)):   # where the beam is above the road
        q = road.matrix(s, x, 0.03, back=True)
        t.place(tug, q[:3, 3], tk.hpr(q[:3, 2], q[:3, 1]))
    t.files["karticle_kollider_steam.xml"] = lambda p: p.write_text(STEAM, encoding="utf-8", newline="\n")
    t.sky(sky, 1024)
    t.sun((110, 150, -90), diffuse=(255, 226, 198), ambient=(192, 186, 208))
    print(len(people), "people")
    return vaults
