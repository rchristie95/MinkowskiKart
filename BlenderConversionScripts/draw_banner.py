"""Draws the banners and signs at the road that have the name of the game, with Pillow.

The emblem is a light cone with a world line, and the font is SigmarOne, which is in
data/ttf. On the screens above some roads, only the texts are replaced. Run it from
the root of the repository.
"""
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

TEX, VOLCANO = "stk-assets/textures/", "stk-assets/tracks/volcano_island/"
NAVY, GOLD, CREAM, RED, INK = (24, 38, 92), (214, 160, 58), (250, 240, 214), (214, 44, 38), (20, 12, 16)
K = 3                                        # everything is drawn K times larger


def finish(im, size, name, seed=7, **options):
    """Scales the picture down and gives it the look of cloth."""
    a = np.asarray(im.resize(size, Image.LANCZOS)).astype(float)
    noise = np.random.default_rng(seed).random((size[1], size[0]))
    cloth = np.asarray(Image.fromarray((noise * 255).astype("uint8")).filter(
        ImageFilter.GaussianBlur(1.2))).astype(float)
    a *= 1 + (cloth - cloth.mean())[..., None] / 900
    Image.fromarray(a.clip(0, 255).astype("uint8")).save(name, **options)


def text(d, word, cx, cy, width, fill=CREAM, stroke=9):
    """One word, as wide as asked. All values in pixels of the finished picture."""
    size = 10
    while d.textbbox((0, 0), word, font=ImageFont.truetype(
            "data/ttf/SigmarOne.otf", size + 2))[2] <= width * K:
        size += 2
    f = ImageFont.truetype("data/ttf/SigmarOne.otf", size)
    b = d.textbbox((0, 0), word, font=f)
    d.text((cx * K - (b[0] + b[2]) / 2, cy * K - (b[1] + b[3]) / 2), word, font=f,
           fill=fill, stroke_width=round(stroke * K), stroke_fill=INK)


def cone(d, cx, cy, r, ground, ring=GOLD):
    """The emblem: a light cone and a world line."""
    cx, cy, r = cx * K, cy * K, r * K
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=ground, outline=ring, width=round(r / 19))
    s, e = r * 0.62, r * 0.158
    for sign in (-1, 1):
        y = cy + sign * s
        d.polygon(((cx, cy), (cx - s, y), (cx + s, y)), fill=(250, 196, 72))
        d.ellipse((cx - s, y - e, cx + s, y + e),
                  fill=(255, 224, 140) if sign < 0 else (226, 152, 40),
                  outline=ground, width=round(r / 47))
    line = [(cx + 0.18 * r * np.sin(t * 2.2), cy - 0.79 * r * t) for t in np.linspace(-1, 1, 60)]
    d.line(line, fill=RED, width=round(r / 21), joint="curve")


def banner():
    im = Image.new("RGB", (512 * K, 1024 * K), NAVY)
    d = ImageDraw.Draw(im)
    d.rectangle((170 * K, 0, 342 * K, 1024 * K), fill=(236, 226, 196))
    cone(d, 256, 300, 190, NAVY)
    text(d, "MINKOWSKI", 256, 620, 450)
    text(d, "KART", 256, 735, 330)
    d.rounded_rectangle((90 * K, 822 * K, 422 * K, 836 * K), 7 * K, fill=RED)
    finish(im, (512, 1024), TEX + "stkflag_stkVertical_a.png", optimize=True)


def red_banner():
    im = Image.new("RGBA", (512 * K, 1024 * K), (238, 236, 230, 255)).convert("RGB")
    d = ImageDraw.Draw(im)
    for i in range(12):                      # rays from the emblem
        t = np.pi / 6 * i
        d.polygon([(256 * K, 330 * K)] + [(256 * K + 1300 * K * np.cos(t + x),
                  330 * K + 1300 * K * np.sin(t + x)) for x in (-0.13, 0.13)], fill=(226, 208, 194))
    cone(d, 256, 330, 185, (176, 34, 34))
    text(d, "MINKOWSKI", 256, 650, 450, (255, 176, 40))
    text(d, "KART", 256, 765, 330, (255, 132, 30))
    finish(im, (512, 1024), TEX + "stkflag_stkVerticalRed_a.png", optimize=True)


def volcano_flag():
    im = Image.new("RGB", (200 * K, 600 * K), (236, 236, 232))
    d = ImageDraw.Draw(im)
    for y in range(15):
        for x in range(-1, 5):
            if (x + y) % 2:
                d.rectangle(((x * 41 + 18) * K, y * 41 * K, (x * 41 + 59) * K, (y * 41 + 41) * K),
                            fill=(74, 68, 62))
    cone(d, 100, 190, 78, NAVY)
    text(d, "MINKOWSKI", 100, 315, 182, (255, 196, 40), 4)
    text(d, "KART", 100, 362, 130, (255, 132, 30), 4)
    for i, colour in enumerate(((40, 220, 40), (240, 240, 240), (228, 28, 28))):
        d.rectangle((i * 66.7 * K, 565 * K, (i + 1) * 66.7 * K, 600 * K), fill=colour)
    finish(im, (200, 600), VOLCANO + "stk.jpg", quality=92)


def volcano_sign(name, words):
    im = Image.new("RGB", (875 * K, 270 * K), (44, 60, 104))
    d = ImageDraw.Draw(im)
    for i in range(-3, 12):                  # light stripes
        d.polygon([(x * K, y * K) for x, y in ((i * 90, 270), (i * 90 + 45, 270),
                  (i * 90 + 205, 0), (i * 90 + 160, 0))], fill=(54, 74, 124))
    for x in (125, 750):                     # two volcanoes with smoke
        for dx, dy, r in ((-14, 70, 26), (12, 92, 24), (-4, 116, 20), (6, 138, 15)):
            d.ellipse([v * K for v in (x + dx - r, dy - r, x + dx + r, dy + r)], fill=(120, 124, 134))
        d.polygon([(a * K, b * K) for a, b in ((x - 105, 262), (x - 24, 150), (x + 24, 150),
                  (x + 105, 262))], fill=(52, 44, 44))
        d.polygon([(a * K, b * K) for a, b in ((x - 24, 150), (x + 24, 150), (x + 34, 220),
                  (x + 14, 182), (x + 2, 246), (x - 10, 184), (x - 28, 206))], fill=(232, 66, 24))
    for (word, y, width), colour in zip(words, ((255, 176, 40), (255, 132, 30))):
        text(d, word, 437, y, width, colour, 6)
    finish(im, (875, 270), VOLCANO + name, quality=92)


# 5x7 pixels for each letter, one row after the other
GLYPHS = dict(
    M="10001 11011 10101 10101 10001 10001 10001", I="01110 00100 00100 00100 00100 00100 01110",
    N="10001 11001 10101 10101 10011 10001 10001", K="10001 10010 10100 11000 10100 10010 10001",
    O="01110 10001 10001 10001 10001 10001 01110", W="10001 10001 10001 10101 10101 11011 10001",
    S="01111 10000 10000 01110 00001 00001 11110", A="01110 10001 10001 11111 10001 10001 10001",
    R="11110 10001 10001 11110 10100 10010 10001", T="11111 00100 00100 00100 00100 00100 00100",
    V="10001 10001 10001 10001 01010 01010 00100")


def screen(name, words, top, pixel, box=None):
    """Replaces the lower text on a screen above the road. START is kept."""
    im = Image.open(TEX + name).convert("RGBA")
    old = np.asarray(im)
    ground = tuple(int(v) for v in old[-1, 0])
    colours = old[60:140].reshape(-1, 4)
    values, counts = np.unique(colours[(colours[:, :3].sum(1) > 200)], axis=0, return_counts=True)
    colour = tuple(int(v) for v in values[counts.argmax()])
    d = ImageDraw.Draw(im)
    d.rectangle(box or (0, 180, im.width, im.height), fill=ground)
    x = (im.width - (len(words) * 6 - 1) * pixel) // 2
    for letter in words:
        for row, bits in enumerate(GLYPHS.get(letter, "").split()):
            for column, bit in enumerate(bits):
                if bit == "1":
                    d.rectangle((x + column * pixel, top + row * pixel,
                                 x + (column + 1) * pixel - 1, top + (row + 1) * pixel - 1), fill=colour)
        x += 6 * pixel
    im.save(TEX + name, optimize=True)


def las_dunas():
    """Only the last words of the running text on the stadium change."""
    im = Image.open(TEX + "stkflag_lasDunasArena_a.png").convert("RGBA")
    old = np.asarray(im)
    ground = tuple(int(v) for v in old[-1, 0])
    part = old[140:190, 715:1000].reshape(-1, 4).astype(int)
    colour = tuple(int(v) for v in part[(part[:, 0] - part[:, 2]).argmax()])
    d = ImageDraw.Draw(im)
    d.rectangle((715, 140, 1010, 190), fill=ground)
    mask = Image.new("L", (290 * K, 50 * K), 0)
    f = ImageFont.truetype("data/ttf/Cantarell-Regular.otf", 36 * K)
    word = "#MINKOWSKIKART"
    b = ImageDraw.Draw(mask).textbbox((0, 0), word, font=f, stroke_width=K)
    line = Image.new("L", (b[2] - b[0], b[3] - b[1]), 0)
    ImageDraw.Draw(line).text((-b[0], -b[1]), word, font=f, fill=255, stroke_width=K)
    line = line.resize((262, 28), Image.LANCZOS)
    im.paste(Image.new("RGBA", line.size, colour), (727, 153), line)
    im.save(TEX + "stkflag_lasDunasArena_a.png", optimize=True)


def forest():
    """Two emblems on the banner in the forest."""
    name = "stk-assets/tracks/black_forest/forest_startFlag.jpg"
    im = Image.open(name).convert("RGB")
    layer = im.resize((1024 * K, 1024 * K), Image.LANCZOS)
    for x, y in ((79, 489), (946, 489)):
        cone(ImageDraw.Draw(layer), x, y, 63, NAVY)
        box = (x - 64, y - 64, x + 64, y + 64)
        part = layer.crop([v * K for v in box]).resize((128, 128), Image.LANCZOS)
        im.paste(part, box[:2])
    im.save(name, quality=93)


def emblem(name, ground, ring):
    """The flags of Capture the Flag and the puck. The transparency is kept."""
    old = Image.open(name).convert("RGBA")
    im = Image.new("RGB", (256 * K, 256 * K), ground)
    cone(ImageDraw.Draw(im), 128, 128, 104, ground, ring)
    im = im.resize((256, 256), Image.LANCZOS).convert("RGBA")
    im.putalpha(old.getchannel("A"))
    im.save(name, optimize=True)


if __name__ == "__main__":
    banner()
    red_banner()
    volcano_flag()
    volcano_sign("welcome.jpg", (("VOLCANO", 88, 420), ("ISLAND", 190, 330)))
    volcano_sign("welcome_back.jpg", (("SEE YOU", 88, 360), ("AGAIN SOON", 190, 400)))
    screen("stkflag_blueStartingLine_a.png", "MINKOWSKI KART", 370, 11)
    screen("stkflag_orangeStartingLine_a.png", "MINKOWSKI KART", 370, 11)
    screen("stkflag_pinkStartingLine_a.png", "MINKOWSKI KART", 370, 11)
    las_dunas()
    emblem("stk-assets/models/blue_flag.png", (0, 20, 235), (255, 255, 255))
    emblem("stk-assets/models/red_flag.png", (235, 10, 10), (255, 255, 255))
    emblem("stk-assets/tracks/icy_soccer_field/puck.png", (0, 0, 0), (255, 255, 255))
    forest()
