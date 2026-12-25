"""Give an exported kart a bone "Hair" that the game moves in the wind.

    python add_hair.py newton einstein maxwell feynman [--out FOLDER]

Changes kart-sources/<kart>/export/<kart>.spm: part of the head's weight goes to
a new child of the bone "Head". Nothing moves until the game turns the bone, so
the size and all stored frames stay as they are. Running it twice is harmless.
Coordinates are the game's (+y up, +z forward), relative to the head joint.
"""

import os
import sys

import numpy as np

import skinned_spm

SOURCES = os.path.join(os.path.dirname(os.path.dirname(
    os.path.abspath(__file__))), "kart-sources")


def ramp(x, start, end):
    t = np.clip((x - start) / (end - start), 0, 1)
    return t * t * (3 - 2 * t)


def newton(x, y, z, light, colour):         # the curls of the wig
    loose = np.maximum(ramp(-z, -0.05, 0.03), ramp(abs(x), 0.045, 0.075))
    return ramp(-y, -0.10, 0.02) * loose * (light > 0.24) * (colour > 0.12)


def einstein(x, y, z, light, colour):       # everything that is grey
    return (0.25 + 0.75 * np.maximum(ramp(-z, -0.04, 0.05),
                                     ramp(abs(x), 0.05, 0.08))) * (
        (light > 0.42) & (colour < 0.24)) * ramp(-z, -0.09, -0.04)


def maxwell(x, y, z, light, colour):        # the beard
    return ramp(-y, -0.035, 0.05) * ramp(z, 0.06, 0.085) * (colour < 0.30)


def feynman(x, y, z, light, colour):
    return 0.8 * ramp(-z, -0.06, 0.05) * ramp(y, 0.03, 0.08) * (light < 0.42)


# Joint, and which vertices follow it how much
KARTS = {"newton": ((0, 0.11, 0.02), newton),
         "einstein": ((0, 0.085, 0.07), einstein),
         "maxwell": ((0, 0.04, 0.085), maxwell),
         "feynman": ((0, 0.12, 0.06), feynman)}


def add_hair(name, out=None):
    from PIL import Image
    folder = os.path.join(SOURCES, name, "export")
    path = os.path.join(folder, name + ".spm")
    m = skinned_spm.read(path)
    a = m["armatures"][0]
    names, parents = list(a["names"]), list(a["parents"])
    if "Hair" in names:
        print(name, "has the bone already")
        return
    head = names.index("Head")
    joint, chosen = KARTS[name]
    # Bones have the axes of the T-pose; make sure of it
    world = skinned_spm.world_matrices(a["frames"][a["bind"]], parents)[head]
    if world[1, 1] < 0.9:
        sys.exit(f"{name}: the head bone is not upright, build the kart again")
    image = np.asarray(Image.open(os.path.join(folder, name + ".png"))
                       .convert("RGB"), float) / 255
    size = np.array(image.shape[1::-1])

    names.append("Hair")
    parents.append(head)
    local = np.array([*joint, 0, 0, 0, 1, 1, 1, 1], float)
    local[3:7] = skinned_spm.decompose(np.eye(4))[3:7]
    frames = {n: np.vstack([f, local]) for n, f in a["frames"].items()}
    buffers = []
    for texture, v, t in m["buffers"]:
        w = np.asarray(v["w"], float)
        j = np.where(w > 0, v["j"], 0).astype(int)
        w[w.sum(1) == 0] = (1, 0, 0, 0)
        w /= w.sum(1, keepdims=True)
        p = (np.asarray(v["p"], float) - world[:3, 3]) @ world[:3, :3]
        uv = np.asarray(v["uv"], float)
        c = image[tuple((np.mod(uv, 1) * size).astype(int).T[::-1])]
        light = c.max(1)
        colour = (light - c.min(1)) / np.maximum(light, 1e-6)
        share = chosen(*p.T, light, colour)
        # Vertices at the same place move together
        _, same = np.unique(np.round(v["p"], 5), axis=0, return_inverse=True)
        same = same.reshape(-1)
        share = (np.bincount(same, share) / np.bincount(same))[same]
        # and neighbours alike
        for _ in range(3):
            total, count = np.zeros(same.max() + 1), np.zeros(same.max() + 1)
            for i, k in ((0, 1), (1, 2), (2, 0), (1, 0), (2, 1), (0, 2)):
                np.add.at(total, same[t[:, i]], share[t[:, k]])
                np.add.at(count, same[t[:, i]], 1)
            near = (total / np.maximum(count, 1))[same]
            share = np.where(share > 0, (share + near) / 2, share)
        of_head = (w * (j == head)).sum(1)
        moved = np.where(of_head > 0.6, share * of_head, 0)
        # Room for one more joint: the smallest weight goes
        full = np.zeros((len(w), 5))
        full[:, :4] = np.where(j == head, w * (1 - (moved / np.maximum(
            of_head, 1e-6)))[:, None], w)
        full[:, 4] = moved
        joints = np.hstack([j, np.full((len(j), 1), len(names) - 1)])
        order = np.argsort(-full, axis=1)[:, :4]
        w = np.take_along_axis(full, order, 1)
        w /= w.sum(1, keepdims=True)
        n = np.asarray(v["n"], np.int64)
        n = np.stack([(n >> (10 * i)) & 1023 for i in range(3)], 1)
        n = np.where(n > 511, n - 1024, n) / 511.0
        buffers.append((texture, dict(p=v["p"], n=n, uv=uv, w=w,
                                      j=np.take_along_axis(joints, order, 1)),
                        t))
        print(name, "vertices that follow the hair:", int((moved > 0.02).sum()),
              "most", moved.max().round(2))
    skinned_spm.write(os.path.join(out, name + ".spm") if out else path,
                      buffers, [t[0] for t in m["textures"]],
                      dict(names=names, parents=parents, bind=a["bind"],
                           frames=frames))


if __name__ == "__main__":
    arguments = sys.argv[1:]
    target = None
    if "--out" in arguments:
        i = arguments.index("--out")
        target = arguments[i + 1]
        del arguments[i:i + 2]
    for kart in arguments:
        add_hair(kart, target)
