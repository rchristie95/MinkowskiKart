"""The machine of the track Karticle Kollider: detectors and their halls, magnets,
radio cavities, collimators, beam dump and the two beams. Used by
generate_karticle_kollider.py. The detectors are free designs that only show how
the real ones are built.

Parts are made in coordinates of the road (x right, y up, z along it, origin on the
road) and placed with road.matrix(metre).
"""
import math

import numpy as np

import trackkit as tk

AXIS = 5.5                  # metres of the beam above the road in detectors
BORE = 9.0                  # radius of everything that stands round the road
SIDE = -7.9, 2.1            # of the beam beside the road, in the magnets
HALL = 16.5                 # half the width of a detector hall
# By default light moves with 5 m/s in the game, and nothing here is faster than that
BUNCHES = 6.9               # metres from one bunch to the next
PERIOD = 1.4                # seconds from one bunch to the next: 4.9 m/s
EVENT = 3 * PERIOD          # only every third time two bunches meet, something collides

RED, DARK_RED = (0.78, 0.12, 0.09), (0.45, 0.07, 0.06)
BLUE, NAVY = (0.1, 0.3, 0.8), (0.08, 0.13, 0.28)
SILVER, IRON, BLACK = (0.8, 0.82, 0.85), (0.3, 0.32, 0.36), (0.09, 0.1, 0.12)
ORANGE, YELLOW = (0.95, 0.42, 0.08), (0.95, 0.72, 0.1)
WHITE, GREEN, GOLD = (0.95, 0.95, 0.95), (0.16, 0.5, 0.32), (0.85, 0.6, 0.25)
# As the Doppler effect would have it: what comes towards you is blue
WITH_YOU, TOWARDS_YOU = (1.0, 0.42, 0.12), (0.2, 0.65, 1.0)


# --------------------------------------------------------------------------- #
# Materials. Most parts are "paint" or "steel" in a colour of their own.
# --------------------------------------------------------------------------- #
def materials(t):
    u, v = tk.grid(256)
    n = tk.noise(256, 6, 5, 11)
    # Plates of 2 m with screws, 4 m per picture
    edge = np.minimum(np.abs((u * 2 + 0.5) % 1 - 0.5), np.abs((v * 2 + 0.5) % 1 - 0.5)) / 2
    seam = edge < 0.004
    screw = np.hypot((u * 8) % 1 - 0.5, (v * 8) % 1 - 0.5) < 0.09
    screw &= (edge > 0.02) & (edge < 0.08)
    tone = 0.84 + 0.16 * n
    tone[seam] = 0.35
    tone[screw] = 0.5
    height = 0.3 * n - 0.6 * seam + 0.5 * screw
    normal = tk.normal_map(height, 3)
    picture = np.repeat(tone[..., None], 3, 2)
    t.material("paint", picture, smooth=0.3, normal=normal)
    # Not smoother: the reflections of OpenGL look like stains on it
    t.material("steel", picture * 0.95, smooth=0.3, metal=np.full((256, 256), 0.4), normal=normal)
    # Windings of coils and strips of detectors
    wave = 0.5 + 0.5 * np.cos(v * 2 * np.pi * 16)
    t.material("winding", np.repeat((0.45 + 0.55 * wave)[..., None], 3, 2), smooth=0.3,
               metal=np.full((256, 256), 0.3), normal=tk.normal_map(wave, 4))
    # Chambers: narrow boxes with boards, cables and small lights
    rng = np.random.default_rng(4)
    board = rng.random((16, 32))[(v * 16).astype(int), (u * 32).astype(int)]
    chamber = tk.blend((0.62, 0.65, 0.7), (0.85, 0.87, 0.9), board)
    frame = ((u * 4) % 1 < 0.05) | ((v * 4) % 1 < 0.05)
    chamber[frame] = (0.2, 0.22, 0.26)
    cable = np.abs((v * 4) % 1 - 0.5 - 0.03 * np.sin(u * 12.6)) < 0.035
    chamber[cable] = (0.08, 0.25, 0.6)
    light = (np.hypot((u * 32) % 1 - 0.5, (v * 16) % 1 - 0.5) < 0.22) & (board > 0.86)
    chamber[light] = (0.3, 1.0, 0.6)
    t.material("chamber", chamber, smooth=0.4, glow=light * 0.8)
    # Racks of electronics
    rack = tk.blend((0.05, 0.055, 0.07), (0.13, 0.14, 0.17), board)
    rack[((v * 16) % 1 < 0.12) | (np.abs(u - 0.5) > 0.47)] = (0.25, 0.26, 0.3)
    lamp = (np.hypot((u * 32) % 1 - 0.5, (v * 16) % 1 - 0.55) < 0.25) & (board > 0.55)
    colors = np.array([(0.2, 1.0, 0.5), (0.3, 0.7, 1.0), (1.0, 0.7, 0.2)])
    rack[lamp] = colors[(board * 97).astype(int) % 3][lamp]
    t.material("rack", rack, smooth=0.4, glow=lamp * 0.45)
    t.material("lamp", (1.0, 1.0, 1.0), "glow")
    t.material("floor", np.where((((u * 8) % 1 < 0.06) | ((v * 8) % 1 < 0.06))[..., None],
                                 (0.2, 0.21, 0.24), (0.36, 0.38, 0.42)) * tone[..., None], smooth=0.4)
    t.material("dipole", dipole_picture(), smooth=0.4)
    # The arrows point to the top of the picture
    arrow = ((v - np.abs(u - 0.5)) * 2 % 1) < 0.5
    t.material("chevron", np.where(arrow[..., None], (0.95, 0.72, 0.05), (0.07, 0.07, 0.08)),
               smooth=0.3, glow=arrow * 0.25)
    # Light that runs along: a bunch in every picture, for both directions
    v = tk.grid(8, 256)[1]
    away = np.minimum(v, 1 - v)
    pulse = np.exp(-(away / 0.07) ** 2) + 0.25 * np.exp(-(away / 0.18) ** 2) + 0.05
    t.material("pulse", np.repeat(np.clip(pulse, 0, 1)[..., None], 3, 2), "add")
    # and one that begins at once and fades, for the tracks of particles
    flash = np.exp(-v / 0.16) * (1 - tk.smoothstep((v - 0.8) / 0.15)) + 0.012
    t.material("flash", np.repeat(np.clip(flash, 0, 1)[..., None], 3, 2), "add")


def dipole_picture(size=512):
    """The cut through a dipole: vessel, shield, iron yoke, collars, coils, two beam pipes."""
    u, v = tk.grid(size)
    x, y = (u - 0.5) * 2, (0.5 - v) * 2
    r, a = np.hypot(x, y), np.arctan2(y, x)
    c = np.full((size, size, 3), 0.9)
    c[r < 0.9] = (0.55, 0.58, 0.62)
    c[r < 0.84] = (0.75, 0.76, 0.78)
    c[r < 0.74] = (0.27, 0.29, 0.33)                                   # iron
    c[(np.abs(r - 0.62) < 0.035) & (np.cos(a * 8) > 0.75)] = (0.05, 0.05, 0.06)
    c[(np.abs(x) < 0.52) & (np.abs(y) < 0.27)] = (0.72, 0.73, 0.76)    # collars
    for side in (-0.24, 0.24):
        q, b = np.hypot(x - side, y), np.arctan2(y, x - side)
        c[(q < 0.2) & (np.abs(np.sin(b)) < 0.88)] = (0.8, 0.42, 0.18)
        c[(q < 0.2) & ((q * 30) % 1 < 0.2)] = (0.3, 0.15, 0.08)
        c[q < 0.095] = (0.02, 0.02, 0.03)
    c[r > 0.985] = BLUE
    return c


# --------------------------------------------------------------------------- #
# Shapes round the beam
# --------------------------------------------------------------------------- #
def quad(mesh, a, b, c, d, out, uv, color=None, edge=4.0):
    """A face that looks to the direction out, with pieces of about edge metres."""
    a, b, c, d = (np.asarray(x, float) for x in (a, b, c, d))
    n = np.cross(b - a, d - a) + np.cross(d - c, b - c)
    if tk.dot(n, out) < 0:
        a, b, c, d = b, a, d, c
        uv = uv[1], uv[0], uv[3], uv[2]
    cuts = [max(1, math.ceil(np.linalg.norm(q) / edge)) for q in (b - a, d - a)]
    return mesh.quad(a, b, c, d, uv, cuts, color)


def ring(material, sides, r0, r1, z0, z1, color=None, turn=0.5, tile=4.0, only=None, faces="iofb"):
    """Frame with flat sides round the beam. r0, r1: to the middle of a side. only: which
    sides, faces: inside, outside, front (seen when you arrive) and back."""
    m = tk.Mesh(material)
    k = 1 / math.cos(math.pi / sides)
    at = lambda i, r, z: (r * k * math.sin((i + turn) * 2 * math.pi / sides),
                          AXIS + r * k * math.cos((i + turn) * 2 * math.pi / sides), z)
    for i in only if only is not None else range(sides):
        a = (i + 0.5 + turn) * 2 * math.pi / sides
        out = np.array([math.sin(a), math.cos(a), 0])
        w0, w1 = (2 * r * math.tan(math.pi / sides) / tile for r in (r0, r1))
        d, h = (z1 - z0) / tile, (r1 - r0) / tile
        if "i" in faces:
            quad(m, at(i, r0, z0), at(i + 1, r0, z0), at(i + 1, r0, z1), at(i, r0, z1), -out,
                 ((0, 0), (w0, 0), (w0, d), (0, d)), color)
        if "o" in faces:
            quad(m, at(i, r1, z0), at(i + 1, r1, z0), at(i + 1, r1, z1), at(i, r1, z1), out,
                 ((0, 0), (w1, 0), (w1, d), (0, d)), color)
        for f, z, n in (("f", z0, -1), ("b", z1, 1)):
            if f in faces:
                e = (w1 - w0) / 2
                quad(m, at(i, r1, z), at(i + 1, r1, z), at(i + 1, r0, z), at(i, r0, z), (0, 0, n),
                     ((0, 0), (w1, 0), (w1 - e, h), (e, h)), color)
    return m


def turned_part(profile, material, color=None, segments=36, height=AXIS, x=0.0, u=1.0, v=1.0):
    """Round part with the beam as its axis, from points (radius, z). With growing z the
    outside is seen, with falling z the inside."""
    m = tk.lathe(profile, material, segments, u, v)
    turn = np.eye(4)
    turn[:3, :3] = [[-1, 0, 0], [0, 0, 1], [0, 1, 0]]
    turn[:3, 3] = x, height, 0
    m = m.moved(turn)
    return m.tinted(color) if color else m


def bar(points, radius, material, color=None, sides=8, closed=False, tile=1.0, smooth=0.0):
    path = tk.Path3.through(points, closed, spacing=1.6 if closed or smooth else 2.6, smooth=smooth, curve=False,
                            up="transport")
    m = tk.tube(path, radius, material, sides, v=tile * 4, u=tile * 4, caps=not closed)
    return m.tinted(color) if color else m


def frame(material, w, h, z0, z1, color, open_w=6.7, open_h=10.0, low=-3.0, tile=4.0):
    """Wall across the road with a gate in it."""
    m = tk.Mesh(material)
    d = z1 - z0
    for x0, x1, y0, y1 in ((-w, -open_w, low, h), (open_w, w, low, h), (-open_w, open_w, open_h, h)):
        c = (x0 + x1) / 2, y0, (z0 + z1) / 2
        sides = "fblrt" if y0 < 0 else "fbdt"
        m.join(tk.box((x1 - x0, y1 - y0, d), c, material, tile, sides, max_edge=3.0))
    return m.tinted(color)


# --------------------------------------------------------------------------- #
# Detectors: lists of parts with z = 0 at the collision
# --------------------------------------------------------------------------- #
def alice():
    """Everything inside one huge red magnet with eight sides."""
    parts = []
    for z in (-10, -3, 4):
        parts += [ring("paint", 8, 11.6, 14.6, z, z + 6, RED),
                  ring("winding", 8, 10.7, 11.5, z - 0.4, z + 6.4, SILVER, tile=5)]
    for z in (-11.4, 10.4):                         # end plates, with the bolts of the doors
        parts.append(ring("paint", 8, 10.2, 15.0, z, z + 1.0, DARK_RED))
        parts.append(ring("steel", 8, 12.2, 12.8, z - 0.2, z + 1.2, SILVER))
    for i in range(8):                              # hinges of the doors
        a = (i + 1) * math.pi / 4
        p = np.array([math.sin(a) * 15, AXIS + math.cos(a) * 15, 0])
        parts.append(bar([p + (0, 0, -11.8), p + (0, 0, 11.8)], 0.5, "paint", YELLOW))
    # Drift chamber: a drum with copper strips and 18 sectors
    parts += [turned_part([(BORE, 7.6), (BORE, 0.25)], "winding", GOLD, 36, v=2),
              turned_part([(BORE, -0.25), (BORE, -7.6)], "winding", GOLD, 36, v=2),
              ring("chamber", 18, BORE + 0.05, 10.1, -8.0, -7.6, tile=2.2, faces="f"),
              ring("chamber", 18, BORE + 0.05, 10.1, 7.6, 8.0, tile=2.2, faces="b"),
              ring("lamp", 36, BORE - 0.05, BORE + 0.1, -0.25, 0.25, (0.4, 0.9, 1.0), faces="i")]
    for i in range(18):
        a = i * math.pi / 9
        p = np.array([math.sin(a), math.cos(a), 0]) * (BORE + 0.05) + (0, AXIS, 0)
        parts.append(bar([p + (0, 0, -8.1), p + (0, 0, 8.1)], 0.14, "steel", SILVER, 6))
    # Arm for the muons: absorber and a second magnet
    parts += [turned_part([(12.4, 14.0), (12.4, 14.8), (BORE + 0.2, 14.8)], "paint", IRON, 24),
              turned_part([(BORE + 0.2, 14.8), (BORE + 0.2, 14.0), (12.4, 14.0)], "paint", IRON, 24),
              frame("paint", 13.0, 17.2, 17.0, 20.0, BLUE, 9.2, 14.2)]
    for side in (-1, 1):
        for y in (3.0, 11.5):
            parts.append(bar([(side * 8.6, y, 16.2), (side * 9.0, y, 20.8)], 0.9, "winding", ORANGE, 10, tile=0.5))
    return parts


def cms():
    """Red iron wheels with silver chambers between the plates, and a coil inside."""
    parts = []
    for wheel in range(5):
        z = -17.0 + wheel * 7.0
        parts += [ring("steel", 24, BORE, 9.7, z + 0.2, z + 5.8, (0.5, 0.54, 0.62)),
                  ring("winding", 24, 9.7, 10.4, z + 0.5, z + 5.5, GOLD, tile=5)]
        for r0, r1, kind in ((10.4, 11.3, 1), (11.3, 11.8, 0), (11.8, 12.9, 1), (12.9, 13.4, 0),
                             (13.4, 14.6, 1), (14.6, 15.1, 0)):
            q = dict(faces="fbo" if r1 > 15 else "fb")
            if kind:
                parts.append(ring("paint", 12, r0, r1, z, z + 6, RED, **q))
                # the plates stand out, so they have an edge
                parts.append(ring("paint", 12, r0, r1, z - 0.02, z + 0.35, RED, faces="io"))
                parts.append(ring("paint", 12, r0, r1, z + 5.65, z + 6.02, RED, faces="io"))
            else:
                parts.append(ring("chamber", 12, r0, r1, z + 0.3, z + 5.7, tile=2.0, **q))
        for i in range(12):                     # feet of the plates
            a = i * math.pi / 6
            d = np.array([math.sin(a), math.cos(a), 0])
            for y in (z - 0.05, z + 6.05):
                parts.append(bar([d * 10.8 + (0, AXIS, y), d * 15.4 + (0, AXIS, y)], 0.16, "paint", DARK_RED, 4))
    # End cap: petals, one over the other
    for k, color in enumerate((GOLD, SILVER)):
        z = -18.0 + 0.18 * k
        parts.append(ring("chamber", 18, BORE + 0.1, 11.6, z, z + 0.3, color, tile=2.4, only=range(k, 18, 2)))
    parts.append(ring("paint", 12, BORE + 0.2, 11.2, -17.7, -17.1, DARK_RED))
    return parts


def atlas():
    """Eight long coils round the beam, and a wheel of chambers in front."""
    parts = []
    for i in range(8):
        a = (i + 0.5) * math.pi / 4
        d = np.array([math.sin(a), math.cos(a), 0])
        # A loop: along the inside, round the end, back on the outside
        p = [(9.9, -9.0), (9.9, 9.0), (10.5, 10.4), (11.6, 11.0), (13.8, 11.0), (14.9, 10.4),
             (15.5, 9.0), (15.5, -9.0), (14.9, -10.4), (13.8, -11.0), (11.6, -11.0), (10.5, -10.4)]
        points = [d * r + (0, AXIS, z) for r, z in p]
        parts.append(bar(points, 0.62, "steel", SILVER, 8, True, 1.0, 0.6))
        for z in np.arange(-8, 8.1, 3.2):       # orange belts and struts to the next coil
            for r in (9.9, 15.5):
                q = d * r + (0, AXIS, z)
                parts.append(bar([q - (0, 0, 0.35), q + (0, 0, 0.35)], 0.7, "paint", ORANGE, 6))
            parts.append(bar([d * 10.3 + (0, AXIS, z), d * 15.1 + (0, AXIS, z)], 0.22, "paint", ORANGE, 4))
        b = a + math.pi / 4
        e = np.array([math.sin(b), math.cos(b), 0])
        for z in (-8, -1.6, 4.8):
            parts.append(bar([d * 14.6 + (0, AXIS, z), e * 14.6 + (0, AXIS, z)], 0.28, "steel", IRON, 4))
        # Chambers between the coils
        parts.append(ring("chamber", 8, 12.4, 12.8, -8.5, 8.5, turn=1.0, only=[i], tile=2.6))
    # Calorimeter
    parts += [turned_part([(BORE, 5.2), (BORE, -5.2)], "winding", (0.55, 0.75, 0.68), 48, u=8),
              ring("paint", 32, BORE, 9.5, -5.3, -5.0, GREEN, faces="fb"),
              ring("paint", 32, BORE, 9.5, 5.0, 5.3, GREEN, faces="fb")]
    # Wheel: large and small sectors in turn
    for k, (color, z) in enumerate(((BLUE, -14.0), (GOLD, -13.4))):
        parts.append(ring("chamber", 16, BORE + 0.3, 15.8, z, z + 0.3, color, only=range(k, 16, 2), tile=2.6))
    for r in (BORE + 0.2, 12.4, 15.8):
        parts.append(ring("steel", 32, r, r + 0.3, -14.3, -13.0, SILVER))
    return parts


def lhcb():
    """One wall after the other, larger and larger, because its particles fly forwards."""
    parts = [frame("steel", 9.0, 12.0, -17.0, -14.0, SILVER, 6.9, 10.2),
             frame("paint", 10.4, 13.2, -12.2, -9.6, NAVY, 6.9, 10.4),
             ring("lamp", 32, BORE, BORE + 0.12, -13.2, -13.0, (0.6, 0.5, 1.0), faces="if", only=range(-11, 11))]
    # Magnet: yoke and two coils like saddles
    parts += [frame("paint", 13.2, 16.6, -7.0, 1.0, IRON, 9.6, 13.0)]
    for side in (-1, 1):
        for k in range(4):
            x = side * (8.4 + 0.28 * k)
            y0, y1 = 0.6 + 0.6 * k, 12.4 - 0.6 * k
            parts.append(bar([(x, y0, -7.6), (x, y1, -7.6), (x, y1, 1.6), (x, y0, 1.6)], 0.3,
                             "winding", ORANGE, 8, True, 0.6, 0.5))
    for i, z in enumerate((3.4, 4.8, 6.2)):         # tracking stations
        parts.append(frame("chamber", 12.6 + 0.4 * i, 15.4 + 0.4 * i, z, z + 0.35, (0.65, 0.85, 1.0), 6.9, 10.2, tile=3.0))
    parts += [frame("paint", 13.2, 16.4, 8.4, 11.0, BLACK, 7.0, 10.4),
              frame("lamp", 12.7, 15.9, 8.3, 8.4, (0.25, 0.2, 0.6), 7.4, 10.8, 1.0),
              frame("chamber", 13.3, 16.6, 12.4, 13.0, WHITE, 7.0, 10.6, tile=1.6),
              frame("paint", 13.4, 16.8, 13.2, 14.6, BLUE, 7.0, 10.6)]
    for i, z in enumerate((16.4, 18.2, 20.0)):      # iron and chambers for the muons
        parts += [frame("paint", 13.4 + 0.2 * i, 17.0 + 0.1 * i, z, z + 0.9, GREEN, 7.0, 10.8),
                  frame("chamber", 13.0 + 0.2 * i, 16.6 + 0.1 * i, z - 0.35, z - 0.05, GOLD, 7.2, 11.0, tile=2.4)]
    return parts


DETECTORS = {   # point: name, parts, hall before and after the collision, colour
    2: ("ALICE", alice, 24, 25, (1.0, 0.45, 0.35)),
    5: ("CMS", cms, 25, 25, (1.0, 0.85, 0.7)),
    8: ("LHCb", lhcb, 23, 25, (0.65, 0.75, 1.0)),
    1: ("ATLAS", atlas, 24, 14, (1.0, 0.75, 0.5))}


# --------------------------------------------------------------------------- #
# Halls
# --------------------------------------------------------------------------- #
def level(path):
    """The same line without its banks."""
    return tk.Path3(path.p, path.closed, path.width, 0.0)


def arch(half, low, wall, top, segments=13):
    """Outline from the right foot over the top to the left foot."""
    a = np.linspace(0, math.pi, segments + 1)
    return [(half, low)] + [(half * math.cos(x), wall + (top - wall) * math.sin(x)) for x in a] + [(-half, low)]


def hall(t, road, metre, before, after, color):
    p = level(road.part(metre - before, metre + after)).resampled(4)
    low = -3.6 - p.p[:, 1].max()            # the walls stand on the ground
    inside, outside = arch(HALL, -0.5, 11.0, 22.6), arch(HALL + 0.6, low, 11.3, 23.2)
    line = lambda q: [(0, x, y) for x, y in q]
    t.add(tk.sweep(p, line(inside), "concrete", u=4, v=4))
    t.add(tk.sweep(p, line(outside[::-1]), "concrete", u=4, v=4))
    for x0, x1 in ((-HALL, -6.1), (6.1, HALL)):
        t.add(tk.sweep(p, [(0, x0, -0.45), (0, x1, -0.45)], "floor", u=4, v=4))
    for side in (-1, 1):                    # ribs, gangway with a rail, lamps
        walk = [(0, HALL - 2.2, 5.0), (0, HALL - 2.2, 5.2), (0, HALL, 5.2)]
        t.add(tk.sweep(p, walk if side > 0 else [(0, -x, y) for _, x, y in walk[::-1]], "steel", u=4, v=4))
        under = [(0, HALL, 5.0), (0, HALL - 2.2, 5.0)]
        t.add(tk.sweep(p, under if side > 0 else [(0, -x, y) for _, x, y in under[::-1]], "steel", u=4, v=4))
        for y in (5.7, 6.2):
            t.add(tk.tube(p.beside(side * (HALL - 2.15), y).resampled(5), 0.05, "paint", 4).tinted(YELLOW))
    ribs = []
    for s in np.arange(0.4, p.length, 6.0):
        ribs.append(p.matrix(s))
    rib = tk.Mesh("concrete")
    q = arch(HALL, -0.5, 11.0, 22.6, 12)
    r = arch(HALL - 0.55, -0.5, 11.0, 22.05, 12)
    for a, b, c, d in zip(q, q[1:], r[1:], r):
        mid = np.array([-(c[0] + d[0]) / 2, 11.0 - (c[1] + d[1]) / 2, 0])
        for z in (-0.4, 0.4):
            quad(rib, (*a, z), (*b, z), (*c, z), (*d, z), (0, 0, z), ((0, 0), (1, 0), (1, .2), (0, .2)))
        quad(rib, (*d, -0.4), (*c, -0.4), (*c, 0.4), (*d, 0.4), mid, ((0, 0), (1, 0), (1, .2), (0, .2)))
    t.add(tk.copies(rib, ribs))
    lamp = tk.box((0.6, 0.25, 3.4), (0, 0, 0), "lamp")
    places = [p.matrix(s, x, y) for s in np.arange(4, p.length - 2, 7.5)
              for x, y in ((-9.5, 20.0), (9.5, 20.0), (-HALL + 0.5, 10.2), (HALL - 0.5, 10.2))]
    t.add(tk.copies(lamp, places).tinted(tk.blend(color, (1, 1, 1), 0.5)))
    racks = [p.matrix(s, side * (HALL - 0.75), -0.45) @ tk.turned((0, 0, 0), side * 90)
             for s in np.arange(3.0, p.length - 2, 1.7) for side in (-1, 1) if int(s / 1.7) % 7 not in (0, 1)]
    t.add(tk.copies(tk.box((1.6, 3.2, 1.0), (0, 0, 0), "rack", faces="blrt"), racks))
    # Both ends are open, so that the detector is seen from far away. A frame with light
    rim = tk.Mesh("concrete")
    border = tk.Mesh("lamp")
    a0, a1, a2 = (arch(HALL + d, low, 11.0, 22.6 + d) for d in (0.9, -0.3, -0.5))
    for q, r, mesh, z in ((a0, a1, rim, 0.5), (a1, a2, border, 0.45)):
        for a, b, c, d in zip(q, q[1:], r[1:], r):
            for w in (-z, z):
                quad(mesh, (*a, w), (*b, w), (*c, w), (*d, w), (0, 0, w), [(x / 4, -y / 4) for x, y in (a, b, c, d)])
            for (x0, y0), (x1, y1), k in ((a, b, 1), (d, c, -1)):
                quad(mesh, (x0, y0, -z), (x1, y1, -z), (x1, y1, z), (x0, y0, z),
                     (k * (x0 + x1) / 2, k * ((y0 + y1) / 2 - 8), 0), ((0, 0), (1, 0), (1, .2), (0, .2)))
    for s in (0.0, p.length):
        t.add(rim.moved(p.matrix(s)), border.tinted(color).moved(p.matrix(s)))
    # Each hall has the light of its lamps
    t.light(p.at(p.length / 2, 0, 9.0), [int(255 * (0.5 + 0.5 * c)) for c in color], 34, 3.6)
    return p


# --------------------------------------------------------------------------- #
# Beams
# --------------------------------------------------------------------------- #
class Beam:
    """Where the two beams run: beside the road in the magnets, above it in detectors
    and cavities. Bunches of both meet in every detector at the same moment."""

    def __init__(self, road, at):
        self.road, self.at = road, at
        self.start, self.end = at[2] - 10, at[1] + 8
        lateral, lift = SIDE
        # Metres between which they are above the road
        self.over = [(self.start - 99, at[2] + 25), (at[4] - 26, at[4] + 26), (at[5] - 25, at[5] + 25),
                     (at[6] - 24, at[6] + 36), (at[8] - 23, self.end + 99)]
        keys = []
        for a, b in self.over:
            keys += [(a - 17, 0), (a, 1), (b, 1), (b + 17, 0)]
        s = np.arange(self.start, self.end + 0.01, 1.0)
        up = tk.keys(s, keys)
        self.s, self.up = s, up
        frames = [road.frame(x) for x in s]
        point = lambda x, y: np.array([p + m[:, 0] * a + m[:, 1] * b for (p, m), a, b in zip(frames, x, y)])
        x, y = lateral * (1 - up), lift + (AXIS - lift) * up
        # The part between points 1 and 2 is under the ground: straight on, and down
        way = np.arange(1.0, 46.0)
        down = -(AXIS + 3.5) * tk.smoothstep((way - 14) / 26)
        near = np.min([np.abs(s - at[k]) for k in DETECTORS], axis=0)
        apart = 0.27 * tk.smoothstep((near - 6) / 14)

        def whole(x):
            p = point(x, y)
            for back in (True, False):
                d = tk.unit((p[0] - p[3] if back else p[-1] - p[-4]) * (1, 0, 1))
                more = (p[0] if back else p[-1]) + d * way[:, None] + tk.Y * down[:, None]
                p = np.concatenate([more[::-1], p] if back else [p, more])
            return tk.Path3(p, False, 1.0)
        self.line = whole(x)
        self.lines = [whole(x + e * apart) for e in (-1, 1)]
        # Pictures along the beam. They are whole numbers where the beams collide
        self.first = len(way)               # sample at metre start of the road
        meet = [self.first + np.argmin(np.abs(s - at[k])) for k in (2, 5, 8, 1)]
        way = self.line.s[meet]
        n = np.r_[0, np.cumsum(np.maximum(1, np.round(np.diff(way) / BUNCHES)))]
        a, b = way[0] / BUNCHES, (self.line.length - way[-1]) / BUNCHES
        self.phases = np.interp(self.line.s, np.r_[0, way, self.line.length], np.r_[-a, n, n[-1] + b])
        print("bunches between the detectors:", n, "every",
              np.round(np.diff(way) / np.diff(n), 1), "m")

    def index(self, s):
        """The sample of the line at metre s of the road."""
        return self.first + int(np.argmin(np.abs(self.s - s)))

    def beside(self, s, margin=4.0):
        """Whether the beams are beside the road there, for a magnet."""
        return all(not a - 17 - margin < s < b + 17 + margin for a, b in self.over)

    def draw(self, t):
        for line, color, way in zip(self.lines, (WITH_YOU, TOWARDS_YOU), (1, -1)):
            white, color = tk.blend(color, (1, 1, 1), 0.6), np.array(color)
            line, phases = tk.Path3(line.p[::4], False, 1.0), self.phases[::4]
            for radius, c, sides in ((0.13, white, 4), (0.5, color * 0.42, 5)):
                flow(t, *running(line, radius, phases, way, c, sides))


def flow(t, *meshes):
    """Light that moves in step with the bunches. Everything becomes one mesh, see flows."""
    t.__dict__.setdefault("moving", {}).setdefault(meshes[0].material, []).extend(meshes)


def flows(t):
    """At the end: a mesh for each speed. OpenGL draws few large ones faster than many."""
    for material, meshes in t.moving.items():
        t.moving_picture(tk.Mesh(material).join(*meshes), dy=1 / {"pulse": PERIOD, "flash": EVENT}[material])


def running(line, radius, phase, way=1, color=(1, 1, 1), sides=8, piece=12.0):
    """Tubes with light that runs forwards (way=1) or backwards. phase: pictures at each
    sample. A mesh for every twelve pictures, since their coordinates have to stay small."""
    a = np.linspace(0, 2 * math.pi, sides + 1)
    ring = lambda i: np.stack([np.sin(a), np.cos(a)], 1) @ np.stack([line.side[i], line.up[i]])
    out, i = [], 0
    while i < len(line) - 1:
        j = i + 1
        while j < len(line) - 1 and phase[j + 1] - phase[i] <= piece:
            j += 1
        shift, m, k = math.floor(phase[i]) + 4, tk.Mesh("pulse"), sides + 1
        n = np.concatenate([ring(x) for x in range(i, j + 1)])
        p = np.repeat(line.p[i:j + 1], k, 0) + n * radius
        v = np.repeat((phase[i:j + 1] - shift) * -way, k)
        q = (np.arange(j - i)[:, None] * k + np.arange(sides)).ravel()
        tri = np.stack([q, q + k, q + k + 1, q, q + k + 1, q + 1], 1)
        outwards = np.cross(p[tri[0, 1]] - p[tri[0, 0]], p[tri[0, 2]] - p[tri[0, 0]]) @ n[tri[0, 0]] > 0
        m.add(p, n, np.stack([np.full(len(v), 0.5), v], 1), tri if outwards else tri[:, ::-1], color)
        out.append(m)
        i = j
    return out


def collision(t, road, metre, seed, reach):
    """Tracks of particles that fly out when two bunches meet, and the cells they hit."""
    rng = np.random.default_rng(seed)
    m, place = tk.Mesh("flash"), road.matrix(metre, 0, AXIS)
    colors = [(1.0, 0.75, 0.2), (0.3, 1.0, 0.5), (0.3, 0.7, 1.0), (1.0, 0.3, 0.5), (0.9, 0.9, 1.0)]
    far = 0.43                                      # pictures to the wall: also 4.9 m/s
    for i in range(27):
        a = math.radians(rng.uniform(-118, 118))    # none goes down to the road
        z = rng.uniform(-0.8, 0.8) if reach < 14 else rng.uniform(-0.9, 1.1)
        muon = i % 9 == 0
        length = reach if muon else BORE - 0.15
        bend = rng.choice([-1, 1]) * rng.uniform(0.02, 0.25) * (0.3 if muon else 1)
        r = np.linspace(0.1, length, 6)
        q = np.stack([r * np.sin(a + bend * r / BORE * 2), r * np.cos(a + bend * r / BORE * 2), r * z], 1)
        line = tk.Path3(q, False, 1.0, up="transport")
        color = np.array((0.4, 0.9, 1.0) if muon else colors[rng.integers(len(colors))])
        v = -far * r / BORE
        for radius, k in ((0.035, 1.0), (0.12, 0.35)):
            for x in running(line, radius, -v + 0.001, 1, color * k, 3):
                m.join(x)
        if not muon:                                # a cell in the wall of the detector
            c = np.eye(4)
            c[:3, :3] = tk.basis((q[-1] - q[-2]) * (1, 1, 0), (0, 0, 1))
            c[:3, 3] = q[-1]
            size = rng.uniform(0.35, 1.1)
            cell = tk.panel(size, size, "flash", ((0.5, v[-1]),) * 4, (1, 1)).tinted(color)
            m.join(cell.moved(c).two_sided())
    star = tk.sphere(0.9, "flash", 12, 6)
    p, n, uv, tri, c = star.data
    m.add(p, n, uv * 0 + (0.5, -0.004), tri, (0.9, 0.95, 1.0))
    p, n, uv, tri, c = tk.sphere(2.0, "flash", 12, 6).data
    m.add(p, n, uv * 0 + (0.5, -0.004), tri, (0.2, 0.25, 0.4))
    flow(t, m.moved(place))


# --------------------------------------------------------------------------- #
# Along the ring
# --------------------------------------------------------------------------- #
def dipole():
    """Blue magnet of 7.6 m, open towards the road so that the beams are seen. Origin on
    the beam."""
    r, parts = 1.12, []
    whole = lambda z0, z1: turned_part([(r, z0), (r, z1)], "paint", BLUE, 14, 0, u=2, v=0.5)
    parts += [whole(-3.8, -2.0), whole(2.0, 3.8)]
    a = np.radians(np.linspace(145, 395, 12))       # the road is at 90 degrees
    shell = tk.Path3([(0, 0, -2.0), (0, 0, 0), (0, 0, 2.0)], False)
    for radius, material, color in ((r, "paint", BLUE), (r - 0.07, "steel", SILVER)):
        q = [(0, radius * math.sin(x), radius * math.cos(x)) for x in a]
        m = tk.sweep(shell, q if radius == r else q[::-1], material, u=4, v=4)
        parts.append(m.tinted(color))
    # The iron with coils fills the back of the window
    back = [(0, x * 0.98, y * 0.98) for x, y in ((-0.1, 0.72), (-0.1, 0.25), (-0.55, 0.25), (-0.55, -0.25),
                                                (-0.1, -0.25), (-0.1, -0.72))]
    parts.append(tk.sweep(shell, back[::-1], "winding", u=1.5, v=1.5, smooth=1).tinted(GOLD))
    hole = tk.Mesh("dipole")                        # round, without the corners of the panel
    b = np.linspace(0, 2 * math.pi, 15)
    p = np.r_[[(0, 0, 0)], np.stack([np.sin(b) * r, np.cos(b) * r, 0 * b], 1)]
    uv = np.stack([0.5 + p[:, 0] / (2 * r), 0.5 - p[:, 1] / (2 * r)], 1)
    i = np.arange(1, 15)
    hole.add(p, (0, 0, -1), uv, np.stack([i * 0, i, i + 1], 1))
    for z, back_ in ((2.0, False), (-2.0, True), (-3.8, False), (3.8, True)):
        m = hole.flipped() if back_ else hole
        parts.append(m.moved(tk.matrix((0, 0, z))))
    for z in (-3.55, 3.55, -2.12, 2.12):            # white belts
        parts.append(turned_part([(r + 0.025, z - 0.12), (r + 0.025, z + 0.12)], "paint", WHITE, 14, 0))
    bellows = [(0.55 + 0.1 * (k % 2), 3.8 + 1.4 * k / 6) for k in range(7)]
    parts.append(turned_part(bellows, "steel", SILVER, 10, 0))
    for z in (-2.7, 2.7):                           # feet
        parts.append(tk.box((1.5, 1.05, 0.5), (0, -2.1, z), "paint", 4).tinted(YELLOW))
    return parts


def shafts(t, beam):
    """Where the beam pipe goes into the ground."""
    for i in (6, -7):
        near = np.argmin(np.abs(beam.line.p[:60, 1] + 3.2)) if i > 0 else \
            len(beam.line) - 60 + np.argmin(np.abs(beam.line.p[-60:, 1] + 3.2))
        x, _, z = beam.line.p[near]
        well = [(3.4, 0), (3.4, 1.0), (2.6, 1.0), (2.6, 0.1), (0, 0.1)]
        t.add(tk.lathe(well[:4], "concrete", 24, 8, 1, smooth=False).moved(tk.matrix((x, -3.2, z))),
              tk.lathe(well[3:], "lamp", 24).tinted((0.05, 0.08, 0.16)).moved(tk.matrix((x, -3.2, z))))


def ring_magnets(t, road, beam, dump):
    parts, places = dipole(), []
    for s in np.arange(beam.start, beam.end, 9.0):
        m = road.matrix(s, *SIDE)
        if beam.beside(s):
            places.append(m)
    for m in parts:
        t.add(tk.copies(m, places))
    # The floor they stand on
    p = road.part(beam.start + 45, beam.end - 25)
    free = p.clear_of([dump], -(p.half + 3), 3.4) & p.clear_of([dump], -(p.half + 0.5), 1.0)
    for k in DETECTORS:                             # not in the halls
        s = p.s[:-1] + beam.start + 45
        free &= (s < at_hall(beam, k)[0] - 1) | (s > at_hall(beam, k)[1] + 1)
    q = [(-1, -5.0, -0.55), (-1, -5.0, 0.02), (-1, -0.4, 0.02)]
    t.add(tk.sweep(p, q, "floor", u=4, v=4, mask=free, caps=False))
    t.add(tk.sweep(p, [(-1, -0.4, -0.55), (-1, -5.0, -0.55)], "concrete", u=4, v=4, mask=free))
    print(len(places), "dipole magnets")
    return places


def at_hall(beam, k):
    return beam.at[k] - DETECTORS[k][2], beam.at[k] + DETECTORS[k][3]


def gantries(t, road, beam, dump, vaults=()):
    """Frames that carry the beam pipe where it runs above the road."""
    post, top = [], []
    for a, b in beam.over:
        for s in np.arange(a - 4, b + 5, 11.0):
            halls = any(at_hall(beam, k)[0] - 7 < s < at_hall(beam, k)[1] + 2 for k in DETECTORS)
            if halls or abs(s - beam.at[4]) < 27 or not beam.start < s < beam.end:
                continue
            if any(x < s < y for x, y in vaults):   # hangs from the roof of the tunnel
                m = road.matrix(s, 0, AXIS)
                t.add(ring("paint", 16, 0.5, 0.62, -0.5, 0.5, BLUE).moved(m @ tk.matrix((0, -AXIS, 0))),
                      tk.box((0.2, 3.2, 0.3), (0, 0.6, 0), "steel").tinted(IRON).moved(m))
                continue
            left = 6.4
            feet = road.at(s, -left)
            while dump.covers(feet, 1.2)[0]:        # beside the dump line, not on it
                left += 0.5
                feet = road.at(s, -left)
            for x in (-left, 6.4):
                post.append(road.matrix(s, x, -0.6))
            top.append((road.matrix(s, (6.4 - left) / 2, 7.4), left + 6.9))
    grey = (0.55, 0.58, 0.64)
    t.add(tk.copies(tk.box((0.35, 8.2, 0.35), (0, 0, 0), "steel", 4), post).tinted(grey))
    for m, w in top:
        t.add(tk.box((w, 0.4, 0.5), (0, 0, 0), "steel", 4).tinted(grey).moved(m),
              tk.box((w - 0.4, 0.12, 0.06), (0, 0.14, -0.28), "lamp", faces="fbd").tinted((0.2, 0.6, 1.0)).moved(m))
        shift = tk.matrix((w / 2 - 6.9 + 0.25, 0, 0))
        t.add(turned_part([(0.62, -0.5), (0.62, 0.5)], "paint", BLUE, 16, AXIS - 7.4).moved(m @ shift),
              turned_part([(0.5, 0.5), (0.5, -0.5)], "steel", SILVER, 16, AXIS - 7.4).moved(m @ shift),
              ring("paint", 16, 0.5, 0.62, -0.5, 0.5, WHITE, faces="fb").moved(m @ shift @ tk.matrix((0, -7.4, 0))),
              tk.box((0.2, 1.4, 0.3), (0, -1.35, 0), "steel").tinted(IRON).moved(m @ shift))


def cavities(t, road, beam):
    """Point 4: four hollow cells to drive through. Their light runs with the bunches."""
    s4 = beam.at[4]
    a = np.linspace(-1, 1, 11)
    cell = [(BORE + 2.6 * math.cos(x * math.pi / 2) ** 0.8, 5.0 * x) for x in a]
    outer = [(r + 0.25, z) for r, z in cell]
    waveguide = tk.Path3.through([(0, AXIS + 11.4, 0), (0, AXIS + 13.2, 0), (4, AXIS + 13.8, 0),
                                  (14.5, AXIS + 13.8, 0), (15.6, AXIS + 12.6, 0), (15.6, -3, 0)],
                                 False, spacing=1.6, smooth=0.8, curve=False, up=[0.0, 0.0, 1.0])
    k = [(0, -0.9, -0.45), (0, 0.9, -0.45), (0, 0.9, 0.45), (0, -0.9, 0.45), (0, -0.9, -0.45)]
    duct = tk.sweep(waveguide, k[::-1], "steel", u=2, v=2, smooth=1).tinted(SILVER)
    for x in (-18, -6, 6, 18):
        m = road.matrix(s4 + x)
        t.add(*(q.moved(m) for q in (
            turned_part(cell[::-1], "winding", (0.95, 0.55, 0.3), 26, v=1.2),
            turned_part(outer, "steel", (0.85, 0.6, 0.45), 20, u=6, v=3),
            ring("steel", 26, BORE, BORE + 0.9, -5.2, -4.95, SILVER, tile=3),
            ring("steel", 26, BORE, BORE + 0.9, 4.95, 5.2, SILVER, tile=3), duct)))
        # Klystron at the foot of the waveguide
        k = [(1.3, 0), (1.3, 2.4), (0.8, 2.6), (0.8, 5.2), (1.0, 5.4), (1.0, 6.6), (0, 6.6)]
        foot = m[:3, 3] + m[:3, 0] * 18.2
        t.add(tk.lathe(k, "paint", 18, 2, 2).tinted(ORANGE).moved(tk.matrix((foot[0], -3.2, foot[2]))))
        lights = tk.Mesh("pulse")
        for z in (-5.1, 5.1):               # rings that light up when a bunch passes
            i = beam.phases[beam.index(s4 + x + z)]
            for way, color in ((1, WITH_YOU), (-1, TOWARDS_YOU)):
                w = -way * (i % 1)
                for r, d, c in ((BORE - 0.1, 0.14, 1.0), (BORE - 0.25, 0.5, 0.35)):
                    q = ring("pulse", 26, r, r + 0.12, z - d, z + d, np.array(color) * c, faces="if")
                    p, n, uv, tri, col = q.data
                    lights.add(p, n, uv * 0 + (0.5, w), tri, col)
        flow(t, lights.moved(m))
        if x == 6:
            t.light(road.at(s4, 0, 8.5), (255, 170, 110), 24, 2.0)


def collimators(t, road, at, width, wall_height=2.1):
    """Points 3 and 7: jaws that close in on the road, and marks on it."""
    for k in (3, 7):
        part = road.part(at[k] - 26, at[k] + 26)
        s = part.s - 26
        for side in (-1, 1):
            fill = width / 2 - part.half + 1.6
            high = 1.02 + (wall_height - 1.02) * tk.smoothstep((14 - np.abs(s)) / 5)
            jaw = lambda f, a, b: [(side, side * x, y) for x, y in ((a, b), f)][::side]
            face = [(1, -0.02, 0.02), (1, -0.02, high)]
            top = [(1, -0.02, high), (1, fill, high)]
            back = [(1, fill, high), (1, fill, -0.5)]
            turn = lambda q: q if side > 0 else [(-1, -x, y) for _, x, y in q[::-1]]
            middle = np.abs(s[:-1] + part.spacing / 2) < 8.5
            t.add(tk.sweep(part, turn(face), "warning", u=2.1, v=2.1, mask=~middle),
                  tk.sweep(part, turn(face), "steel", u=4, v=4, mask=middle).tinted(GOLD),
                  tk.sweep(part, turn(top), "steel", u=4, v=4).tinted(SILVER),
                  tk.sweep(part, turn(back), "steel", u=4, v=4).tinted(IRON))
            # The jaws are hot where the edge of the beam hits them
            hot = [(1, -0.05, 0.75), (1, -0.05, 0.95)]
            t.add(tk.sweep(part, turn(hot), "lamp", mask=middle).tinted((1.0, 0.35, 0.08)))
            line = [(1, -0.45, 0.035), (1, -0.25, 0.035)]
            t.add(tk.sweep(part, turn(line), "lamp").tinted((0.9, 0.65, 0.1)))
        # Two frames with motors that move the jaws
        for z in (-8.5, 8.5):
            m = road.matrix(at[k] + z)
            for x in (-1, 1):
                t.add(tk.box((0.9, 5.6, 0.9), (x * 6.2, -0.5, 0), "paint", 4).tinted(YELLOW).moved(m))
                t.add(turned_part([(0, -0.8), (0.4, -0.8), (0.4, 0.8), (0, 0.8)], "steel", SILVER, 12, 0)
                      .moved(m @ tk.matrix((x * 5.6, 2.6, 0), (1, 0, 0))))
            t.add(tk.box((13.3, 0.7, 0.7), (0, 4.9, 0), "paint", 4).tinted(YELLOW).moved(m))
        # Arrows on the road that point to the middle
        for z in (-34, -29):
            for side in (-1, 1):
                m, a = road.matrix(at[k] + z), 5.0 * side
                q = [(a, 0.05, -1.3), (a, 0.05, 1.3), (a - 3.2 * side, 0.05, 1.3), (a - 3.2 * side, 0.05, -1.3)]
                t.add(quad(tk.Mesh("chevron"), *q, (0, 1, 0), ((0, 1.6), (1, 1.6), (1, 0), (0, 0))).moved(m))


def beam_dump(t, road, beam, dump, apart):
    """Point 6: a tunnel into the rock with a hot block of graphite at its end, and the
    bunches that are thrown out of the ring."""
    _, side, _ = road.nearest(dump.p)
    room = np.abs(side) - road.half[0] - dump.half
    begin = dump.s[np.argmax(room > 2.2)]
    p = dump.part(begin, dump.length)
    inside = [(1, 0.55, -0.4)] + [(math.cos(a), 0.55 * math.cos(a), 2.6 + 3.2 * math.sin(a))
                                  for a in np.linspace(0, math.pi, 13)] + [(-1, -0.55, -0.4)]
    outside = [(k * 1.0, x + (0.5 if x > 0.01 else -0.5 if x < -0.01 else 0), y + (0.5 if y > 3 else 0))
               for k, x, y in inside][::-1]
    t.add(tk.sweep(p, inside, "concrete", u=4, v=4), tk.sweep(p, outside, "concrete", u=4, v=4))
    face = tk.Mesh("warning")
    half = dump.half[0]
    a, b = ([(k * half + x, y) for k, x, y in q] for q in (inside, outside[::-1]))
    for q0, q1, r1, r0 in zip(a, a[1:], b[1:], b):
        quad(face, (*q0, 0), (*q1, 0), (*r1, 0), (*r0, 0), (0, 0, -1),
             [(x / 2, -y / 2) for x, y in (q0, q1, r1, r0)])
    t.add(face.moved(p.matrix(0)))
    for s in np.arange(3, p.length - 6, 4.0):       # red lamps, closer and closer together
        for x in (-1, 1):
            t.add(tk.box((0.15, 0.25, 1.6), (x * (half + 0.45), 2.4, 0), "lamp").tinted((1, 0.12, 0.05)).moved(p.matrix(s)))
    t.light(p.at(16, 0, 3.8), (255, 60, 30), 18, 1.2)
    # The block stands behind the surface that rescues
    end = dump.matrix(dump.length - 2.4)
    glow = [(0.0, (1.0, 0.95, 0.7)), (0.7, (1.0, 0.6, 0.15)), (1.5, (0.8, 0.16, 0.03)), (2.4, (0.12, 0.05, 0.04))]
    for (r0, c0), (r1, c1) in zip(glow, glow[1:]):
        m = turned_part([(r0, 0), (r1, 0)], "lamp", None, 28, 2.4)
        q, n, uv, tri, _ = m.data
        r = np.hypot(q[:, 0], q[:, 1] - 2.4)
        t.add(tk.Mesh("lamp").add(q, n, uv, tri, np.where((r < (r0 + r1) / 2)[:, None], c0, c1)).moved(end))
    t.add(turned_part([(2.4, 0.02), (3.1, -0.2), (3.1, 2.0)], "steel", IRON, 28, 2.4).moved(end),
          tk.box((2 * half + 1.2, 7, 0.6), (0, -0.8, 0.5), "steel", 4).tinted(IRON).moved(end))
    t.light(end[:3, 3] - end[:3, 2] * 2 + (0, 2.5, 0), (255, 140, 50), 14, 1.2)
    # Beam that leaves the ring: from the pipe above the road into the block
    s = np.arange(4.0, dump.length - 2.4, 1.0)
    way = tk.smoothstep((s - 4) / 26)
    line = np.array([dump.at(x, 0, AXIS - 0.9 * w if x < 40 else AXIS - 0.9 - 2.2 * tk.smoothstep((x - 40) / 18))
                     for x, w in zip(s, way)])
    j, _, _ = road.nearest(line[:1])
    line[:] = line + (1 - way)[:, None] * (beam.line.p[beam.index(j[0])] - line[0])
    path = tk.Path3(line, False, 1.0)
    phase = beam.phases[beam.index(j[0])] + path.s / BUNCHES
    for radius, c, sides in ((0.09, (1.0, 0.8, 0.6), 6), (0.22, (0.8, 0.2, 0.08), 8), (0.5, (0.3, 0.07, 0.03), 10)):
        flow(t, *running(path, radius, phase, 1, c, sides))
    return begin


def build(t, road, dump, apart, at, width, vaults=()):
    beam = Beam(road, at)
    beam.draw(t)
    for k, (name, parts, before, after, color) in DETECTORS.items():
        hall(t, road, at[k], before, after, color)
        for m in parts():
            # Every part in the frame of the road next to it, since the road bends
            p, n, uv, tri, c = m.data
            z = (p[:, 2].min() + p[:, 2].max()) / 2
            t.add(m.moved(road.matrix(at[k] + z) @ tk.matrix((0, 0, -z))))
        collision(t, road, at[k], k, 14.5)
    shafts(t, beam)
    ring_magnets(t, road, beam, dump)
    gantries(t, road, beam, dump, vaults)
    cavities(t, road, beam)
    collimators(t, road, at, width)
    beam_dump(t, road, beam, dump, apart)
    return beam
