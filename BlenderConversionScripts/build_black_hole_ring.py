"""Builds the ring with two lasers that makes black holes, its boom and its laser
beam. Game coordinates: +X right, +Y up, +Z forward.

Usage: python build_black_hole_ring.py <out dir>

mk_ring.spm       ring around the origin in the X-Z plane with the radius 1, and two
                  lasers at +X and -X that look to its centre
mk_ring_boom.spm  boom from the origin to z = 1, stretched by the game
mk_ring_magnet.spm  magnet at the end of the boom, with its real size. It holds the
                  tube of the ring at the origin, and +Z goes to the centre of the ring
mk_ring_beam.spm  laser beam from the origin to z = 1, stretched by the game
Needs numpy and Pillow."""
import sys
from pathlib import Path
import numpy as np
from PIL import Image
sys.path.insert(0, str(Path(__file__).parent))
from split_kart_wheels import write_spm

out = Path(sys.argv[1])
# --- texture: rows from the top, see the names below. Worn steel for the pipes,
# darker steel, hazard stripes, copper, warning lamps and the lens of the lasers
SIZE = 512
STEEL, DARK, STRIPES, COPPER = (.01, .39), (.42, .54), (.57, .69), (.72, .78)
LAMP, LENS = (.84, .84), (.95, .95)
rng = np.random.default_rng(7)
def noise(cells_x, cells_y):
    """Smooth noise from -1 to 1 that repeats from left to right."""
    n = rng.uniform(-1, 1, (cells_y, cells_x))
    n = np.concatenate([n[:, -2:], n, n[:, :2]], 1)
    scale = SIZE // cells_x
    image = Image.fromarray(n.astype("float32")).resize(
        (scale * (cells_x + 4), SIZE), Image.BICUBIC)
    return np.asarray(image)[:, 2 * scale:2 * scale + SIZE, None]
x, y = np.meshgrid((np.arange(SIZE) + .5) / SIZE, (np.arange(SIZE) + .5) / SIZE)
x, y = x[..., None], y[..., None]
grime = .5 * noise(8, 8) + .3 * noise(32, 32) + .2 * noise(128, 128)
brushed = noise(8, 256)
rust = np.clip(2.5 * (.6 * noise(16, 16) + .4 * noise(64, 64)) - .75, 0, 1)
steel = np.array([104, 107, 110]) * (1 + .3 * grime + .1 * brushed)
steel = steel * (1 - .6 * rust) + np.array([112, 62, 34]) * .6 * rust
weld = np.abs(x - .5) * SIZE                        # a weld seam around the pipe
steel = np.where(weld < 5, np.array([138, 134, 128]) *
                 (.8 + .25 * np.cos(y * SIZE * 1.1)), steel)
steel = np.where((weld >= 5) & (weld < 11), steel * .6, steel)
dark = np.array([62, 65, 70]) * (1 + .3 * grime + .15 * brushed)
paint = np.where((x * 8 + y * SIZE / 64) % 1 < .5, np.array([214, 158, 28]),
                 np.array([30, 30, 32])) * (1 + .2 * grime)
chipped = np.clip(6 * (.5 * noise(32, 32) + .5 * noise(128, 128)) - 1.8, 0, 1)
paint = paint * (1 - chipped) + steel * chipped
copper = np.array([164, 98, 58]) * (1 + .3 * grime)
rgb = steel
for start, colour in ((.405, dark), (.555, paint), (.705, copper),
                      (.79, np.array([255, 150, 40])), (.89, np.array([140, 215, 255]))):
    rgb = np.where(y < start, rgb, colour)
Image.fromarray(rgb.clip(0, 255).astype("uint8")).save(out / "mk_ring.png")

triangles = []
def add(p, n, uv):
    """A triangle whose front is on the side of its normals."""
    t = np.concatenate([p, n, uv], 1)
    if np.linalg.norm(np.cross(p[1] - p[0], p[2] - p[0])) < 1e-10:
        return
    if np.dot(np.cross(p[1] - p[0], p[2] - p[0]), n.sum(0)) < 0:
        t = t[[0, 2, 1]]
    triangles.append(t)

def grid(rows, columns, point):
    """point(i, j) returns position, normal and texture coordinates."""
    for i in range(rows):
        for j in range(columns):
            q = [point(i, j), point(i + 1, j), point(i + 1, j + 1),
                 point(i, j + 1)]
            for t in ((0, 1, 2), (0, 2, 3)):
                p, n, uv = (np.array([q[k][c] for k in t], float)
                            for c in range(3))
                yield p, n, uv


def lathe(centre, axis, profile, material, sides=20, repeat=1):
    """Turns a profile of (distance along the axis, radius) around the axis. All its
    edges are sharp."""
    centre, axis = np.array(centre, float), np.array(axis, float)
    side = np.cross(axis, [0, 1, 0] if abs(axis[1]) < .8 else [1, 0, 0])
    side /= np.linalg.norm(side)
    up = np.cross(axis, side)
    for (z0, r0), (z1, r1) in zip(profile, profile[1:]):
        def point(i, j):
            a = 2 * np.pi * j / sides
            n = side * np.cos(a) + up * np.sin(a)
            normal = n * (z1 - z0) - axis * (r1 - r0)
            return (centre + axis * (z1 if i else z0) + n * (r1 if i else r0),
                    normal / np.linalg.norm(normal),
                    [repeat * j / sides, material[i]])
        for t in grid(1, sides, point):
            add(*t)

def around(a):
    """The directions away from the centre and along the ring at an angle."""
    return (np.array([np.cos(a), 0, np.sin(a)]), np.array([-np.sin(a), 0, np.cos(a)]))

def pipe(radius, side, height, material, steps, sides, repeat):
    """A pipe all around the ring, beside the middle of its tube."""
    def point(i, j):
        outwards, _ = around(2 * np.pi * i / steps)
        b = 2 * np.pi * j / sides
        n = outwards * np.cos(b) + np.array([0, np.sin(b), 0])
        return (outwards * (1 + side) + [0, height, 0] + n * radius, n,
                [repeat * i / steps, material[0] +
                 (material[1] - material[0]) * j / sides])
    for t in grid(steps, sides, point):
        add(*t)

TUBE = .05
pipe(TUBE, 0, 0, STEEL, 96, 16, 8)
pipe(.012, .046, .052, COPPER, 96, 6, 8)
pipe(.012, .046, -.052, DARK, 96, 6, 8)
# Pairs of round flanges with bolts, and a warning lamp on the inside of each
for k in range(8):
    outwards, along = around(2 * np.pi * (k + .5) / 8)
    for s in (1, -1):
        lathe(outwards, along * s, [(.004, TUBE), (.004, .088), (.022, .088),
                                    (.026, .084), (.026, .062), (.05, TUBE)], DARK)
        for b in range(8):
            b = 2 * np.pi * (b + .5) / 8
            n = outwards * np.cos(b) + np.array([0, np.sin(b), 0])
            lathe(outwards + n * .074, along * s,
                  [(.024, .0075), (.035, .0075), (.035, 0)], STEEL, 6)
    lathe(outwards, along, [(-.004, .076), (.004, .076)], COPPER)
    lathe(outwards * .92, -outwards, [(0, .011), (.008, .009), (.012, 0)], LAMP, 8)
# The lasers: a drum around the tube with hazard stripes, and a barrel with cooling
# fins that ends in a glowing lens at x = .72
for x in (1, -1):
    for s in (1, -1):
        lathe([x, 0, 0], [0, 0, s], [(.075, .092), (.075, .106), (.1, .106),
                                     (.106, .1), (.106, .075), (.15, TUBE)], DARK, 24)
    lathe([x, 0, 0], [0, 0, 1], [(-.075, .094), (.075, .094)], STRIPES, 24, 1)
    barrel = [(.08, .062)]
    for fin in range(5):
        z = .115 + fin * .019
        barrel += [(z, .044), (z, .064), (z + .008, .064), (z + .008, .044)]
    barrel += [(.215, .044), (.215, .05), (.245, .05), (.262, .036), (.27, .036),
               (.27, .027), (.262, .027)]
    lathe([x, 0, 0], [-x, 0, 0], barrel, DARK, 18)
    lathe([x, 0, 0], [-x, 0, 0], [(.262, .027), (.274, .018), (.28, 0)], LENS, 18)
print("ring", write_spm(out / "mk_ring.spm", np.array(triangles), "mk_ring.png"))

# A steel pipe with a foot, a flange in the middle and a striped sleeve
triangles = []
lathe([0, 0, 0], [0, 0, 1], [(0, .062), (.06, .062), (.075, .036)], DARK, 14)
lathe([0, 0, 0], [0, 0, 1], [(.07, .034), (.8, .034)], STEEL, 14)
lathe([0, 0, 0], [0, 0, 1], [(.42, .034), (.42, .054), (.455, .054), (.455, .034)],
      DARK, 14)
lathe([0, 0, 0], [0, 0, 1], [(.7, .034), (.7, .046), (1, .046), (1, 0)], STRIPES, 14)
print("boom", write_spm(out / "mk_ring_boom.spm", np.array(triangles),
                        "mk_ring.png"))

# The magnet: a round horseshoe with two coils in the Y-Z plane. The tube of the
# ring goes through the origin, and the lasers between the poles.
ARC, OPEN, ARC_STEPS = .13, np.radians(48), 60
def horseshoe(i, j):
    a = OPEN + (2 * np.pi - 2 * OPEN) * i / ARC_STEPS
    out_ = np.array([0, np.sin(a), np.cos(a)])
    b = 2 * np.pi * j / 12
    n = out_ * np.cos(b) + np.array([np.sin(b), 0, 0])
    return out_ * ARC + n * .021, n, [i / 15, STEEL[0] + (STEEL[1] - STEEL[0]) * j / 12]
triangles = []
for t in grid(ARC_STEPS, 12, horseshoe):
    add(*t)
for s in (1, -1):
    def on_arc(degrees):
        """The point at this angle, and the direction towards the back."""
        a = s * np.radians(degrees)
        return (np.array([0, np.sin(a), np.cos(a)]) * ARC,
                np.array([0, np.cos(a), -np.sin(a)]) * s)
    for k in range(9):                                      # the windings
        centre, along = on_arc(76 + 6.5 * k)
        lathe(centre, along, [(-.0075, .024), (-.004, .034), (.004, .034),
                              (.0075, .024)], COPPER, 12)
    for degrees in (69, 135):                               # the ends of the coil
        centre, along = on_arc(degrees)
        lathe(centre, along, [(-.006, .02), (-.006, .042), (.006, .042),
                              (.006, .02)], DARK, 14)
    centre, along = on_arc(48)                              # a pole
    lathe(centre, -along, [(-.02, .021), (-.016, .028), (.006, .028), (.012, .02)],
          DARK, 14)
    lathe(centre, -along, [(.011, .02), (.016, .012), (.018, 0)], LENS, 14)
# The drum that joins it to the boom
lathe([0, 0, -ARC], [0, 0, -1], [(-.03, 0), (-.03, .04), (-.02, .052), (.045, .052),
                                 (.055, .04), (.055, 0)], DARK, 18)
lathe([0, 0, -ARC], [0, 0, -1], [(0, .054), (.025, .054)], COPPER, 18)
print("magnet", write_spm(out / "mk_ring_magnet.spm", np.array(triangles),
                          "mk_ring.png"))

# --- beams -------------------------------------------------------------------
W, H = 64, 64
u = (np.arange(W) + .5) / W
v = np.abs((np.arange(H)[:, None] + .5) / H * 2 - 1)
core, glow = np.exp(-(v / .22) ** 2), np.clip(1 - v, 0, 1) ** 1.6
rgb = np.stack([40 + 160 * core, 90 + 130 * core, 255 * np.ones_like(v)], -1)
rgba = np.concatenate([rgb, 255 * np.maximum(core, .75 * glow)[..., None]], -1)
Image.fromarray(np.broadcast_to(rgba, (H, W, 4)).clip(0, 255).astype("uint8")
                ).save(out / "mk_ring_beam.png")
triangles = []
def beam(a, b, width_a, width_b):
    a, b = np.array(a, float), np.array(b, float)
    d = (b - a) / np.linalg.norm(b - a)
    side = np.cross(d, [0, 1, 0] if abs(d[1]) < .8 else [1, 0, 0])
    side /= np.linalg.norm(side)
    for k in range(3):                       # three crossed ribbons
        w = side * np.cos(k * np.pi / 3) + np.cross(d, side) * np.sin(k * np.pi / 3)
        n = np.cross(d, w)
        q = [a - w * width_a, a + w * width_a, b + w * width_b, b - w * width_b]
        c = [[.02, .02], [.02, .98], [.98, .98], [.98, .02]]
        for t in ((0, 1, 2), (0, 2, 3)):
            add(np.array([q[i] for i in t]), np.array([n] * 3),
                np.array([c[i] for i in t]))
beam([0, 0, 0], [0, 0, 1], .05, .05)
print("beam", write_spm(out / "mk_ring_beam.spm", np.array(triangles),
                        "mk_ring_beam.png"))
