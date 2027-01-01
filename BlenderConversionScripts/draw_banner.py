"""Draws the banners and signs at the road that have the name of the game, with Pillow.

The emblem is a light cone with a world line, and the font is SigmarOne, which is in
data/ttf. Run it from the root of the repository.
"""
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

TEX = "stk-assets/textures/"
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


def emblem(name, ground, ring):
    """The flags of Capture the Flag. The transparency is kept."""
    old = Image.open(name).convert("RGBA")
    im = Image.new("RGB", (256 * K, 256 * K), ground)
    cone(ImageDraw.Draw(im), 128, 128, 104, ground, ring)
    im = im.resize((256, 256), Image.LANCZOS).convert("RGBA")
    im.putalpha(old.getchannel("A"))
    im.save(name, optimize=True)


if __name__ == "__main__":
    banner()
    emblem("stk-assets/models/blue_flag.png", (0, 20, 235), (255, 255, 255))
    emblem("stk-assets/models/red_flag.png", (235, 10, 10), (255, 255, 255))
