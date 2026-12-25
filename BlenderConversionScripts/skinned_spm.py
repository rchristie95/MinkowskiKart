#!/usr/bin/env python3
"""Read and write skinned (animated) .spm models. Needs only numpy.

The layout follows src/graphics/sp_mesh_loader.cpp and GE::Armature::read() in
lib/graphics_engine/include/ge_animation.hpp. Everything is in game coordinates
(+X right, +Y up, +Z forward), matrices are 4x4 for column vectors.

    python skinned_spm.py info <file.spm>
    python skinned_spm.py selftest <file.spm> ...   # read, write, compare

The vertices are stored in the pose of the bind frame, which for a kart must be
the "straight" frame: the game takes the size of the kart from the vertices.
"""

from __future__ import annotations

import struct
import sys
import tempfile
from pathlib import Path

import numpy as np


# --- transforms ------------------------------------------------------------
def quaternion_to_matrix(q):
    """irr::core::quaternion::getMatrix(), q = (x, y, z, w)."""
    x, y, z, w = np.asarray(q, float) / np.linalg.norm(q)
    return np.array([
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def matrix_to_quaternion(m):
    trace = np.trace(m)
    if trace > 0:
        s = 2 * np.sqrt(trace + 1)
        q = [(m[2, 1] - m[1, 2]) / s, (m[0, 2] - m[2, 0]) / s,
             (m[1, 0] - m[0, 1]) / s, s / 4]
    else:
        i = int(np.argmax(np.diag(m)))
        j, k = (i + 1) % 3, (i + 2) % 3
        s = 2 * np.sqrt(1 + m[i, i] - m[j, j] - m[k, k])
        q = [0.0] * 4
        q[i] = s / 4
        q[j] = (m[j, i] + m[i, j]) / s
        q[k] = (m[k, i] + m[i, k]) / s
        q[3] = (m[k, j] - m[j, k]) / s
    return np.array(q) / np.linalg.norm(q)


def compose(lrs):
    m = np.eye(4)
    m[:3, :3] = quaternion_to_matrix(lrs[3:7]) * lrs[7:10]
    m[:3, 3] = lrs[:3]
    return m


def decompose(m):
    """Location, quaternion (x, y, z, w) and scale. Shear cannot be stored."""
    scale = np.linalg.norm(m[:3, :3], axis=0)
    rotation = m[:3, :3] / scale
    if np.linalg.det(rotation) < 0:
        raise ValueError("mirrored joint matrix")
    if abs(rotation.T @ rotation - np.eye(3)).max() > 1e-3:
        raise ValueError("sheared joint matrix")
    return np.concatenate([m[:3, 3], matrix_to_quaternion(rotation), scale])


def world_matrices(local, parents):
    out = [None] * len(parents)

    def get(i):
        if out[i] is None:
            m = compose(local[i])
            out[i] = m if parents[i] < 0 else get(parents[i]) @ m
        return out[i]
    return np.array([get(i) for i in range(len(parents))])


def pack_normals(n):
    n = np.clip(n, -1.0, 1.0)
    v = np.where(n > 0, np.floor(n * 511 + 0.5), np.ceil(n * 512 - 0.5))
    v = v.astype(int) & 1023
    return (v[:, 0] | v[:, 1] << 10 | v[:, 2] << 20).astype("<u4")


# --- file ------------------------------------------------------------------
def vertex_type(uv=1, normal=True, color=False, tangent=False):
    fields = [("p", "<3f4")]
    if normal:
        fields.append(("n", "<u4"))
    if color:
        raise ValueError("vertex colours are not supported")
    if uv:
        fields.append(("uv", "<2f2"))
        if uv > 1:
            fields.append(("uv2", "<2f2"))
        if tangent:
            fields.append(("t", "<u4"))
    return np.dtype(fields + [("j", "<4i2"), ("w", "<4f2")])


def write(path, buffers, textures, armature):
    """buffers: list of (texture index, dict p n uv j w, triangles).
    armature: dict names, parents, bind, frames {number: [n, 10] local}.
    """
    names, parents = armature["names"], armature["parents"]
    frames = sorted(armature["frames"].items())
    points = np.concatenate([b[1]["p"] for b in buffers])
    with open(path, "wb") as f:
        # Version 1, type 1 (SPMA), normals only
        f.write(b"SP\x09\x01")
        f.write(struct.pack("<6f", *points.min(0), *points.max(0)))
        f.write(struct.pack("<H", len(textures)))
        for name in textures:
            f.write(struct.pack("<B", len(name)) + name.encode() + b"\0")
        f.write(struct.pack("<HH", 1, len(buffers)))
        for texture, data, triangles in buffers:
            v = np.zeros(len(data["p"]), vertex_type())
            weights = np.asarray(data["w"], float)
            if abs(weights.sum(1) - 1).max() > 1e-3:
                raise ValueError("weights are not normalised")
            order = np.argsort(-weights, axis=1)
            weights = np.take_along_axis(weights, order, 1)
            joints = np.take_along_axis(np.asarray(data["j"]), order, 1)
            v["p"], v["uv"] = data["p"], data["uv"]
            v["n"] = pack_normals(np.asarray(data["n"]))
            v["j"] = np.where(weights > 0, joints, -1)
            v["w"] = weights
            index = np.asarray(triangles).reshape(-1)
            if len(v) > 65535 or index.max() >= len(v):
                raise ValueError("bad vertex or index count")
            f.write(struct.pack("<IIH", len(v), len(index), texture))
            f.write(v.tobytes())
            f.write(index.astype("<u2" if len(v) > 255 else "u1").tobytes())
        f.write(struct.pack("<BH", 1, armature["bind"]))
        f.write(struct.pack("<HH", len(names), len(names)))
        for name in names:
            f.write(struct.pack("<B", len(name)) + name.encode())
        bind = world_matrices(dict(frames)[armature["bind"]], parents)
        inverse = [decompose(np.linalg.inv(m)) for m in bind]
        f.write(np.array(inverse, "<f4").tobytes())
        f.write(np.array(parents, "<i2").tobytes())
        f.write(struct.pack("<H", len(frames)))
        for number, local in frames:
            f.write(struct.pack("<H", number))
            f.write(np.asarray(local, "<f4").tobytes())


def read(path):
    data = Path(path).read_bytes()
    if data[:3] != b"SP\x09":
        raise ValueError(f"{path} is not a skinned SPM")
    normal, color, tangent = (bool(data[3] >> i & 1) for i in range(3))
    pos = 28

    def take(fmt):
        nonlocal pos
        out = struct.unpack_from("<" + fmt, data, pos)
        pos += struct.calcsize("<" + fmt)
        return out if len(out) > 1 else out[0]

    def text():
        nonlocal pos
        size = take("B")
        pos += size
        return data[pos - size:pos].decode()

    textures = [(text(), text()) for _ in range(take("H"))]
    buffers = []
    for _ in range(take("H")):
        for _ in range(take("H")):
            count, indices, texture = take("IIH")
            kind = vertex_type(sum(map(bool, textures[texture])), normal,
                               color, tangent)
            v = np.frombuffer(data, kind, count, pos)
            pos += v.nbytes
            index = np.frombuffer(data, "<u2" if count > 255 else "u1",
                                  indices, pos)
            pos += index.nbytes
            buffers.append((texture, v, index.reshape(-1, 3)))
    armatures = []
    count, bind = take("BH")
    for _ in range(count):
        used, total = take("HH")
        names = [text() for _ in range(total)]
        inverse = np.frombuffer(data, "<f4", total * 10, pos).reshape(-1, 10)
        pos += inverse.nbytes
        parents = list(np.frombuffer(data, "<i2", total, pos))
        pos += 2 * total
        frames = {}
        for _ in range(take("H")):
            number = take("H")
            frames[number] = np.frombuffer(data, "<f4", total * 10,
                                           pos).reshape(-1, 10)
            pos += 40 * total
        armatures.append(dict(names=names, used=used, parents=parents,
                              inverse=inverse, frames=frames, bind=bind))
    return dict(textures=textures, buffers=buffers, armatures=armatures,
                rest=len(data) - pos)


def skin(p, j, w, armature, frame):
    """Vertex positions in a stored frame, computed the way the game does."""
    parents, frames = armature["parents"], armature["frames"]
    bind = world_matrices(frames[armature["bind"]], parents)
    pose = world_matrices(frames[frame], parents) @ np.linalg.inv(bind)
    h = np.concatenate([p, np.ones((len(p), 1))], 1)
    w = np.asarray(w, float)
    moved = np.einsum("vkab,vb->vka", pose[np.maximum(j, 0)], h)[..., :3]
    return (moved * w[..., None]).sum(1)


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("info", "selftest"):
        sys.exit(__doc__)
    for path in sys.argv[2:]:
        m = read(path)
        a = m["armatures"][0]
        print(path, [(len(v), len(i)) for _, v, i in m["buffers"]],
              m["textures"], "joints", len(a["names"]), "used", a["used"],
              "frames", min(a["frames"]), "-", max(a["frames"]),
              "bind", a["bind"], "unread bytes", m["rest"])
        if sys.argv[1] == "info":
            continue
        inverse = np.array([compose(i) for i in a["inverse"]])
        first = min(a["frames"])
        for frame in (a["bind"], first):
            if frame in a["frames"]:
                pose = world_matrices(a["frames"][frame], a["parents"])
                print("  frame", frame, "x stored inverse, distance from "
                      "identity:", abs(pose @ inverse - np.eye(4)).max())
        if (len(m["armatures"]) > 1 or a["bind"] not in a["frames"]
                or any("uv" not in v.dtype.names for _, v, _ in m["buffers"])):
            print("  skipped: several armatures, no key at the bind frame, or "
                  "a part without texture")
            continue
        buffers = []
        for t, v, i in m["buffers"]:
            w = np.asarray(v["w"], float)
            j = np.where(w > 0, v["j"], 0)
            w[w.sum(1) == 0] = (1, 0, 0, 0)
            buffers.append((t, dict(p=v["p"], n=np.tile([0., 1, 0], (len(v), 1)),
                                    uv=v["uv"], j=j,
                                    w=w / w.sum(1, keepdims=True)), i))
        with tempfile.TemporaryDirectory() as folder:
            copy = Path(folder) / "copy.spm"
            write(copy, buffers, [t[0] for t in m["textures"]], a)
            c = read(copy)
        last = max(a["frames"])
        error = max(abs(skin(b1["p"], b1["j"], b1["w"], c["armatures"][0], last)
                        - skin(b0[1]["p"], b0[1]["j"], b0[1]["w"], a, last)).max()
                    for (_, b1, _), b0 in zip(c["buffers"], buffers))
        print("  round trip: unread bytes", c["rest"], "largest error in frame",
              last, "=", error)


if __name__ == "__main__":
    main()
