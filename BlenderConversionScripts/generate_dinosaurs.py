"""Models the dinosaurs that the impact of an asteroid throws into the air (needs numpy).

  python BlenderConversionScripts/generate_dinosaurs.py [FOLDER]

Each one is made of rounded cones that melt into each other, as a distance function. Its surface is
found on an even grid ("surface nets"), and the normals and colours come from the same function.
They look along +z and are about two metres long. Their centre is the origin, as they tumble.
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import trackkit as tk

TEXTURE = "dinosaur.png"
LEFT_RIGHT = (-1, 1)


def cone(p, a, b, ra, rb):
    """Distance to a line from a to b whose radius goes from ra to rb."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    t = np.clip(((p - a) @ (b - a)) / max((b - a) @ (b - a), 1e-9), 0, 1)
    return np.linalg.norm(p - a - t[:, None] * (b - a), axis=1) - (ra + (rb - ra) * t)


def chain(points):
    """Cones through points (x, y, z, radius)."""
    return [(q[:3], r[:3], q[3], r[3]) for q, r in zip(points, points[1:])]


def both(points):
    """The same on the left and right."""
    return [c for s in LEFT_RIGHT for c in chain([(s * x, y, z, r) for x, y, z, r in points])]


def distance(p, cones, melt):
    d = np.full(len(p), 10.0)
    for c in cones:
        e = cone(p, *c)
        h = np.maximum(melt - np.abs(d - e), 0) / melt
        d = np.minimum(d, e) - h * h * melt / 4
    return d


def surface(f, low, high, step):
    """Corners and triangles where f is 0."""
    n = np.ceil((np.asarray(high) - low) / step).astype(int) + 1
    axes = [low[k] + step * np.arange(n[k]) for k in range(3)]
    grid = np.stack(np.meshgrid(*axes, indexing="ij"), -1)
    v = f(grid.reshape(-1, 3)).reshape(n)
    inside = v < 0
    total, count = np.zeros((*(n - 1), 3)), np.zeros(n - 1)
    corner = lambda o: tuple(slice(o[k], n[k] - 1 + o[k]) for k in range(3))
    for k in range(3):                          # the crossings on the 12 edges of each cell
        for i in (0, 1):
            for j in (0, 1):
                o = [0, 0, 0]
                o[(k + 1) % 3], o[(k + 2) % 3] = i, j
                e = list(o)
                e[k] = 1
                a, b = v[corner(o)], v[corner(e)]
                cut = (a < 0) != (b < 0)
                t = np.where(cut, a / np.where(cut, a - b, 1.0), 0.0)
                x = grid[corner(o)].copy()
                x[..., k] += t * step
                total += x * cut[..., None]
                count += cut
    used = count > 0
    index = np.full(n - 1, -1)
    index[used] = np.arange(used.sum())
    points, faces = total[used] / count[used][:, None], []
    for k in range(3):                          # a square for each edge of the grid that is cut
        a = np.moveaxis(inside, k, 0)
        q = np.moveaxis(index, k, 0)
        if k == 1:                              # keeps the three axes in a cyclic order
            a, q = a.swapaxes(1, 2), q.swapaxes(1, 2)
        for first in (True, False):
            i, j, l = np.nonzero((a[:-1] != a[1:]) & (a[:-1] == first))
            s = (q[i, j - 1, l - 1], q[i, j, l - 1], q[i, j, l], q[i, j - 1, l])
            s = s if first else s[::-1]
            faces += [np.stack([s[0], s[1], s[2]], 1), np.stack([s[0], s[2], s[3]], 1)]
    return points, np.concatenate(faces)


def model(cones, melt, extra, colours, eyes, step):
    """extra: cones that don't melt in, e.g. horns and teeth, and their colour."""
    back, belly, spots = (np.asarray(c, float) for c in colours)
    f = lambda p: distance(p, cones, melt)
    ends = np.array([np.r_[c[k], c[2 + k]] for c in cones for k in (0, 1)], float)
    low = (ends[:, :3] - ends[:, 3:]).min(0) - 2 * step
    high = (ends[:, :3] + ends[:, 3:]).max(0) + 2 * step
    p, tri = surface(f, low + step * 0.37, high, step)
    h = 1e-3
    n = tk.unit(np.stack([f(p + h * e) - f(p - h * e) for e in np.eye(3)], 1))
    wave = np.sin(p[:, 2] * 11 + np.sin(p[:, 1] * 9) * 1.2)     # dark bands across the back
    band = np.clip(wave * 3 - 1.2, 0, 1) * np.clip(n[:, 1] * 2 + 0.6, 0, 1)
    low_side = np.clip(-n[:, 1] * 1.8 - 0.25, 0, 1)
    c = back + (spots - back) * band[:, None]
    c = c + (belly - c) * low_side[:, None]
    # The right way round: outwards along the normals
    way = np.cross(p[tri[:, 1]] - p[tri[:, 0]], p[tri[:, 2]] - p[tri[:, 0]])
    flip = np.einsum("ij,ij->i", way, n[tri].sum(1)) < 0
    tri[flip] = tri[flip][:, ::-1]
    m = tk.Mesh(TEXTURE)
    m.add(p, n, np.full((len(p), 2), 0.5), tri, c)
    for group, colour in extra:
        for a, b, ra, rb in group:
            a, b = np.asarray(a, float), np.asarray(b, float)
            part = tk.cylinder(ra, np.linalg.norm(b - a), TEXTURE, 5, rb)
            side = (1, 0, 0) if abs(tk.unit(b - a)[1]) > 0.9 else (0, 1, 0)
            z = tk.unit(np.cross(tk.unit(b - a), side))
            m.add(*coloured(part.moved(tk.matrix(a, z, tk.unit(b - a))), colour))
    for x, y, z, r in eyes:
        for s in LEFT_RIGHT:
            for k, (size, colour) in enumerate((((r, (1, 1, 1)), (r * 0.62, (0.03, 0.03, 0.03))))):
                ball = tk.sphere(size, TEXTURE, 8, 5)
                at = (s * (x + k * r * 0.5), y + k * r * 0.1, z + k * r * 0.32)
                m.add(*coloured(ball.moved(tk.matrix(at)), colour))
    return m


def coloured(mesh, colour):
    p, n, uv, tri, _ = mesh.data
    return p, n, np.full_like(uv, 0.5), tri, np.tile(np.asarray(colour, float), (len(p), 1))


def tyrannosaurus():
    cones = chain([(0, 0.12, -1.25, 0.03), (0, 0.05, -0.85, 0.09), (0, 0.02, -0.4, 0.2),
                   (0, 0.05, 0.0, 0.29), (0, 0.25, 0.3, 0.24), (0, 0.5, 0.48, 0.17)]) + \
        chain([(0, 0.62, 0.52, 0.21), (0, 0.6, 0.92, 0.13)]) + \
        chain([(0, 0.47, 0.5, 0.13), (0, 0.38, 0.84, 0.075)]) + \
        both([(0.2, -0.02, -0.08, 0.19), (0.26, -0.3, 0.1, 0.11), (0.26, -0.52, -0.06, 0.065),
              (0.26, -0.68, 0.0, 0.07), (0.27, -0.7, 0.18, 0.05)]) + \
        both([(0.18, 0.2, 0.4, 0.06), (0.24, 0.1, 0.52, 0.04), (0.22, 0.14, 0.62, 0.035)])
    teeth = [((s * 0.085, 0.53, z), (s * 0.085, 0.44, z), 0.025, 0.002)
             for s in LEFT_RIGHT for z in (0.72, 0.8, 0.88, 0.95)]
    return model(cones, 0.09, [(teeth, (1, 1, 0.92))],
                 ((0.36, 0.62, 0.16), (0.93, 0.86, 0.5), (0.14, 0.34, 0.1)),
                 [(0.15, 0.74, 0.62, 0.065)], 0.062)


def triceratops():
    cones = chain([(0, -0.02, -1.0, 0.03), (0, 0.0, -0.7, 0.12), (0, 0.06, -0.3, 0.33),
                   (0, 0.06, 0.15, 0.33), (0, 0.06, 0.42, 0.22)]) + \
        chain([(0, 0.1, 0.62, 0.21), (0, -0.04, 0.98, 0.09)]) + \
        both([(0.0, 0.42, 0.44, 0.09), (0.26, 0.36, 0.42, 0.08), (0.36, 0.12, 0.44, 0.07)]) + \
        both([(0.0, 0.26, 0.47, 0.09), (0.22, 0.2, 0.47, 0.09)]) + \
        both([(0.22, -0.1, 0.22, 0.13), (0.25, -0.48, 0.24, 0.1)]) + \
        both([(0.22, -0.1, -0.35, 0.16), (0.25, -0.48, -0.36, 0.11)])
    horns = [((s * 0.12, 0.24, 0.66), (s * 0.19, 0.5, 1.02), 0.055, 0.004) for s in LEFT_RIGHT] + \
        [((0, 0.08, 0.9), (0, 0.27, 1.0), 0.05, 0.004)]
    return model(cones, 0.09, [(horns, (1, 0.96, 0.82))],
                 ((0.86, 0.45, 0.14), (0.98, 0.85, 0.56), (0.55, 0.2, 0.08)),
                 [(0.17, 0.15, 0.74, 0.055)], 0.066)


def sauropod():
    cones = chain([(0, -0.05, -1.35, 0.025), (0, -0.1, -0.95, 0.07), (0, 0.0, -0.5, 0.2),
                   (0, 0.02, -0.15, 0.32), (0, 0.04, 0.2, 0.27), (0, 0.22, 0.46, 0.15),
                   (0, 0.58, 0.66, 0.095), (0, 0.88, 0.8, 0.085)]) + \
        chain([(0, 0.95, 0.84, 0.13), (0, 0.9, 1.05, 0.085)]) + \
        both([(0.2, -0.1, 0.2, 0.13), (0.22, -0.52, 0.22, 0.1)]) + \
        both([(0.2, -0.1, -0.32, 0.15), (0.22, -0.52, -0.32, 0.11)])
    return model(cones, 0.1, [],
                 ((0.25, 0.5, 0.82), (0.82, 0.9, 0.95), (0.13, 0.25, 0.55)),
                 [(0.1, 1.0, 0.91, 0.05)], 0.066)


MODELS = {"dinosaur-tyrannosaurus.spm": tyrannosaurus, "dinosaur-triceratops.spm": triceratops,
          "dinosaur-sauropod.spm": sauropod}


def main():
    folder = Path(sys.argv[1] if len(sys.argv) > 1 else
                  Path(__file__).resolve().parent.parent / "stk-assets/models")
    tk.write_picture(folder / TEXTURE, tk.solid((1.0, 1.0, 1.0)))
    for name, make in MODELS.items():
        mesh = make()
        tk.write_spm(folder / name, mesh)
        print(f"{name}: {mesh.triangles} triangles, size {np.ptp(mesh.data[0], 0).round(2)}")


if __name__ == "__main__":
    main()
