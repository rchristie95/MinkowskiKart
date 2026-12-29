#!/usr/bin/env python3
"""Makes all pictures for the Steam page from one game picture and the logo.

    python steam/make_assets.py --picture race.png --logo data/gui/icons/logo_mk.png

Needs Pillow. The results go to steam/assets. Steam's rules and what each picture is
for are in ASSETS.md. Look at every result before you upload it.

--picture   A clean picture of the game without speedometer, names and other texts,
            3840 pixels wide if possible.
--hero      Another picture for the wide library banner. Default: the same picture.
--logo      The emblem, with a transparent background. It is used for the icons and
            stands beside the name in the library logo, not on the store pictures.
--wordmark  A finished picture of the name, transparent. Replaces the name that this
            script sets with the font of the game's titles.
--shade     How dark the upper part gets behind the name, 0 to 1. A name with an outline
            of its own needs less.
--focus     The important place of the picture, from 0,0 (top left) to 1,1. It stays
            visible when the picture is cut to a tall or a wide format.
--check     Only checks the sizes of the files in the folder.
"""

import argparse
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
NAME = ("MINKOWSKI", "KART")
INK = (8, 14, 22)

# file name: (width, height, how the name is set)
PICTURES = {
    "store_header_capsule.png": (920, 430, "wide"),
    "store_small_capsule.png": (462, 174, "small"),
    "store_main_capsule.png": (1232, 706, "wide"),
    "store_vertical_capsule.png": (748, 896, "tall"),
    "store_page_background.png": (1438, 810, "background"),
    "library_capsule.png": (600, 900, "tall"),
    "library_header.png": (920, 430, "wide"),
    "library_hero.png": (3840, 1240, "none"),
    "library_logo.png": (1280, 720, "logo"),
    "shortcut_icon.png": (256, 256, "icon"),
    "shortcut_icon.ico": (256, 256, "icon"),
    "app_icon.jpg": (184, 184, "icon"),
}


def fit(picture, size, focus):
    """Cuts and scales a picture so that it fills the size and keeps the focus."""
    width, height = size
    scale = max(width / picture.width, height / picture.height)
    box_w, box_h = width / scale, height / scale
    left = min(max(focus[0] * picture.width - box_w / 2, 0), picture.width - box_w)
    top = min(max(focus[1] * picture.height - box_h / 2, 0), picture.height - box_h)
    return picture.resize(size, Image.LANCZOS, (left, top, left + box_w, top + box_h))


def shade(size, strength):
    """Dark at the top, so that the name can be read on every picture."""
    width, height = size
    long = 256
    line = Image.new("L", (long, 1))
    for x in range(long):
        t = 1 - x / (long - 1)
        line.putpixel((x, 0), round(255 * strength * t * t * (3 - 2 * t)))
    mask = line.rotate(-90, expand=True).resize(size, Image.BICUBIC)
    return Image.merge("RGBA", [Image.new("L", (width, height), c) for c in INK] + [mask])


def text_image(line, font_path, width):
    """One line of white letters, exactly as wide as asked."""
    probe = ImageFont.truetype(str(font_path), 400)
    left, top, right, bottom = probe.getbbox(line)
    big = Image.new("L", (right - left, bottom - top), 0)
    ImageDraw.Draw(big).text((-left, -top), line, font=probe, fill=255)
    height = max(1, round(big.height * width / big.width))
    alpha = big.resize((width, height), Image.LANCZOS)
    white = Image.new("L", alpha.size, 255)
    return Image.merge("RGBA", (white, white, white, alpha))


def make_name(font_path, width):
    """The name in two lines, with a thin rule on each side of the short one."""
    first = text_image(NAME[0], font_path, width)
    second = text_image(NAME[1], font_path, round(width * 0.46))
    gap = round(first.height * 0.32)
    out = Image.new("RGBA", (width, first.height + gap + second.height))
    out.alpha_composite(first)
    y = first.height + gap
    out.alpha_composite(second, ((width - second.width) // 2, y))
    draw = ImageDraw.Draw(out)
    thick = max(1, round(first.height * 0.06))
    middle = y + second.height // 2
    side = (width - second.width) // 2 - gap
    for x in (0, width - side):
        draw.rectangle((x, middle - thick // 2, x + side - 1, middle - thick // 2 + thick - 1),
                       fill=(255, 255, 255, 255))
    return out


def with_shadow(image, radius, strength=0.75):
    """The picture with a soft shadow, and room around it for the shadow."""
    pad = radius * 3
    out = Image.new("RGBA", (image.width + 2 * pad, image.height + 2 * pad))
    alpha = Image.new("L", out.size)
    alpha.paste(image.getchannel("A"), (pad, pad))
    blurred = alpha.filter(ImageFilter.GaussianBlur(radius))
    blurred = blurred.point([min(255, round(v * strength * 1.4)) for v in range(256)])
    out.paste(INK + (255,), (0, 0) + out.size, blurred)
    out.alpha_composite(image, (pad, pad))
    return out, pad


def scale_to(image, width, height):
    """As large as possible inside the given size."""
    factor = min(width / image.width, height / image.height)
    return image.resize((max(1, round(image.width * factor)),
                         max(1, round(image.height * factor))), Image.LANCZOS)


class Maker:
    def __init__(self, args):
        self.picture = Image.open(args.picture).convert("RGB")
        self.shade = args.shade
        self.hero = Image.open(args.hero).convert("RGB") if args.hero else self.picture
        self.emblem = self.load_cut(args.logo)
        self.wordmark = self.load_cut(args.wordmark) if args.wordmark else None
        self.font = args.font
        self.focus = args.focus
        self.hero_focus = args.hero_focus or args.focus

    @staticmethod
    def load_cut(path):
        """Loads a transparent picture and removes the empty border."""
        image = Image.open(path).convert("RGBA")
        box = image.getchannel("A").point([0 if v < 8 else 255 for v in range(256)]).getbbox()
        if box is None:
            sys.exit(f"{path} is empty.")
        return image.crop(box)

    def title(self, width, height, emblem_too=False):
        """The name, or the finished wordmark, inside the given size."""
        if self.wordmark:
            return scale_to(self.wordmark, width, height)
        # Built large and then scaled, so that all sizes look the same
        out = make_name(self.font, 1600)
        if emblem_too:
            name = out
            emblem = scale_to(self.emblem, 2000, round(name.height * 1.5))
            out = Image.new("RGBA", (emblem.width + 130 + name.width, emblem.height))
            out.alpha_composite(emblem)
            out.alpha_composite(name, (emblem.width + 130, (emblem.height - name.height) // 2))
        return scale_to(out, width, height)

    def put(self, base, title, centre):
        title, pad = with_shadow(title, max(2, round(title.height * 0.05)))
        x = round(centre[0] * base.width - title.width / 2)
        y = round(centre[1] * base.height - title.height / 2)
        layer = Image.new("RGBA", base.size)
        layer.paste(title, (x, y))
        return Image.alpha_composite(base, layer)

    def make(self, width, height, kind):
        size = (width, height)
        if kind == "logo":
            # Stands alone on the hero picture, so it needs its own shadow
            title, _ = with_shadow(self.title(round(width * 0.9), round(height * 0.84),
                                              True), 14)
            out = Image.new("RGBA", size)
            out.alpha_composite(title, ((width - title.width) // 2,
                                        (height - title.height) // 2))
            return out
        if kind == "icon":
            out = Image.new("RGBA", size)
            emblem = scale_to(self.emblem, width, height)
            out.alpha_composite(emblem, ((width - emblem.width) // 2,
                                         (height - emblem.height) // 2))
            return out
        if kind == "none":
            return fit(self.hero, size, self.hero_focus)
        base = fit(self.picture, size, self.focus)
        if kind == "background":
            # Texts of the page stand on it, so it is dark and calm
            base = base.filter(ImageFilter.GaussianBlur(3))
            return Image.blend(base, Image.new("RGB", size, INK), 0.72)
        base = base.convert("RGBA")
        if kind == "small":
            # Only the name, nearly as wide as the picture: it is shown at 120 x 45
            base = Image.alpha_composite(base, Image.new("RGBA", size, INK + (90,)))
            title = self.title(round(width * 0.9), round(height * 0.78))
            return self.put(base, title, (0.5, 0.5)).convert("RGB")
        if kind == "tall":
            base = Image.alpha_composite(base, shade(size, 0.85 * self.shade))
            title = self.title(round(width * 0.84), round(height * 0.5))
            return self.put(base, title, (0.5, 0.17)).convert("RGB")
        base = Image.alpha_composite(base, shade(size, 0.85 * self.shade))
        title = self.title(round(width * 0.62), round(height * 0.42))
        return self.put(base, title, (0.5, 0.27)).convert("RGB")


def check(folder):
    """Compares the files with the sizes that Steam wants."""
    good = True
    for name, (width, height, kind) in PICTURES.items():
        path = folder / name
        if not path.is_file():
            print(f"  missing   {name}")
            good = False
            continue
        with Image.open(path) as image:
            text = f"{image.width}x{image.height}"
            if image.size != (width, height):
                print(f"  WRONG     {name}: {text}, must be {width}x{height}")
                good = False
            elif kind == "logo" and image.convert("RGBA").getchannel("A").getextrema()[0]:
                print(f"  WRONG     {name}: the background must be transparent")
                good = False
            else:
                print(f"  ok        {name}: {text}")
    return good


def place(text):
    x, y = (float(v) for v in text.split(","))
    if not (0 <= x <= 1 and 0 <= y <= 1):
        raise argparse.ArgumentTypeError("two numbers from 0 to 1, for example 0.5,0.6")
    return x, y


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--picture", type=Path)
    parser.add_argument("--hero", type=Path)
    parser.add_argument("--logo", type=Path)
    parser.add_argument("--wordmark", type=Path)
    parser.add_argument("--font", type=Path, default=ROOT / "data/ttf/SigmarOne.otf")
    parser.add_argument("--shade", type=float, default=1.0)
    parser.add_argument("--focus", type=place, default=(0.5, 0.6))
    parser.add_argument("--hero-focus", type=place)
    parser.add_argument("--out", type=Path, default=ROOT / "steam/assets")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()

    if not args.check:
        if not args.picture or not args.logo:
            parser.error("--picture and --logo are needed")
        maker = Maker(args)
        if maker.picture.width < 1920:
            print(f"Warning: the picture is only {maker.picture.width} pixels wide.")
        if maker.hero.width < 3840:
            print("Warning: the library banner is 3840 pixels wide and will be blurred, "
                  f"because its picture has only {maker.hero.width}.")
        args.out.mkdir(parents=True, exist_ok=True)
        for name, (width, height, kind) in PICTURES.items():
            image = maker.make(width, height, kind)
            path = args.out / name
            if path.suffix == ".jpg":
                flat = Image.new("RGB", image.size, INK)
                flat.paste(image, mask=image.getchannel("A"))
                flat.save(path, quality=95, subsampling=0)
            elif path.suffix == ".ico":
                image.save(path, sizes=[(s, s) for s in (16, 24, 32, 48, 64, 128, 256)])
            else:
                image.save(path, optimize=True)
    return 0 if check(args.out) else 1


if __name__ == "__main__":
    sys.exit(main())
