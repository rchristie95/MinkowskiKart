"""Cuts the trailer for the Steam page from films of the game.

    python steam/make_trailer.py FOLDER_WITH_TAKES

Needs ffmpeg and Pillow. A take is a folder of the test tool with the pictures of
MK_FILM=30 (see PARALLEL_TESTING.md). CUTS says which part of which take is shown.
The result is steam/trailer/trailer.mp4, 1920x1080, 30 pictures per second.
"""
import json
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "steam/trailer"
MUSIC = ROOT / "stk-assets/music/xeon6.ogg"
FONT = str(ROOT / "data/ttf/SigmarOne.otf")
FPS = 30

# take, first picture, seconds, text
CUTS = json.loads((ROOT / "steam/trailer_cuts.json").read_text(encoding="utf8"))


def caption(words, path):
    """A line of text between the items and the road, with an outline."""
    im = Image.new("RGBA", (1920, 1080))
    if words:
        d = ImageDraw.Draw(im)
        font = ImageFont.truetype(FONT, 76)
        d.text((960, 262), words, font=font, fill=(255, 246, 222), anchor="mm",
               stroke_width=9, stroke_fill=(14, 10, 20))
    im.save(path)


def end_card(path):
    im = Image.open(ROOT / "steam/assets/library_hero.png").convert("RGB")
    im = im.resize((3345, 1080), Image.LANCZOS).crop((712, 0, 2632, 1080))
    im = Image.blend(im, Image.new("RGB", im.size, (8, 8, 18)), 0.45).convert("RGBA")
    name = Image.open(ROOT / "steam/assets/library_logo.png").convert("RGBA")
    name = name.crop(name.getbbox())
    name = name.resize((1300, round(name.height * 1300 / name.width)), Image.LANCZOS)
    im.alpha_composite(name, (310, 400 - name.height // 2))
    d = ImageDraw.Draw(im)
    d.text((960, 640), "Free and open source", font=ImageFont.truetype(FONT, 72),
           fill=(255, 246, 222), anchor="mm", stroke_width=8, stroke_fill=(14, 10, 20))
    small = ImageFont.truetype(str(ROOT / "data/ttf/Cantarell-Regular.otf"), 30)
    for i, line in enumerate((
            "Based on SuperTuxKart, and not affiliated with its team",
            "Music: \"Xeon\", commissioned by Bart Kelsey (opengameart.org), CC BY-SA 3.0")):
        d.text((960, 950 + 44 * i), line, font=small, fill=(225, 225, 235), anchor="mm")
    im.convert("RGB").save(path)


def main():
    takes = Path(sys.argv[1])
    OUT.mkdir(exist_ok=True)
    work = takes / "trailer_work"
    work.mkdir(exist_ok=True)
    inputs, filters, total = [], [], 0.0
    for i, (take, first, seconds, words) in enumerate(CUTS):
        folder = takes / take / "config-0.10/screenshots"
        frames = round(seconds * FPS)
        if not (folder / f"film-{first + frames - 1:05d}.jpg").exists():
            sys.exit(f"{take} has no {first + frames} pictures.")
        caption(words, work / f"text{i}.png")
        inputs += ["-framerate", str(FPS), "-start_number", str(first), "-t", str(seconds),
                   "-i", str(folder / "film-%05d.jpg"), "-i", str(work / f"text{i}.png")]
        filters.append(f"[{2 * i}:v][{2 * i + 1}:v]overlay,setsar=1,format=yuv420p[v{i}]")
        total += seconds
    end_card(work / "end.png")
    n = len(CUTS)
    inputs += ["-loop", "1", "-framerate", str(FPS), "-t", "5", "-i", str(work / "end.png"),
               "-i", str(MUSIC)]
    filters.append(f"[{2 * n}:v]setsar=1,format=yuv420p,fade=in:0:12[v{n}]")
    total += 5
    filters.append("".join(f"[v{i}]" for i in range(n + 1)) + f"concat=n={n + 1}:v=1[v]")
    filters.append(f"[{2 * n + 1}:a]atrim=0:{total},afade=in:d=0.3,"
                   f"afade=out:st={total - 3}:d=3,volume=0.8[a]")
    subprocess.run(["ffmpeg", "-y", "-v", "error", *inputs, "-filter_complex", ";".join(filters),
                    "-map", "[v]", "-map", "[a]", "-c:v", "libx264", "-preset", "medium",
                    "-crf", "19", "-maxrate", "20M", "-bufsize", "40M", "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k",
                    "-movflags", "+faststart", str(OUT / "trailer.mp4")], check=True)
    print(f"{OUT / 'trailer.mp4'}: {total:.1f} s")


if __name__ == "__main__":
    main()
