#!/usr/bin/env python3
"""Draw some of the game's own icons and textures (needs Pillow, numpy).

    python draw_icons.py [folder]    all pictures into one folder, to look at
    python draw_icons.py --install   to their places in the game

Everything is drawn here, nothing is taken from other pictures. The letters
use the free font DejaVu, which has to be installed.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

REPO = Path(__file__).resolve().parents[1]
S = 8                                        # drawn larger, then reduced
INK = (22, 22, 28)
ICONS, CARTOON = "data/gui/icons/", "data/skins/cartoon/data/gui/icons/"


class Sheet:
    """A clear picture, drawn in its own pixels but S times finer."""

    def __init__(self, size=128):
        self.size = size
        self.image = Image.new("RGBA", (size * S, size * S))
        self.draw = ImageDraw.Draw(self.image)

    @staticmethod
    def up(points):
        return [(x * S, y * S) for x, y in points]

    def line(self, points, colour, width):
        self.draw.line(self.up(points), colour, round(width * S), "curve")
        for x, y in (points[0], points[-1]):
            self.circle(x, y, width / 2, colour)

    def poly(self, points, colour, edge=None, width=0):
        self.draw.polygon(self.up(points), colour)
        if edge:
            self.line(list(points) + [points[0], points[1]], edge, width)

    def circle(self, x, y, r, colour, ry=None):
        ry = ry or r
        self.draw.ellipse(((x - r) * S, (y - ry) * S, (x + r) * S,
                           (y + ry) * S), colour)

    def text(self, x, y, text, size, colour, font="DejaVuSans.ttf"):
        self.draw.text((x * S, y * S), text, colour,
                       ImageFont.truetype(font, round(size * S)), "mm")

    def layer(self, other):
        self.image.alpha_composite(other.image)
        self.draw = ImageDraw.Draw(self.image)

    def halo(self, width, colour=(255, 255, 255), strength=0.85):
        """A light rim, so that dark lines show on a dark background."""
        alpha = self.image.getchannel("A")
        wide = alpha.filter(ImageFilter.GaussianBlur(width * S * 0.7))
        wide = wide.point(lambda v: min(255, int(v * 3.2 * strength)))
        rim = Image.new("RGBA", self.image.size, colour + (0,))
        rim.putalpha(wide)
        rim.alpha_composite(self.image)
        self.image = rim
        self.draw = ImageDraw.Draw(self.image)

    def done(self):
        # Reduce with the alpha multiplied in, so that no dark edge appears
        a = np.asarray(self.image).astype(float)
        n = self.size
        a[..., :3] *= a[..., 3:] / 255
        a = a.reshape(n, S, n, S, 4).mean((1, 3))
        a[..., :3] /= np.maximum(a[..., 3:] / 255, 1e-3)
        return Image.fromarray(a.clip(0, 255).astype("uint8"))


def wave(x0, x1, y, height, turns, n=240):
    t = np.linspace(0, 1, n)
    return [(x0 + (x1 - x0) * i, y + height * np.sin(2 * np.pi * turns * i))
            for i in t]


def curve(points, n=24):
    """A smooth line through the points (Catmull-Rom)."""
    p = np.array([points[0], *points, points[-1]], float)
    out = []
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        for t in np.linspace(0, 1, n, endpoint=False):
            out.append(tuple(0.5 * (2 * b + (c - a) * t + (
                2 * a - 5 * b + 4 * c - d) * t * t + (
                3 * b - a - 3 * c + d) * t ** 3)))
    return out + [tuple(p[-1])]


def photon_icon():
    """Electron and positron become a photon and then a pair again."""
    s = Sheet()
    left, right = (45, 54), (83, 54)
    for vertex, x, side in ((left, 22, 1), (right, 106, -1)):
        for y, tip in ((11, 0.5), (97, 0.5)):
            s.line([(x, y), vertex], INK, 3.4)
            # Arrows along time for electrons, against it for positrons
            forward = (y > 54) == (side > 0)
            d = np.array(vertex, float) - (x, y)
            d /= np.hypot(*d)
            if not forward:
                d = -d
            m = np.array((x, y)) + tip * (np.array(vertex) - (x, y))
            n = np.array((-d[1], d[0]))
            s.poly([tuple(m + d * 6), tuple(m - d * 5 + n * 5.5),
                    tuple(m - d * 5 - n * 5.5)], INK)
    s.line(wave(left[0], right[0], 54, 6, 3), (30, 90, 255), 4)
    for v in (left, right):
        s.circle(*v, 3.6, INK)
    for x, y, t in ((14, 33, "e\u207a"), (14, 76, "e\u207b"),
                    (113, 33, "e\u207a"), (113, 76, "e\u207b")):
        s.text(x, y, t, 15, INK, "DejaVuSans-Bold.ttf")
    s.text(64, 28, "\u03b3", 23, (30, 90, 255), "DejaVuSans-Bold.ttf")
    s.line([(10, 116), (102, 116)], INK, 3.2)
    s.poly([(112, 116), (99, 110), (99, 122)], INK)
    s.text(119, 114, "t", 16, INK, "DejaVuSans-Bold.ttf")
    s.halo(1.5)
    return s.done()


def cat(s, x, y, r):
    fur, dark, light = (244, 160, 62), (206, 112, 34), (255, 232, 200)
    for k in (-1, 1):
        ear = [(x + k * r * 0.95, y - r * 1.08), (x + k * r * 0.98,
               y - r * 0.1), (x + k * r * 0.2, y - r * 0.72)]
        s.poly(ear, fur, INK, r * 0.12)
        s.poly([(x + k * r * 0.83, y - r * 0.82), (x + k * r * 0.83,
                y - r * 0.4), (x + k * r * 0.5, y - r * 0.62)],
               (255, 176, 170))
    s.circle(x, y, r * 1.12, INK, r * 0.98)
    s.circle(x, y, r * 1.01, fur, r * 0.87)
    for k in (-1, 0, 1):                                     # stripes
        s.line([(x + k * r * 0.3, y - r * 0.78),
                (x + k * r * 0.24, y - r * 0.42)], dark, r * 0.13)
    s.circle(x, y + r * 0.44, r * 0.52, light, r * 0.36)
    for k in (-1, 1):
        s.circle(x + k * r * 0.45, y - r * 0.02, r * 0.2, INK, r * 0.26)
        s.circle(x + k * r * 0.4, y - r * 0.12, r * 0.075, (255, 255, 255))
        s.line([(x, y + r * 0.42), (x + k * r * 0.1, y + r * 0.56),
                (x + k * r * 0.27, y + r * 0.5)], INK, r * 0.08)
        for d in (-0.02, 0.18):
            s.line([(x + k * r * 0.62, y + r * (0.3 + d * 0.5)),
                    (x + k * r * 1.25, y + r * (0.22 + d))], INK, r * 0.06)
    s.poly([(x - r * 0.13, y + r * 0.24), (x + r * 0.13, y + r * 0.24),
            (x, y + r * 0.42)], (224, 104, 110))


def gift(s, x, y, r):
    blue, dark, band = (46, 132, 226), (28, 92, 176), (214, 236, 252)
    s.poly([(x - r * 0.86, y - r * 0.2), (x + r * 0.86, y - r * 0.2),
            (x + r * 0.86, y + r), (x - r * 0.86, y + r)], blue, INK,
           r * 0.13)
    s.poly([(x + r * 0.3, y - r * 0.1), (x + r * 0.8, y - r * 0.1),
            (x + r * 0.8, y + r * 0.94), (x + r * 0.3, y + r * 0.94)], dark)
    s.poly([(x - r * 1.02, y - r * 0.52), (x + r * 1.02, y - r * 0.52),
            (x + r * 1.02, y - r * 0.14), (x - r * 1.02, y - r * 0.14)],
           (74, 158, 242), INK, r * 0.13)
    s.poly([(x - r * 0.19, y - r * 0.5), (x + r * 0.19, y - r * 0.5),
            (x + r * 0.19, y + r * 0.95), (x - r * 0.19, y + r * 0.95)],
           band)
    for k in (-1, 1):
        loop = curve([(x, y - r * 0.55), (x + k * r * 0.62, y - r * 1.12),
                      (x + k * r * 0.7, y - r * 0.68), (x, y - r * 0.55)])
        s.poly(loop, band, INK, r * 0.12)
    s.circle(x, y - r * 0.6, r * 0.17, INK)
    s.circle(x, y - r * 0.6, r * 0.1, band)


def banana(s, x, y, r):
    outer = curve([(x + r * 0.72, y - r * 0.92), (x + r * 0.98, y - r * 0.1),
                   (x + r * 0.52, y + r * 0.72), (x - r * 0.35, y + r * 0.98),
                   (x - r * 1.02, y + r * 0.62)])
    inner = curve([(x - r * 1.0, y + r * 0.4), (x - r * 0.35, y + r * 0.42),
                   (x + r * 0.2, y + r * 0.05), (x + r * 0.46, y - r * 0.9)])
    s.poly(outer + inner, (252, 212, 58), INK, r * 0.13)
    s.line(curve([(x + r * 0.66, y - r * 0.72), (x + r * 0.62, y - r * 0.02),
                  (x + r * 0.2, y + r * 0.52), (x - r * 0.45, y + r * 0.72),
                  (x - r * 0.86, y + r * 0.56)]), (222, 164, 30), r * 0.13)
    s.poly([(x + r * 0.46, y - r * 0.86), (x + r * 0.44, y - r * 1.14),
            (x + r * 0.7, y - r * 1.16), (x + r * 0.74, y - r * 0.86)],
           (150, 104, 44), INK, r * 0.11)
    s.line([(x - r * 0.99, y + r * 0.46), (x - r * 1.02, y + r * 0.58)],
           (96, 66, 36), r * 0.2)


def superposition_icon(first=cat):
    """(|cat> + |gift>) / sqrt 2: a box that is both until it is opened."""
    s = Sheet()
    for x in (5, 73):
        s.line([(x, 18), (x, 66)], INK, 3)
        s.line([(x + 45, 18), (x + 51, 42), (x + 45, 66)], INK, 3)
    s.line([(59.5, 42), (69.5, 42)], INK, 3)
    s.line([(64.5, 37), (64.5, 47)], INK, 3)
    first(s, 27, 43, 17)
    gift(s, 95.5, 46, 16)
    s.line([(4, 77), (124, 77)], INK, 3.2)
    s.line([(47, 102), (52, 98), (58, 114), (66, 86), (84, 86)], INK, 3)
    s.text(76, 102, "2", 25, INK, "DejaVuSans-Bold.ttf")
    s.halo(1.4)
    return s.done()


def superposition_item():
    """The item on the road: a gift or a banana."""
    return superposition_icon(banana)


def tutorial_icon():
    """Three physics books; the first shows a light cone."""
    s = Sheet()
    gold, page = (246, 204, 96), (240, 232, 210)
    # From the back: spine left, cover to the right
    for x, y, cover, spine in ((30, 0, (52, 150, 118), (34, 112, 88)),
                               (18, 4, (222, 120, 44), (176, 86, 26)),
                               (6, 8, (52, 88, 176), (34, 60, 128))):
        top, low = 10 + y, 104 + y
        width, back, rise = 70, 12, 8
        face = [(x + back, top + rise), (x + back + width, top),
                (x + back + width, low - rise + 2), (x + back, low + 4)]
        side = [(x, top + 3), (x + back, top + rise), (x + back, low + 4),
                (x, low - 2)]
        lid = [(x, top + 3), (x + width - 1, top - 5),
               (x + back + width, top), (x + back, top + rise)]
        for shape, colour in ((lid, page), (side, spine), (face, cover)):
            s.poly(shape, colour, INK, 3)
        for d in (12, 78):
            s.line([(x + 2.4, top + d), (x + back - 2.4, top + d + 4)],
                   gold, 2.2)
    # Light cone on the front, leaning with the cover
    def at(u, v):
        return 18 + 70 * u, 26 + 90 * v - 8 * u - 2 * u * v
    cx, cy = 0.5, 0.5
    for k in (-1, 1):
        s.poly([at(cx, cy), at(cx - 0.3, cy + k * 0.3),
                at(cx + 0.3, cy + k * 0.3)], (120, 160, 236)
               if k < 0 else (84, 122, 206), gold, 2.4)
        ring = [at(cx + 0.3 * np.cos(t), cy + k * 0.3 + 0.055 * np.sin(t))
                for t in np.linspace(0, 2 * np.pi, 60)]
        s.poly(ring, (166, 196, 250) if k < 0 else (84, 122, 206), gold, 2.4)
    s.line([at(cx - 0.36, cy), at(cx + 0.36, cy)], gold, 1.8)
    s.line(curve([at(0.42, 0.86), at(0.47, 0.6), at(0.54, 0.42),
                  at(0.56, 0.16)]), (255, 246, 214), 2.6)
    s.circle(*at(cx, cy), 2.8, (255, 246, 214))
    return s.done()


def scene():
    """Road under a blue sky in a dark frame, like the other mode icons."""
    s = Sheet()
    n = 128 * S
    y = np.linspace(0, 1, n)[:, None]
    sky = np.array((112, 200, 224)) * (1 - y) + np.array((30, 116, 146)) * y
    road = np.array((222, 222, 224)) * (1 - y) + np.array((132, 132, 136)) * y
    grass = np.array((64, 190, 84)) * (1 - y) + np.array((20, 120, 50)) * y

    def flat(rows):
        return Image.fromarray(np.repeat(rows[:, None], n, 1)
                               .astype("uint8")).convert("RGBA")

    def cover(rows, points):
        mask = Image.new("L", (n, n))
        ImageDraw.Draw(mask).polygon(s.up(points), 255)
        s.image.paste(flat(rows), (0, 0), mask)

    s.image.paste(flat(sky), (0, 0))
    sun = Sheet()
    sun.circle(35, 6, 15, (255, 244, 140))
    sun.image = sun.image.filter(ImageFilter.GaussianBlur(1.6 * S))
    s.layer(sun)
    edge = curve([(0, 92), (30, 64), (72, 38), (128, 19)])
    s.poly(edge + [(128, 128), (0, 128)], (236, 236, 238))
    cover(road, curve([(0, 100), (34, 68), (76, 43), (128, 25)])
          + [(128, 128), (0, 128)])
    s.poly(curve([(128, 58), (107, 84), (103, 104), (110, 128)])
           + [(128, 128)], (226, 226, 230))
    cover(grass, curve([(128, 66), (113, 88), (110, 104), (117, 128)])
          + [(128, 128)])
    for dash in ([(37, 122), (53, 122), (67, 84), (59, 88)],
                 [(80, 57), (85, 57), (99, 44), (93, 46)],
                 [(116, 34), (117, 36), (124, 32), (123, 31)]):
        s.poly(dash, (252, 252, 252))
    # The frame, and nothing outside it
    mask = Image.new("L", (n, n))
    ImageDraw.Draw(mask).rounded_rectangle(
        (2.5 * S, 3 * S, 126 * S, 124.5 * S), 10 * S, 255)
    s.image.putalpha(mask)
    return s


def frame(s):
    n = 128 * S
    mask = Image.new("L", (n, n))
    ImageDraw.Draw(mask).rounded_rectangle(
        (2.5 * S, 3 * S, 126 * S, 124.5 * S), 10 * S, 255)
    s.image.putalpha(ImageChops.multiply(s.image.getchannel("A"), mask))
    ImageDraw.Draw(s.image).rounded_rectangle(
        (2.5 * S, 3 * S, 126 * S, 124.5 * S), 10 * S, None,
        (35, 31, 32), round(3.6 * S))


def ghost_icon():
    s = scene()
    body = curve([(17, 104), (15, 70), (18, 40), (32, 19), (50, 17), (66, 34),
                  (71, 66), (72, 100)])
    hem = curve([(72, 100), (64, 109), (57, 98), (49, 110), (41, 99),
                 (33, 111), (25, 100), (17, 104)])
    g = Sheet()
    g.poly(body + hem, (246, 250, 255, 215))
    # A shaded right side
    g.poly(curve([(60, 28), (66, 34), (71, 66), (72, 100), (66, 106),
                  (65, 70)]), (188, 208, 226, 215))
    for k, x in ((-1, 34), (1, 52)):
        g.circle(x, 45, 6, INK, 8)
        g.circle(x - 1.6, 41.6, 2.1, (255, 255, 255))
        g.circle(x + k * 6, 57, 4, (246, 180, 186, 220), 2.4)
    g.circle(43, 61, 4, INK, 5)
    g.line(body + hem, INK, 2.8)
    # Arms
    for arm in ([(18, 66), (9, 60), (9, 71), (18, 78)],
                [(70, 64), (81, 56), (82, 68), (72, 78)]):
        g.poly(curve(arm), (246, 250, 255, 235))
        g.line(curve(arm), INK, 2.8)
    s.layer(g)
    frame(s)
    return s.done()


def give_up_icon():
    s = scene()
    s.line([(24, 20), (41, 108)], INK, 7)
    s.line([(24.4, 22), (40.4, 106)], (120, 92, 66), 3.4)
    s.circle(23.6, 17, 4.6, INK)
    s.circle(23.6, 17, 2.8, (240, 200, 90))
    upper = curve([(26, 24), (46, 14), (68, 26), (94, 17)])
    lower = curve([(104, 54), (78, 64), (54, 51), (33, 63)])
    s.poly(upper + lower, (252, 252, 254))
    # Folds of the cloth
    for a, colour in ((((46, 14), (56, 20), (64, 56), (54, 51)),
                       (214, 220, 230)),
                      (((80, 23), (94, 17), (104, 54), (90, 60)),
                       (222, 228, 238))):
        s.poly(a, colour)
    s.line(upper + lower + [upper[0]], INK, 2.8)
    frame(s)
    return s.done()


def glow(size, x, y, core, reach, strength):
    """White-hot middle, orange glow: colour and alpha as arrays 0..1."""
    yy, xx = np.mgrid[:size, :size] + 0.5
    r = np.hypot(xx - x, yy - y)
    hot = np.exp(-(r / core) ** 2.6)[..., None]
    warm = np.clip(1 - r / reach, 0, 1)
    colour = np.array((255, 118, 20)) * (1 - hot) + np.array(
        (255, 252, 238)) * hot
    ring = np.exp(-((r - core * 1.42) / (core * 0.1)) ** 2)
    colour = colour * (1 - 0.6 * ring[..., None]) + np.array(
        (255, 178, 74)) * 0.6 * ring[..., None]
    alpha = np.maximum(hot[..., 0], strength * warm ** 0.8)
    return colour, np.maximum(alpha, 0.75 * ring)


def with_wave(size, light, line, width):
    """A blue wave with a pale rim over the glow."""
    colour, alpha = light
    s = Sheet(size)
    s.line(line, (96, 205, 255, 120), width * 2.1)
    # Only the alpha is blurred: the clear pixels are black, and their colour
    # would give the rim a dark edge
    soft = s.image.getchannel("A").filter(
        ImageFilter.GaussianBlur(width * S * 0.22))
    s.image.paste((96, 205, 255, 0), (0, 0, *s.image.size))
    s.image.putalpha(soft)
    top = Sheet(size)
    top.line(line, (32, 112, 255), width)
    s.image.alpha_composite(top.image)
    w = np.asarray(s.done()).astype(float)
    a = w[..., 3:] / 255
    both = a + alpha[..., None] * (1 - a)
    rgb = (w[..., :3] * a + colour * alpha[..., None] * (1 - a)
           ) / np.maximum(both, 1e-3)
    return Image.fromarray(np.dstack((rgb, both * 255)).clip(0, 255)
                           .astype("uint8"))


def photon_texture():
    """The model shows the glow at the top right and the wave below."""
    return with_wave(256, glow(256, 192, 62, 27, 96, 0.66),
                     wave(16, 205, 170, 11, 4), 7.5)


def photon_in_face():
    """Over the view of a kart that a photon has hit."""
    return with_wave(512, glow(512, 257, 252, 118, 252, 0.95),
                     wave(82, 422, 290, 24, 6), 16)


PICTURES = {
    "photon-icon.png": (photon_icon, [ICONS, CARTOON]),
    "super-position-icon.png": (superposition_icon, [ICONS]),
    "cat_box_superposition_128_transparent.png": (superposition_icon,
                                                  [ICONS]),
    "icon-super-position.png": (superposition_item,
                                ["stk-assets/textures/"]),
    "tutorial.png": (tutorial_icon, [ICONS]),
    "mode_ghost.png": (ghost_icon, [ICONS]),
    "race_giveup.png": (give_up_icon, [ICONS]),
    "plunger.png": (photon_texture, ["stk-assets/models/"]),
    "plungerface.png": (photon_in_face, ["stk-assets/textures/"]),
}


def main():
    install = "--install" in sys.argv
    folder = Path("." if len(sys.argv) < 2 else sys.argv[1])
    for name, (make, places) in PICTURES.items():
        image = make()
        for place in ([REPO / p for p in places] if install else [folder]):
            image.save(place / name, optimize=True)
            print(place / name)


main()
