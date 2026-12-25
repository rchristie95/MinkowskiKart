#!/usr/bin/env python3
"""Check a kart built by build_kart.py and copy it into the game.

    python install_kart.py planck [einstein ...]     check and install
    python install_kart.py --check planck            check only
    python install_kart.py --restore planck          back to the original

The name, type, physics, headlights and icon come from the original kart.xml
in kart-sources/<kart>/backup-original/.
"""
import shutil
import sys
from pathlib import Path

import numpy as np

import skinned_spm
from split_kart_wheels import read_spm

REPO = Path(__file__).resolve().parents[1]


def check(name):
    source = REPO / "kart-sources" / name
    old = read_spm(source / "backup-original" / f"{name}.spm")[0]
    old = old.reshape(-1, 8)[:, :3]
    model = skinned_spm.read(source / "export" / f"{name}.spm")
    buffers = model[0] if isinstance(model, tuple) else model["buffers"]
    new = np.concatenate([b[1]["p"] for b in buffers])
    old, new = old.astype(float), new.astype(float)
    size = [np.ptp(q, 0).round(3) for q in (old, new)]
    low = [q[:, 1].min().round(3) for q in (old, new)]
    good = (size[0] == size[1]).all() and low[0] == low[1] == 0
    print(name, "size", *size[1], "original", *size[0], "lowest", low[1],
          "ok" if good else "WRONG")
    return good


def main():
    names = [n for n in sys.argv[1:] if not n.startswith("--")]
    for name in names:
        source = REPO / "kart-sources" / name
        target = REPO / "stk-assets" / "karts" / name
        original = source / "backup-original"
        if "--restore" in sys.argv:
            for f in target.glob("wheel-*.spm"):
                f.unlink()
            for f in original.iterdir():
                shutil.copy2(f, target)
            continue
        if not check(name):
            sys.exit(1)
        if "--check" in sys.argv:
            continue
        xml = (original / "kart.xml").read_text(encoding="utf8")
        nodes = (source / "export" / "kart-nodes.xml").read_text()
        assert xml.count("  <headlights>") == 1 and "<wheels>" not in xml
        for f in source.glob("export/*.spm"):
            shutil.copy2(f, target)
        shutil.copy2(source / "export" / f"{name}.png", target)
        (target / "kart.xml").write_text(
            xml.replace("  <headlights>", nodes + "  <headlights>"),
            encoding="utf8", newline="\n")
        print("installed", name)


main()
