#!/usr/bin/env python3
"""Checks that the music of all tracks is about equally loud.

The loudness is that of the ogg file together with the gain in its .music file.
The script fails if a song of a track is more than 2 LU away from -14 LUFS. It
also names files with peaks far above full scale: the game decodes them to 16
bits, which cuts these peaks off.

Needs ffmpeg. Run it from any folder:

    python tools/check-loudness.py           the music of the tracks
    python tools/check-loudness.py --all     also other music and all sounds
"""

import argparse
import math
import os
import re
import subprocess
import sys
import xml.etree.ElementTree as ElementTree
from concurrent.futures import ThreadPoolExecutor

ASSETS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                      "stk-assets")
TARGET = -14.0
MAX_DIFFERENCE = 2.0
# A little above 0 is common for ogg files and can't be heard
MAX_PEAK = 2.0


def measure(path):
    """Returns the integrated loudness in LUFS and the true peak in dBTP."""
    log = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-i", path, "-map",
        "0:a:0", "-af", "apad=pad_dur=0.5,ebur128=peak=true", "-f", "null", "-"],
        stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, encoding="utf-8",
        errors="replace").stderr
    summary = log[log.rfind("Summary:"):]
    loudness = re.search(r"I:\s+(\S+) LUFS", summary)
    peak = re.search(r"Peak:\s+(\S+) dBFS", summary)
    if not loudness or not peak:
        raise RuntimeError("ffmpeg can't measure " + path)
    return float(loudness.group(1)), float(peak.group(1))


def find_files(extension):
    return sorted(os.path.join(folder, name)
                  for folder, _, names in os.walk(ASSETS)
                  for name in names if name.endswith(extension))


def find_track_music():
    """Returns the .music files of the tracks, with the tracks that use them. The
    music of a cut scene may be quieter, because somebody could speak there."""
    used = {}
    tracks = os.path.join(ASSETS, "tracks")
    for track in sorted(os.listdir(tracks)):
        path = os.path.join(tracks, track, "track.xml")
        if not os.path.exists(path):
            continue
        root = ElementTree.parse(path).getroot()
        if root.get("cutscene") == "Y":
            continue
        for name in root.get("music", "").split():
            own = os.path.join(tracks, track, name)
            shared = os.path.join(ASSETS, "music", name)
            used.setdefault(own if os.path.exists(own) else shared, []).append(track)
    return used


def main():
    parser = argparse.ArgumentParser(description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--all", action="store_true",
                        help="also check other music and all sounds")
    args = parser.parse_args()

    used = find_track_music()
    missing = [name for name in used if not os.path.exists(name)]
    errors = ["%s of %s doesn't exist" % (name, ", ".join(used[name]))
              for name in missing]
    wrong = set(missing)
    songs = []
    for name in find_files(".music") if args.all else sorted(used):
        if not os.path.exists(name):
            continue
        root = ElementTree.parse(name).getroot()
        for key in ("file", "fast-filename"):
            if root.get(key):
                songs.append((name, os.path.join(os.path.dirname(name), root.get(key)),
                              float(root.get("gain", "1"))))
    files = {song[1] for song in songs}
    if args.all:
        files.update(find_files(".ogg"))
    files = sorted(files)
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        measured = dict(zip(files, pool.map(measure, files)))

    print("  LUFS   gain  wanted  file")
    for name, ogg, gain in songs:
        loudness = measured[ogg][0]
        heard = loudness + 20.0 * math.log10(max(gain, 1e-6))
        wanted = 10.0 ** ((TARGET - loudness) / 20.0)
        bad = abs(heard - TARGET) > MAX_DIFFERENCE
        print("%6.1f  %5.2f  %6.2f  %s%s" % (heard, gain, wanted,
              os.path.relpath(ogg, ASSETS).replace(os.sep, "/"),
              "  <- too %s" % ("loud" if heard > TARGET else "quiet") if bad else ""))
        if bad and name in used:
            wrong.add(name)
            errors.append("%s has %.1f LUFS, set its gain to %.2f" % (
                os.path.basename(name), heard, wanted))
    for path in files:
        if measured[path][1] > MAX_PEAK:
            print("Warning: %s has peaks of %+.1f dBTP." % (
                os.path.relpath(path, ASSETS).replace(os.sep, "/"), measured[path][1]))
    for error in errors:
        print("Error: " + error)
    print("%d of %d songs of tracks are fine." % (len(used) - len(wrong), len(used)))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
