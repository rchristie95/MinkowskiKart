#!/usr/bin/env python3
"""Join a kart's two Meshy textures: driver left, kart right (needs Pillow).

    python kart_texture.py planck [einstein ...]

It also repairs what the generator got wrong, mostly lettering. For that it
needs meshy/maps.npz, which build_kart.py writes: build, then run this.

The game's lighting turns the darkest tones into solid black, so the shadows
are lifted, which keeps dark coats and tyres readable.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import binary_dilation
from scipy.spatial import cKDTree

KARTS = Path(__file__).resolve().parents[1] / "kart-sources"
SIZE = 1024


def lettering(lines, font, gap=0.25):
    """White on black, as an array, cropped to the text."""
    size = 160
    face = ImageFont.truetype(f"C:/Windows/Fonts/{font}", size)
    drawn = []
    for text, scale in lines:
        if "\u21d2" in text:               # few fonts have this arrow
            before, after = text.split("\u21d2")
            arrow = ImageFont.truetype("C:/Windows/Fonts/seguisym.ttf",
                                       int(size * 1.35))
            a, b = face.getlength(before), arrow.getlength("\u21d2")
            image = Image.new("L", (int(a + b + face.getlength(after)) + 8,
                                    int(size * 1.0)))
            draw = ImageDraw.Draw(image)
            for x, t, f in ((4, before, face), (4 + a, "\u21d2", arrow),
                            (4 + a + b, after, face)):
                draw.text((x, size * 0.86), t, 255, f, anchor="ls")
            drawn.append(image.crop((0, int(size * 0.12), image.width,
                                     int(size * 0.95))))
            continue
        box = face.getbbox(text)
        image = Image.new("L", (box[2] - box[0] + 8, box[3] - box[1] + 8))
        ImageDraw.Draw(image).text((4 - box[0], 4 - box[1]), text, 255, face)
        drawn.append(image.resize((int(image.width * scale),
                                   int(image.height * scale)),
                                  Image.LANCZOS))
    out = Image.new("L", (max(i.width for i in drawn), int(
        sum(i.height for i in drawn) + gap * size * (len(drawn) - 1))))
    y = 0
    for i in drawn:
        out.paste(i, ((out.width - i.width) // 2, y))
        y += int(i.height + gap * size)
    return np.asarray(out).astype(float) / 255


def paint(pixels, where, right, up, text, width, height, colour):
    """Text centred on right = up = 0, of that size, where allowed."""
    h, w = text.shape
    x = (right / width + 0.5) * w
    y = (0.5 - up / height) * h
    ok = where & (x > 0) & (x < w - 1) & (y > 0) & (y < h - 1)
    # Average over about one texel
    step = max(1, int(h / height * 0.0012))
    a = np.mean([text[np.clip(y[ok] + dy, 0, h - 1).astype(int),
                      np.clip(x[ok] + dx, 0, w - 1).astype(int)]
                 for dx in (-step, 0, step) for dy in (-step, 0, step)], 0)
    pixels[ok] = pixels[ok] * (1 - a[:, None]) + np.array(colour) * a[:, None]


def view(p, forward):
    """Right and up as seen by a camera on the axis, and the facing."""
    up = np.array([0, -0.196 * forward, 0.981])
    return (-forward * p[..., 0], (p[..., :3] - [0, 0, 0.52]) @ up,
            p[..., 4] * forward)


def minkowski(kart, p, driver, q):
    right, up, facing = view(p, 1)
    red = kart[..., 0] > 1.6 * kart[..., 1]
    band = (facing > 0.2) & (p[..., 1] > 0.3) & (abs(right) < 0.105) & (
        abs(up + 0.151) < 0.026)
    print("  band", band.sum(), red[band].mean())
    kart[band] = np.median(kart[band & red], 0)
    paint(kart, band, right, up + 0.151,
          lettering([("H. MINKOWSKI", 1)], "arialbd.ttf"), 0.185, 0.026,
          (235, 232, 225))


def einstein(kart, p, driver, q):
    # The generated plates carried the name of a car maker: at the back a
    # wide one, in front one inside a brass frame with rivets.
    for forward, middle, width, height, text, size in (
            (-1, -0.226, 0.2, 0.028, "A. Einstein", (0.21, 0.036)),
            (1, -0.384, 0.152, 0.062, "E = mc\u00b2", (0.21, 0.058))):
        right, up, facing = view(p, forward)
        plate = (facing > 0.5) & (abs(right) < width) \
            & (abs(up - middle) < height) & (p[..., 1] * forward > 0.5)
        dark = np.median(kart[plate], 0)
        print("  plate", plate.sum(), dark)
        kart[plate] = dark
        paint(kart, plate, right, up - middle,
              lettering([(text, 1)], "georgia.ttf"), *size, (190, 150, 105))


def feynman_diagram(size=400):
    """Two electrons that swap a photon, white on black, as an array."""
    image = Image.new("L", (size, size))
    draw = ImageDraw.Draw(image)
    pen = size // 22
    for s in (-1, 1):
        at = [((0.5 + s * x) * size, y * size)
              for x, y in ((0.36, 0.14), (0.17, 0.5), (0.36, 0.86))]
        draw.line(at, 255, pen, "curve")
        draw.circle(at[1], size * 0.045, 255)
    t = np.linspace(-0.17, 0.17, 200)
    wave = 0.5 + 0.055 * np.sin((t + 0.17) / 0.34 * 6 * np.pi)
    draw.line([tuple(a) for a in np.stack((0.5 + t, wave), 1) * size],
              255, pen, "curve")
    return np.asarray(image).astype(float) / 255


def feynman(kart, p, driver, q):
    """Take off the script and badges of a real car."""
    x, y, z = p[..., 0], p[..., 1], p[..., 2]
    red = (kart[..., 0] > 150) & (kart[..., 0] > 5 * kart[..., 1])

    def cover(where):
        """Red paint; the soft edge of the letters goes too."""
        good = where & ~binary_dilation(~red, iterations=2)
        print("  cover", where.sum(), good.sum())
        kart[where & ~good] = np.median(kart[good], 0)

    # Script and flags on both sides, above and below the chrome strip. The
    # frames of the lamps are not far away and have to stay grey.
    for s in (-1, 1):
        side = (p[..., 3] * s > 0.5) & (x * s > 0.284)
        for a, b, low, high in ((-0.65, -0.48, 0.233, 0.262),
                                (-0.65, -0.48, 0.18, 0.21),
                                (0.58, 0.67, 0.18, 0.21),
                                (0.33, 0.40, 0.165, 0.207)):
            cover(side & (y > a) & (y < b) & (z > low) & (z < high))
    # The emblem on the nose, down to the chrome edge
    cover((abs(x) < 0.09) & (y > 0.6) & (z > 0.2615) & (z < 0.285))
    # Script in the grille: take the other half. Badge at the back: take the
    # bars beside it.
    for bad, good, move in (
            ((p[..., 4] > 0.3) & (y > 0.68) & (x < -0.05) & (x > -0.16)
             & (z > 0.182) & (z < 0.245), (y > 0.68) & (x > 0.03), None),
            ((p[..., 4] < -0.3) & (y < -0.6) & (abs(x) < 0.05)
             & (z > 0.204) & (z < 0.235), (y < -0.6) & (x > 0.05), 0.1)):
        good = good & (p[..., 4] * p[..., 4][bad].mean() > 0)
        want = p[bad][:, :3] * ((-1, 1, 1) if move is None else 1) + (
            move or 0, 0, 0)
        i = cKDTree(p[good][:, :3]).query(want)[1]
        kart[bad] = kart[good][i]
        print("  grille", bad.sum())
    edge = (y < -0.6) & (abs(x) < 0.05) & (abs(z - 0.2195) < 0.0155) & (
        abs(p[..., 4]) <= 0.3)
    kart[edge] = (20, 20, 22)
    # The round badge on the boot: a diagram, upright from behind
    right, up = x - 0.112, y + 0.44
    disc = (p[..., 5] > 0.5) & (z > 0.29) & (np.hypot(right, up) < 0.0715)
    print("  badge", disc.sum())
    kart[disc] = (232, 226, 210)
    paint(kart, disc, right, up, feynman_diagram(), 0.125, 0.125,
          (40, 38, 42))


def lighten_skin(driver, q, colour, light):
    """The game deepens colours: a bald head would look like a red cap."""
    low = driver.max(-1)
    amount = np.clip((driver[..., 0] / (driver[..., 2] + 1) - 1.2) / 0.25,
                     0, 1) * np.clip((low - 70) / 50, 0, 1)
    amount *= (q[..., 2] > np.nanmax(q[..., 2]) * 0.8)
    grey = driver.mean(-1, keepdims=True)
    paler = (grey + (driver - grey) * colour) * light
    driver += (paler - driver) * amount[..., None]


def planck(kart, p, driver, q):
    lighten_skin(driver, q, 0.6, 1.22)
    # Smudges beside the formula, covered with wood from further along
    side = (abs(p[..., 3]) > 0.4) & (p[..., 2] > 0.116)
    for s, a, b, move in ((1, -0.47, -0.25, 0.55), (-1, 0.215, 0.47, -0.56)):
        bad = side & (p[..., 0] * s > 0) & (p[..., 1] > a) & (p[..., 1] < b)
        good = side & (p[..., 0] * s > 0) & (p[..., 1] > a + move) & (
            p[..., 1] < b + move)
        i = cKDTree(p[good][:, 1:3]).query(p[bad][:, 1:3] + [move, 0])[1]
        kart[bad] = kart[good][i]
        print("  wood", bad.sum(), good.sum())


def curie(kart, p, driver, q):
    # A dark dress: skirt and sleeves of slightly different cloth
    top = np.nanmax(q[..., 2])
    light = driver.mean(-1)
    cloth = (light < 75) & (q[..., 2] < 0.86 * top) & (q[..., 2] > 0.09 * top)
    low = cloth & (q[..., 2] < 0.56 * top)
    for m, colour in ((low, (58, 47, 50)), (cloth & ~low, (43, 42, 46))):
        fold = (light[m] / max(light[m].mean(), 1)).clip(0.6, 1.5)
        driver[m] = np.array(colour) * fold[:, None]
    print("  cloth", low.sum(), cloth.sum())


def oppenheimer(kart, p, driver, q):
    # DANGER is only right on the left side: mirror it to the right
    yellow = (kart[..., 0] > 1.5 * kart[..., 2]) & (kart[..., 0] > 110)
    # Row of letters below the sign
    z = (p[..., 2] > 0.205) & (p[..., 2] < 0.277)
    y = (p[..., 1] > 0.2) & (p[..., 1] < 0.47)
    left, right = z & y & (p[..., 0] < 0), z & y & (p[..., 0] > 0)
    middle = [np.percentile(p[..., 1][m & yellow], (1, 99)).mean()
              for m in (left, right)]
    height = [np.percentile(p[..., 2][m & yellow], (1, 99))
              for m in (left, right)]
    print("  letters", middle, height)
    source = p[left][:, 1:3]
    want = p[right][:, 1:3] * (-1, 1) + (sum(middle), 0)
    d, i = cKDTree(source).query(want, k=3)
    w = 1 / (d + 1e-4)
    w /= w.sum(1, keepdims=True)
    kart[right] = (kart[left][i] * w[..., None]).sum(1)


def noether(kart, p, driver, q):
    radius = np.hypot(p[..., 0], p[..., 1])
    ring = (p[..., 5] > 0.3) & (radius > 0.5) & (radius < 0.72)
    # Only outside, not on the floor of the cockpit
    band = np.digitize(radius, np.linspace(0.5, 0.72, 12))
    for i in range(1, 12):
        m = ring & (band == i)
        ring[m] = p[m][:, 2] > p[m][:, 2].max() - 0.05
    print("  ring", ring.sum())
    # The bare hull at every radius, without the garbled letters
    steps = np.digitize(radius, np.linspace(0.5, 0.72, 23))
    for i in range(1, 23):
        m = ring & (steps == i)
        if m.any():
            kart[m] = np.percentile(kart[m], 60, 0) + (
                kart[m] - kart[m].mean(0)).clip(-6, 6)
    for s in (1, -1):
        angle = np.arctan2(-s * p[..., 0], s * p[..., 1])
        for text, r, width, height in (
                ("SYMMETRY \u21d2 CONSERVATION", 0.565, 0.95, 0.06),
                ("E. Noether", 0.655, 0.25, 0.045)):
            paint(kart, ring, angle * r, r - radius,
                  lettering([(text, 1)], "cambriab.ttf"), width, height,
                  (14, 14, 16))


REPAIRS = dict(minkowski=minkowski, einstein=einstein, planck=planck,
               curie=curie, feynman=feynman,
               oppenheimer=oppenheimer, noether=noether)


def main():
    for name in sys.argv[1:]:
        source = KARTS / name
        halves = []
        for part in ("driver", "kart"):
            image = Image.open(source / "meshy" / f"{part}_base_color.png")
            halves.append(np.asarray(image.convert("RGB").resize(
                (SIZE, SIZE), Image.LANCZOS)).astype(float))
        if name in REPAIRS:
            print(name)
            maps = np.load(source / "meshy" / "maps.npz")
            with np.errstate(invalid="ignore"):
                REPAIRS[name](halves[1], maps["kart"], halves[0],
                              maps["driver"])
        pixels = np.concatenate(halves, 1)
        dark = np.clip(1 - pixels.max(2, keepdims=True) / 120, 0, 1)
        pixels = pixels * (1 + 0.9 * dark) + 22 * dark
        (source / "export").mkdir(exist_ok=True)
        Image.fromarray(pixels.clip(0, 255).astype("uint8")).save(
            source / "export" / f"{name}.png", optimize=True)


main()
