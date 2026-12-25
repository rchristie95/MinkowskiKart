#!/usr/bin/env python3
"""Cut the wheels out of a fused Minkowski Kart model.

The generated karts are one connected mesh. This script reads the original
static .spm, and writes a body without wheels plus four separate wheels:

    python split_kart_wheels.py minkowski --source <original.spm> --out <dir>

It needs only numpy; Blender is not required. Everything is in game
coordinates (+X right, +Y up, +Z forward).

* Wheel: the clean outer half of the generated wheel is kept, corrected to a
  true circle and mirrored, which gives a closed wheel without the suspension
  parts that are fused to its inner side.
* Body: cut at the inner face of the tyre, and every cut is capped.
* Zero-area triangles at the corners of the original bounding box keep the
  size, and with it the handling, of the kart unchanged.
"""

from __future__ import annotations

import argparse
import struct
from pathlib import Path

import numpy as np

WHEEL_NAMES = ("front-right", "front-left", "rear-right", "rear-left")

# copy: use the mirrored mesh of that wheel, for a wheel with broken faces
# or texture.
# side: +1 right, -1 left. y, z, radius: fitted tyre circle. inner: |x| of
# the inner tyre face, where the body is cut. middle: |x| of the mirror plane.
KARTS = {
    "minkowski": {
        "wheels": {
            "front-right": dict(side=1, y=0.1217, z=0.3007, radius=0.1204,
                                inner=0.335, middle=0.405),
            "front-left": dict(side=-1, y=0.1215, z=0.2996, radius=0.1194,
                               inner=0.332, middle=0.402, copy="front-right"),
            "rear-right": dict(side=1, y=0.1239, z=-0.6250, radius=0.1212,
                               inner=0.318, middle=0.401),
            "rear-left": dict(side=-1, y=0.1233, z=-0.6208, radius=0.1219,
                              inner=0.318, middle=0.401, copy="rear-right"),
        },
        # The bumper tips touch the front tyres. Move them forward a little,
        # so that the tyres are free at full steering lock.
        "bumper": dict(x=(0.31, 0.34), z=(0.41, 0.52), shift=0.026),
    },
}

VERTEX = np.dtype([("p", "<3f4"), ("n", "<u4"), ("uv", "<2f2")])


# --- SPM -------------------------------------------------------------------
def unpack_normals(packed):
    out = np.empty((len(packed), 3))
    for axis in range(3):
        value = ((packed >> (10 * axis)) & 1023).astype(int)
        value[value > 511] -= 1024
        out[:, axis] = np.where(value > 0, value / 511.0, value / 512.0)
    return out


def pack_normals(normals):
    normals = np.clip(normals, -1.0, 1.0)
    value = np.where(normals > 0, np.floor(normals * 511.0 + 0.5),
                     np.ceil(normals * 512.0 - 0.5)).astype(int) & 1023
    return (value[:, 0] | value[:, 1] << 10 | value[:, 2] << 20).astype("<u4")


def read_spm(path):
    """Returns corner data of shape (triangles, 3, 8): position, normal, uv."""
    data = Path(path).read_bytes()
    if data[:4] != b"SP\x0a\x01":
        raise ValueError(f"{path} is not a static SPM with normals only")
    offset = 30
    textures = []
    for _ in range(2 * struct.unpack_from("<H", data, 28)[0]):
        size = data[offset]
        textures.append(data[offset + 1:offset + 1 + size].decode())
        offset += 1 + size
    if struct.unpack_from("<HH", data, offset) != (1, 1):
        raise ValueError(f"{path} has more than one mesh buffer")
    vertices, indices, _ = struct.unpack_from("<IIH", data, offset + 4)
    offset += 14
    v = np.frombuffer(data, VERTEX, vertices, offset)
    offset += v.nbytes
    index = np.frombuffer(data, "<u2" if vertices > 255 else "u1", indices, offset)
    corners = np.hstack([v["p"].astype(float), unpack_normals(v["n"]),
                         v["uv"].astype(float)])
    return corners[index].reshape(-1, 3, 8), textures[0]


def write_spm(path, corners, texture):
    flat = corners.reshape(-1, 8)
    v = np.zeros(len(flat), VERTEX)
    v["p"] = flat[:, :3]
    v["n"] = pack_normals(flat[:, 3:6])
    v["uv"] = flat[:, 6:]
    unique, index = np.unique(v, return_inverse=True)
    if len(unique) > 65535:
        raise ValueError(f"{path}: too many vertices ({len(unique)})")
    name = texture.encode()
    with open(path, "wb") as f:
        f.write(b"SP\x0a\x01")
        f.write(struct.pack("<6f", *unique["p"].min(0), *unique["p"].max(0)))
        f.write(struct.pack("<HB", 1, len(name)) + name + b"\0")
        f.write(struct.pack("<HHIIH", 1, 1, len(unique), len(index), 0))
        f.write(unique.tobytes())
        f.write(index.astype("<u2" if len(unique) > 255 else "u1").tobytes())
    return len(unique), len(index) // 3


# --- geometry --------------------------------------------------------------
def clip(corners, side, plane):
    """Splits triangles at |x| = plane. Returns (outside, inside)."""
    parts = ([], [])
    for triangle in corners:
        distance = triangle[:, 0] * side - plane
        for part, sign in zip(parts, (1, -1)):
            d = distance * sign
            if (d >= 0).all():
                if (d > 0).any():
                    part.append(triangle)
                continue
            polygon = []
            for i in range(3):
                j = (i + 1) % 3
                if d[i] >= 0:
                    polygon.append(triangle[i])
                if (d[i] > 0) != (d[j] > 0) and d[i] != 0 and d[j] != 0:
                    # Always interpolate in the same direction, so that both
                    # neighbours of an edge get exactly the same point.
                    a, b = sorted((i, j), key=lambda k: tuple(triangle[k, :3]))
                    t = distance[a] / (distance[a] - distance[b])
                    point = triangle[a] + t * (triangle[b] - triangle[a])
                    point[0] = plane * side
                    polygon.append(point)
            for k in range(1, len(polygon) - 1):
                part.append(np.array([polygon[0], polygon[k], polygon[k + 1]]))
    return tuple(np.array(p).reshape(-1, 3, 8) for p in parts)


def weld(corners):
    keys = np.round(corners[..., :3].reshape(-1, 3), 5) + 0.0
    points, index = np.unique(keys, axis=0, return_inverse=True)
    return points, index.reshape(-1, 3)


def boundary_edges(corners):
    """Directed welded edges without an opposite partner."""
    points, faces = weld(corners)
    count = {}
    for f in faces:
        for a, b in ((f[0], f[1]), (f[1], f[2]), (f[2], f[0])):
            if a != b:
                count[a, b] = count.get((a, b), 0) + 1
    return points, [e for e, n in count.items() if n > count.get(e[::-1], 0)]


def edge_keys(corners):
    points, edges = boundary_edges(corners)
    return {(tuple(points[a]), tuple(points[b])) for a, b in edges}


def cap(corners, side, plane=None, known=()):
    """Closes the openings of the cut at |x| = plane, or without a plane all
    openings that are not in the set of known edges."""
    points, edges = boundary_edges(corners)
    if plane is not None:
        edges = [e for e in edges
                 if all(abs(points[i, 0] * side - plane) < 2e-5 for i in e)]
    else:
        edges = [(a, b) for a, b in edges
                 if (tuple(points[a]), tuple(points[b])) not in known]
    flat = corners.reshape(-1, 8)
    keys = {tuple(k): i for i, k in
            enumerate(np.round(flat[:, :3], 5) + 0.0)}
    # Group the edges into connected openings and fan each from its centre.
    parent = {}

    def find(i):
        while parent.setdefault(i, i) != i:
            i = parent[i]
        return i
    for a, b in edges:
        parent[find(a)] = find(b)
    groups = {}
    for a, b in edges:
        groups.setdefault(find(a), []).append((a, b))
    result = []
    for group in groups.values():
        ring = sorted({i for e in group for i in e})
        corner = {i: flat[keys[tuple(points[i])]].copy() for i in ring}
        middle = points[ring].mean(0)
        normal = sum(np.cross(points[b] - middle, points[a] - middle)
                     for a, b in group)
        normal = normal / max(np.linalg.norm(normal), 1e-12)
        rim_uv = corner[ring[0]][6:].copy()
        for c in corner.values():
            c[3:6] = normal
            c[6:] = rim_uv
        centre = np.mean([corner[i] for i in ring], axis=0)
        for a, b in group:
            result.append(np.array([corner[b], corner[a], centre]))
    print(f"    capped {len(groups)} opening(s) with {len(result)} triangles")
    return np.array(result).reshape(-1, 3, 8)


def radial(corners, wheel):
    return np.hypot(corners[..., 1] - wheel["y"], corners[..., 2] - wheel["z"])


def make_round(half, wheel):
    """Removes the low-order out-of-roundness of a generated wheel."""
    out = half.copy()
    y, z = out[..., 1] - wheel["y"], out[..., 2] - wheel["z"]
    r, angle = np.hypot(y, z), np.arctan2(y, z)
    bins = 24
    index = ((angle + np.pi) / (2 * np.pi) * bins).astype(int) % bins
    rows, values = [], []
    for b in range(bins):
        mask = index == b
        if mask.any():
            k = np.argmax(np.where(mask, r, 0))
            rows.append(angle.flat[k])
            values.append(r.flat[k])
    rows, values = np.array(rows), np.array(values)

    def basis(a):
        return np.stack([np.ones_like(a)] + [f(n * a) for n in (1, 2, 3)
                                             for f in (np.cos, np.sin)], -1)
    fit = np.linalg.lstsq(basis(rows), values, rcond=None)[0]
    print(f"    radius before {values.min():.4f}..{values.max():.4f}", end="")
    # Rim and hub are corrected in proportion, so nothing shears.
    scale = wheel["radius"] / (basis(angle) @ fit)
    out[..., 1], out[..., 2] = y * scale, z * scale
    after = values * wheel["radius"] / (basis(rows) @ fit)
    print(f", after {after.min():.4f}..{after.max():.4f}")
    return out


def largest_component(corners):
    _, faces = weld(corners)
    parent = list(range(faces.max() + 1))

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i
    for a, b, c in faces:
        parent[find(a)] = find(b)
        parent[find(b)] = find(c)
    label = np.array([find(f[0]) for f in faces])
    names, counts = np.unique(label, return_counts=True)
    if len(names) > 1:
        print(f"    components (faces): {sorted(counts, reverse=True)[:8]}")
    return corners[label == names[np.argmax(counts)]]


def split(name, source, out_dir):
    config = KARTS[name]
    body, texture = read_spm(source)
    box = body[..., :3].reshape(-1, 3).min(0), body[..., :3].reshape(-1, 3).max(0)
    print(f"{name}: {len(body)} triangles, box {box[0]} {box[1]}")
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    xml = ["  <wheels>"]
    halves = {}
    for wheel_name in WHEEL_NAMES:
        wheel = config["wheels"][wheel_name]
        side, limit = wheel["side"], wheel["radius"] + 0.008
        print(f"  {wheel_name}")
        r = radial(body, wheel)
        near = (r.min(1) < limit) & ((body[..., 0] * side).max(1) > wheel["inner"])
        outside, inside = clip(body[near], side, wheel["inner"])
        in_wheel = (radial(outside, wheel) < limit).all(1)
        print(f"    {in_wheel.sum()} wheel faces, "
              f"{(~in_wheel).sum()} faces cross the tyre radius")
        known = edge_keys(body)
        kept = np.concatenate([body[~near], inside, outside[~in_wheel]])
        kept = np.concatenate([kept, cap(kept, side, wheel["inner"])])
        body = np.concatenate([kept, cap(kept, side, known=known)])

        if "copy" in wheel:
            half = halves[wheel["copy"]][:, ::-1].copy()
            half[..., 0] *= -1
            half[..., 3] *= -1
            half[..., 1:3] *= (wheel["radius"]
                               / config["wheels"][wheel["copy"]]["radius"])
        else:
            half, _ = clip(outside[in_wheel], side, wheel["middle"])
            half = make_round(largest_component(half), wheel)
            half[..., 0] -= wheel["middle"] * side
        halves[wheel_name] = half
        mirrored = half[:, ::-1].copy()
        mirrored[..., 0] *= -1
        mirrored[..., 3] *= -1
        mesh = np.concatenate([half, mirrored])
        print(f"    open edges: {len(boundary_edges(mesh)[1])}, "
              f"width {np.ptp(mesh[..., 0]):.3f}")
        write_spm(out_dir / f"wheel-{wheel_name}.spm", mesh, texture)
        xml.append(f'    <{wheel_name} position="{wheel["middle"] * side:.4f} '
                   f'{wheel["y"]:.4f} {wheel["z"]:.4f}" '
                   f'model="wheel-{wheel_name}.spm" />')
    xml.append("  </wheels>")

    if "bumper" in config:
        b = config["bumper"]
        x = np.clip((np.abs(body[..., 0]) - b["x"][0]) / np.ptp(b["x"]), 0, 1)
        z = np.clip((b["z"][1] - body[..., 2]) / np.ptp(b["z"]), 0, 1)
        z[body[..., 2] < b["z"][0] - 0.02] = 0  # nothing behind the bumper
        body[..., 2] += b["shift"] * x * z

    markers = np.zeros((2, 3, 8))
    markers[:, :, 4] = 1.0
    markers[0, :, :3], markers[1, :, :3] = box
    print("  body: vertices, triangles =",
          write_spm(out_dir / f"{name}.spm", np.concatenate([body, markers]), texture))
    print("\n".join(xml))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("kart", choices=sorted(KARTS))
    parser.add_argument("--source", required=True, help="original fused .spm")
    parser.add_argument("--out", required=True, help="output folder")
    arguments = parser.parse_args()
    split(arguments.kart, arguments.source, arguments.out)
