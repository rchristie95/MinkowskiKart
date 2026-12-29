#!/usr/bin/env python3
#
#  Minkowski Kart - a fun racing game with go-kart
#  Copyright (C) 2026 Robson Christie
#
#  This program is free software; you can redistribute it and/or
#  modify it under the terms of the GNU General Public License
#  as published by the Free Software Foundation; either version 3
#  of the License, or (at your option) any later version.
#
#  This program is distributed in the hope that it will be useful,
#  but WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#  GNU General Public License for more details.
"""Lists the files of data/ and stk-assets/ that no licence entry covers.

Usage: python tools/check-licences.py [--unclear] [--stale] [--where FILE ...]

  (nothing)  files without an entry; the exit code is 1 if there are any
  --unclear  also the files whose entry says that the licence is not known
  --stale    also names in licence files that fit no file any more
  --where    shows the entry that counts for the given files

How an entry is found: the licence file (licenses.txt, License.txt, LICENSE ...) in the
folder of the file comes first, then the ones in the folders above it. In each of them
the entry with the most exact name counts: "a.png" before "a*.png" before "*". Between
two equal ones the later one counts.

There are two kinds of licence files:
  - with blocks "Files: / Copyright: / License:" (Debian copyright format). Names are
    relative to the folder of the licence file.
  - free text, as in many old tracks. There, a file counts as covered if the text has
    its name, with or without the ending (files like track.xml only with it).

It checks that an entry exists, not that the entry is right.
"""

import argparse
import collections
import fnmatch
import os
import re
import subprocess
import sys

ROOTS = ("data", "stk-assets")
LICENCE_FILE = re.compile(r"^(licen[cs]es?|copying)(\.(txt|md))?$", re.I)
# Files that are licence texts or credits themselves
IS_TEXT = re.compile(r"(licen[cs]es?|copying|/credits)(\.(txt|md|rtf|php))?$", re.I)
UNCLEAR = re.compile(r"unknown|not stated|to be stated|not certain", re.I)

FREE_TEXT = "see the text"

Entry = collections.namedtuple("Entry", "source pattern licence author")


def tracked_files(repo):
    """Files that git knows or would add, without the ones deleted on the disk."""
    out = subprocess.run(
        ["git", "-C", repo, "-c", "core.quotepath=off", "ls-files", "-c", "-o",
         "--exclude-standard", "--"] + list(ROOTS),
        check=True, capture_output=True, encoding="utf-8").stdout
    return sorted({f for f in out.split("\n")
                   if f and os.path.isfile(os.path.join(repo, f))})


def read_text(path):
    with open(path, "rb") as f:
        raw = f.read()
    try:
        return raw.decode("utf-8-sig")
    except UnicodeDecodeError:
        return raw.decode("cp1252", "replace")


def parse_blocks(source, text):
    """Entries of a licence file in the Debian copyright format."""
    entries = []
    block = {}
    key = None

    def finish():
        names = " ".join(block.get("files", [])).replace(",", " ").split()
        licence = " ".join(block.get("license", [])).strip()
        author = " ".join(block.get("copyright", [])).strip()
        entries.extend(Entry(source, n, licence, author) for n in names)

    for line in text.splitlines():
        match = re.match(r"^(Files?|Copyright|License|Comment)\s*:\s*(.*)$", line, re.I)
        if match:
            key = match.group(1).lower()
            key = "files" if key == "file" else key
            if key == "files":
                finish()
                block = {}
            block.setdefault(key, []).append(match.group(2))
        elif not line.strip():
            key = None
        elif re.match(r"^[A-Z][A-Za-z-]*:", line):
            key = None
        elif key:
            block[key].append(line.strip())
    finish()
    return entries


def fits(pattern, name):
    """How exactly a pattern fits a path: 0 not at all, 3 the very name."""
    if pattern == name:
        return 3
    if pattern == os.path.splitext(name)[0]:
        return 2
    if fnmatch.fnmatchcase(name, pattern):
        # A star alone says least, then a star for a kind of file ("*.png")
        if not pattern.strip("*"):
            return 1
        return 1.2 if re.match(r"^\*\.\w+$", pattern) else 2
    return 0


class LicenceFile:
    def __init__(self, repo, path):
        self.path = path
        self.folder = os.path.dirname(path)
        self.text = read_text(os.path.join(repo, path))
        self.entries = parse_blocks(path, self.text)
        # Some old files have a few blocks and then free text
        self.words = None
        if not self.entries or not os.path.basename(path).lower().startswith("licenses"):
            self.words = self.text.lower()

    def find(self, path):
        name = path[len(self.folder) + 1:]
        best, best_fit = None, 0
        for entry in self.entries:
            fit = fits(entry.pattern, name)
            if fit and fit >= best_fit:
                best, best_fit = entry, fit
        if not best and self.words is not None:
            return self.find_in_words(os.path.basename(name))
        return best

    def find_in_words(self, name):
        name = name.lower()
        stem = os.path.splitext(name)[0]
        # "track" or "scene" in a sentence says nothing about track.xml or scene.xml
        for word in (name,) if name.endswith(".xml") else (name, stem):
            if re.search(r"(?<![\w.-])" + re.escape(word) + r"(?![\w-])", self.words):
                return Entry(self.path, word, FREE_TEXT, FREE_TEXT)
        # Names with a star, as in "marswindow*.jpg"
        for word in re.findall(r"[\w.-]*[\w-]\*[\w.*-]*", self.words):
            if fnmatch.fnmatchcase(name, word) or fnmatch.fnmatchcase(stem, word):
                return Entry(self.path, word, FREE_TEXT, FREE_TEXT)
        return None


def main():
    parser = argparse.ArgumentParser(
        description="Lists files of data/ and stk-assets/ without a licence entry.")
    parser.add_argument("--unclear", action="store_true",
                        help="also files whose entry says that the licence is not known")
    parser.add_argument("--stale", action="store_true",
                        help="also names in licence files that fit no file")
    parser.add_argument("--where", nargs="+", metavar="FILE",
                        help="show the entry of these files")
    args = parser.parse_args()
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8")

    repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    files = tracked_files(repo)
    licences = collections.defaultdict(list)
    for path in files:
        if LICENCE_FILE.match(os.path.basename(path)):
            found = LicenceFile(repo, path)
            licences[found.folder].append(found)

    missing, unclear, covered = [], [], 0
    where = {f.replace("\\", "/") for f in args.where or []}
    for path in files:
        if IS_TEXT.search(path):
            continue
        entry, folder = None, os.path.dirname(path)
        while folder and not entry:
            # Blocks say more than free text, but free text more than a block for "*"
            rank = 0
            for licence in licences.get(folder, []):
                hit = licence.find(path)
                if not hit:
                    continue
                fit = 1.5
                if hit.licence != FREE_TEXT:
                    fit = fits(hit.pattern, path[len(folder) + 1:])
                if fit > rank:
                    entry, rank = hit, fit
            folder = os.path.dirname(folder)
        if path in where:
            print("%s\n  entry:   %s in %s\n  author:  %s\n  licence: %s" %
                  ((path, entry.pattern, entry.source, entry.author, entry.licence)
                   if entry else (path, "none", "-", "-", "-")))
        if not entry:
            missing.append(path)
        elif not entry.licence or UNCLEAR.search(entry.licence):
            unclear.append((path, entry))
        else:
            covered += 1
    if where:
        return 0

    if missing:
        print("Files without a licence entry:")
        for path in missing:
            print("  " + path)
    if args.unclear:
        print("Files whose entry says that the licence is not known:")
        for path, entry in unclear:
            print("  %s  [%s]" % (path, entry.licence or "no licence line"))
    if args.stale:
        print("Names in licence files that fit no file:")
        for licence in (x for group in licences.values() for x in group):
            start = len(licence.folder) + 1
            names = [f[start:] for f in files if f.startswith(licence.folder + "/")]
            for entry in licence.entries:
                if not any(fits(entry.pattern, name) for name in names):
                    print("  %s: %s" % (licence.path, entry.pattern))
    print("%d files with a licence, %d with an entry that says it is not known, "
          "%d without an entry" % (covered, len(unclear), len(missing)))
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
