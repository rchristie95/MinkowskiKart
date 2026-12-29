#!/usr/bin/env python3
"""Check a kart built by build_kart.py and copy it into the game.

    python install_kart.py planck [einstein ...]     check and install
    python install_kart.py --check planck            check only
    python install_kart.py --restore planck          back to the original

The name, type, physics, headlights and icon come from the original kart.xml
in kart-sources/<kart>/backup-original/.

All models are 1.5 long. SIZE makes the karts that look too big smaller, with
their drivers, wheels and collision boxes; kart-sources/ keeps the full size.
"""
import re
import shutil
import struct
import sys
from pathlib import Path

import numpy as np

import skinned_spm
from split_kart_wheels import read_spm

REPO = Path(__file__).resolve().parents[1]
SIZE = {"curie": 0.78, "einstein": 0.92, "noether": 0.92}


def scale_model(path, s):
    """Scale a static or skinned .spm file in place."""
    data = bytearray(path.read_bytes())
    skinned = data[:3] == b"SP\x09"
    if not skinned and data[:3] != b"SP\x0a" or data[3] != 1:
        raise ValueError(f"{path}: unknown kind of model")

    def scale(position, count, stride):
        """The first three floats of each entry are a position."""
        v = np.ndarray((count, 3), "<f4", data, position, (stride, 4))
        v *= s
        return position + count * stride

    def skip_text(position):
        return position + 1 + data[position]

    scale(4, 2, 12)                                        # bounding box
    pos = 30
    two_uvs = []
    for _ in range(struct.unpack_from("<H", data, 28)[0]):
        second = skip_text(pos)
        two_uvs.append(bool(data[pos]) + bool(data[second]))
        pos = skip_text(second)
    meshes, pos = struct.unpack_from("<H", data, pos)[0], pos + 2
    for _ in range(meshes):
        parts, pos = struct.unpack_from("<H", data, pos)[0], pos + 2
        for _ in range(parts):
            count, indices, texture = struct.unpack_from("<IIH", data, pos)
            stride = 16 + 4 * two_uvs[texture] + (16 if skinned else 0)
            pos = scale(pos + 10, count, stride)
            pos += indices * (2 if count > 255 else 1)
    if skinned:
        armatures, pos = data[pos], pos + 3
        for _ in range(armatures):
            total, pos = struct.unpack_from("<H", data, pos + 2)[0], pos + 4
            for _ in range(total):
                pos = skip_text(pos)
            pos = scale(pos, total, 40) + 2 * total
            frames, pos = struct.unpack_from("<H", data, pos)[0], pos + 2
            for _ in range(frames):
                pos = scale(pos + 2, total, 40)
    if pos != len(data):
        raise ValueError(f"{path}: {len(data) - pos} bytes left")
    path.write_bytes(data)


def scale_xml(xml, s):
    def numbers(match):
        return match[1] + " ".join(
            f"{float(n) * s:.4f}" for n in match[2].split()) + '"'
    return re.sub(r'(\b(?:position|eye|gravity-shift|min-suspension|'
                  r'max-suspension|width|height|length)=")([^"]*)"',
                  numbers, xml)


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
        xml = xml.replace("  <headlights>", nodes + "  <headlights>")
        if name in SIZE:
            for f in target.glob("*.spm"):
                scale_model(f, SIZE[name])
            xml = scale_xml(xml, SIZE[name])
        (target / "kart.xml").write_text(xml, encoding="utf8", newline="\n")
        print("installed", name)


main()
