#!/usr/bin/env python3
"""Draw the crowd at the roadside, stkcrowd_lowPoly_a.png (needs Pillow, numpy,
scipy).

    python draw_crowd.py [output.png]

It took the place of a cut-out photo of people. Size and places of the eleven
figures are the same, because the tracks show parts of the picture.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import distance_transform_edt

WIDTH, HEIGHT = 256, 128
# All places below are for six times this size; it is drawn at twelve times
S = 2

SKIN = ((236, 188, 152), (205, 150, 112), (150, 100, 70), (110, 72, 50))


def shade(colour, by):
    return tuple(int(min(255, c * by)) for c in colour)


class Painter:
    def __init__(self):
        self.image = Image.new("RGBA", (WIDTH * 6 * S, HEIGHT * 6 * S))

    def part(self, colour, shape):
        """One piece of cloth or skin, lighter on its left side."""
        mask = Image.new("L", self.image.size)
        shape(ImageDraw.Draw(mask))
        box = mask.getbbox()
        m = np.asarray(mask.crop(box)).astype(float) / 255
        h, w = m.shape
        across = np.linspace(1.14, 0.72, w)[None, :]
        down = np.linspace(1.05, 0.9, h)[:, None]
        # Soft folds
        rng = np.random.default_rng(w * 7 + h)
        fold = Image.fromarray((rng.random((max(3, h // 50), max(3, w // 22)))
                                * 255).astype("uint8")).resize(
                                    (w, h), Image.BICUBIC)
        light = across * down * (0.88 + 0.24 * np.asarray(fold) / 255)
        rgb = np.clip(np.array(colour)[None, None] * light[..., None], 0, 255)
        piece = Image.fromarray(np.dstack((rgb, m * 255)).astype("uint8"))
        self.image.alpha_composite(piece, box[:2])

    def limb(self, colour, points, width):
        points = [(x * S, y * S) for x, y in points]

        def shape(d):
            d.line(points, 255, int(width * S), "curve")
            for x, y in points:
                r = width * S / 2
                d.ellipse((x - r, y - r, x + r, y + r), 255)
        self.part(colour, shape)

    def poly(self, colour, points, soft=5):
        points = [(x * S, y * S) for x, y in points]

        def shape(d):
            d.polygon(points, 255)
            d.line(points + points[:2], 255, soft * 2 * S, "curve")
        self.part(colour, shape)

    def oval(self, colour, x, y, rx, ry):
        self.part(colour, lambda d: d.ellipse(
            ((x - rx) * S, (y - ry) * S, (x + rx) * S, (y + ry) * S), 255))

    def head(self, x, y, r, skin, hair, hat=None, long_hair=False):
        if long_hair:
            self.oval(hair, x, y + r * 0.35, r * 1.08, r * 1.45)
        self.limb(shade(skin, 0.85), [(x, y + r * 0.8), (x, y + r * 1.6)],
                  r * 0.8)
        self.oval(skin, x, y, r * 0.86, r * 1.12)
        # Hair on top: the upper part of a wider oval
        self.part(hair, lambda d: d.chord(
            ((x - r * 0.98) * S, (y - r * 1.25) * S,
             (x + r * 0.98) * S, (y + r * 0.95) * S), 188, 352, 255))
        for s in (-1, 1):                                       # eyes
            self.oval((45, 35, 35), x + s * r * 0.34, y + r * 0.08,
                      r * 0.09, r * 0.13)
        self.limb((165, 90, 80), [(x - r * 0.25, y + r * 0.58),
                                  (x + r * 0.25, y + r * 0.58)], r * 0.13)
        if hat:                                 # a cap, its peak to one side
            self.part(hat, lambda d: d.chord(
                ((x - r * 0.98) * S, (y - r * 1.26) * S,
                 (x + r * 0.98) * S, (y + r * 0.56) * S), 180, 360, 255))
            self.limb(shade(hat, 0.72), [(x - r * 0.05, y - r * 0.33),
                                         (x + r * 1.42, y - r * 0.22)],
                      r * 0.2)

    def standing(self, x, top, bottom, skin, hair, coat, legs, inner=None,
                 hat=None, long_hair=False, arms="down", wide=1.0):
        tall = bottom - top
        r = tall * 0.064
        shoulder, hip = top + tall * 0.2, top + tall * 0.52
        half = tall * 0.108 * wide
        for s in (-1, 1):
            foot = x + s * half * 0.62
            self.limb(shade(legs, 1 if s < 0 else 0.86),
                      [(x + s * half * 0.45, hip),
                       (foot, bottom - tall * 0.05)], half * 0.7)
            self.limb((52, 46, 44), [(foot - half * 0.12, bottom - 10),
                                     (foot + s * half * 0.3, bottom - 10)],
                      half * 0.42)
        self.poly(coat, [(x - half * 0.86, shoulder), (x - half * 0.3,
                         shoulder - tall * 0.022), (x + half * 0.3,
                         shoulder - tall * 0.022), (x + half * 0.86,
                         shoulder), (x + half * 0.9, hip + tall * 0.03),
                         (x - half * 0.9, hip + tall * 0.03)])
        if inner:
            self.poly(inner, [(x - half * 0.2, shoulder - 6),
                              (x + half * 0.2, shoulder - 6),
                              (x + half * 0.16, hip + 6),
                              (x - half * 0.16, hip + 6)], 3)
        thick = half * 0.42
        for s in (-1, 1):
            start = (x + s * half * 0.92, shoulder + thick * 0.4)
            elbow = (x + s * half * 1.22, shoulder + tall * 0.15)
            if arms == "down":
                hand = (x + s * half * 1.15, hip + tall * 0.0)
            elif arms == "clap":
                hand = (x + s * half * 0.12, shoulder + tall * 0.16)
            else:                                   # one arm up, a cheer
                up = s < 0
                elbow = (x + s * half * 1.3, shoulder +
                         tall * (-0.03 if up else 0.15))
                hand = (x + s * half * 1.2, top + tall * 0.03 if up
                        else hip)
            if arms != "camera":
                self.limb(shade(coat, 0.9), [start, elbow, hand], thick)
                self.oval(skin, *hand, thick * 0.5, thick * 0.55)
        self.head(x, top + r * 1.3, r, skin, hair, hat, long_hair)
        if arms == "camera":
            for s in (-1, 1):
                start = (x + s * half * 0.92, shoulder + thick * 0.4)
                elbow = (x + s * half * 1.2, shoulder + tall * 0.07)
                hand = (x + s * r * 0.8, top + r * 1.75)
                self.limb(shade(coat, 0.9), [start, elbow, hand], thick)
                self.oval(skin, *hand, thick * 0.5, thick * 0.5)
            self.poly((44, 44, 52), [(x - r * 0.6, top + r),
                                     (x + r * 0.6, top + r),
                                     (x + r * 0.6, top + r * 1.7),
                                     (x - r * 0.6, top + r * 1.7)], 2)
            self.oval((120, 140, 165), x, top + r * 1.35, r * 0.28, r * 0.28)

    def sitting(self, x, top, bottom, skin, hair, coat, legs, hat=None,
                long_hair=False):
        tall = bottom - top
        r = tall * 0.088
        shoulder, hip = top + tall * 0.27, top + tall * 0.66
        half = tall * 0.115
        self.poly(coat, [(x - half * 0.8, shoulder), (x + half * 0.8,
                         shoulder), (x + half, hip), (x - half, hip)], 7)
        for s in (-1, 1):
            knee = (x + s * half * 0.78, hip + tall * 0.02)
            foot = (x + s * half * 0.8, bottom - tall * 0.07)
            self.limb(shade(legs, 1 if s < 0 else 0.86),
                      [(x + s * half * 0.4, hip - tall * 0.02), knee, foot],
                      half * 0.64)
            self.limb((52, 46, 44), [(foot[0] - half * 0.1, bottom - 9),
                                     (foot[0] + s * half * 0.25, bottom - 9)],
                      half * 0.45)
            self.limb(shade(coat, 0.88),
                      [(x + s * half * 0.95, shoulder + 12),
                       (x + s * half * 1.18, shoulder + tall * 0.2),
                       (x + s * half * 0.35, hip - tall * 0.05)], half * 0.4)
            self.oval(skin, x + s * half * 0.25, hip - tall * 0.05,
                      half * 0.23, half * 0.23)
        self.head(x, top + r * 1.3, r, skin, hair, hat, long_hair)


def main():
    p = Painter()
    brown, blond, black, grey, ginger = (
        (84, 54, 36), (222, 184, 112), (38, 32, 34), (176, 172, 168),
        (150, 72, 38))
    # Behind the others first
    p.standing(505, 45, 712, SKIN[0], grey, (214, 202, 172), (150, 132, 104),
               arms="camera", hat=(230, 226, 214))
    p.standing(660, 42, 708, SKIN[1], brown, (52, 58, 84), (138, 130, 112),
               inner=(222, 222, 226), arms="clap")
    p.standing(965, 18, 692, SKIN[2], black, (64, 142, 118), (206, 202, 192),
               arms="clap", hat=(240, 196, 70))
    p.standing(80, 114, 726, SKIN[0], blond, (52, 76, 138), (48, 48, 58),
               inner=(222, 128, 60), long_hair=True)
    p.standing(343, 112, 704, SKIN[1], ginger, (226, 226, 232), (64, 72, 108),
               long_hair=True, arms="cheer")
    p.standing(212, 328, 718, SKIN[0], brown, (232, 190, 66), (76, 100, 150),
               arms="cheer")
    p.standing(812, 8, 688, SKIN[0], brown, (122, 84, 152), (54, 54, 66),
               inner=(236, 234, 228), hat=(66, 92, 164), arms="cheer")
    p.standing(1088, 42, 702, SKIN[3], black, (196, 210, 224), (70, 62, 66),
               inner=(80, 108, 158))
    p.sitting(1206, 218, 712, SKIN[2], black, (230, 168, 46), (66, 72, 118))
    p.sitting(1327, 243, 708, SKIN[1], ginger, (118, 164, 196),
              (156, 144, 122), long_hair=True)
    p.sitting(1456, 236, 704, SKIN[0], grey, (72, 104, 84), (190, 180, 158),
              hat=(236, 234, 228))

    image = np.asarray(p.image.resize((WIDTH, HEIGHT), Image.BOX)).copy()
    # Colour goes on under the clear part, so that no dark edge appears
    solid = image[..., 3] > 200
    near = distance_transform_edt(~solid, return_indices=True)[1]
    image[..., :3] = image[near[0], near[1], :3]
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(
        __file__).resolve().parents[1] / (
            "stk-assets/textures/stkcrowd_lowPoly_a.png")
    Image.fromarray(image).save(out, optimize=True)


main()
