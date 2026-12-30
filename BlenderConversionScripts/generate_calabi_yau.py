"""Computes the Calabi-Yau models and colours of the compactification item, exactly from their equation.

  python BlenderConversionScripts/generate_calabi_yau.py [FOLDER]

The Calabi-Yau space of string theory is the quintic z1^5 + z2^5 + z3^5 + z4^5 + z5^5 = 0 with six
real dimensions. The usual picture of it (A. J. Hanson, Notices of the AMS 41, 1994) is the surface
z1^5 + z2^5 = 1 cut out of it, put from four into three dimensions as
(Re z1, Re z2, (Im z1 + Im z2) / sqrt 2). It has 5 x 5 patches:

  z1 = exp(2 pi i k1 / 5) cos(s)^(2/5),  z2 = exp(2 pi i k2 / 5) sin(s)^(2/5),  s = x + i y

An even grid in x and y wastes most of its triangles, because five patches meet in a point where
z1 or z2 is 0. Around such a point, that number is itself a smooth coordinate. So each patch is
cut in half at x = pi/4, and each half is a slice of a flat disc in z1 or z2, with straight lines
from its centre. All corners and normals are exact. The colours are the phases of z1 and z2.
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import trackkit as tk

N = 5
REACH = 1.0             # largest |y|: how much of the endless surface is shown
RADIUS, HEIGHT = 1.1714, 0.8653     # of the pickup shape in data/items.xml
MODELS = {"calabi-yau.spm": (5, 3, 6), "calabi-yau-low.spm": (3, 2, 3)}


def half_patch(rings, side, top):
    """The half around z2 = 0: local z1, z2 and dz2/dz1 of its corners, and triangles.
    side: steps along the cut x = pi/4 for y > 0, top: steps along y = 1."""
    y = np.linspace(0, REACH, side + 1)
    x = np.linspace(np.pi / 4, 0, top + 1)[1:]
    # The edge from (0, -1) over (pi/4, 0) to (0, 1)
    up = np.concatenate([np.pi / 4 + 1j * y, x + 1j * REACH])
    edge = np.concatenate([np.conj(up[:0:-1]), up])
    rim = np.sin(edge) ** (2 / N)
    t = np.linspace(0, 1, rings + 1)[1:, None]
    n = len(edge)
    # A centre of its own for each slice, because the phase there depends on the direction
    middle = np.angle(rim[1:]) / 2 + np.angle(rim[:-1]) / 2
    z2 = np.concatenate([np.zeros(n - 1, complex), (t * rim).ravel()])
    phase2 = np.concatenate([middle, np.tile(np.angle(rim), rings)])
    z1 = (1 - z2 ** N) ** (1 / N)       # the main root is right for the whole half
    first = lambda r, i: n - 1 + (r - 1) * n + i
    tri = [(i, first(1, i), first(1, i + 1)) for i in range(n - 1)]
    for r in range(1, rings):
        for i in range(n - 1):
            a, b, c, d = first(r, i), first(r + 1, i), first(r + 1, i + 1), first(r, i + 1)
            # The shorter diagonal
            if abs(z2[a] - z2[c]) <= abs(z2[b] - z2[d]):
                tri += [(a, b, c), (a, c, d)]
            else:
                tri += [(a, b, d), (b, c, d)]
    return z1, z2, phase2, np.array(tri)


def flat(z1, z2):
    return np.stack([z1.real, z2.real, (z1.imag + z2.imag) / np.sqrt(2)], -1)


def surface(rings, side, top):
    """Positions, normals, picture coordinates and triangles, with one side."""
    a, b, phase, tri = half_patch(rings, side, top)
    # Tangents: db is free, and a^4 da + b^4 db = 0
    da, db = -(b / a) ** (N - 1), np.ones(len(a))
    parts = []
    for swap in (False, True):
        for k1 in range(N):
            for k2 in range(N):
                r1, r2 = np.exp(2j * np.pi * k1 / N), np.exp(2j * np.pi * k2 / N)
                pa, pb = np.angle(a) / 2 / np.pi, phase / 2 / np.pi
                if swap:
                    p = flat(r1 * b, r2 * a)
                    e = [flat(r1 * db * d, r2 * da * d) for d in (1, 1j)]
                    uv = np.stack([pb + k1 / N, -(pa + k2 / N)], -1)
                else:
                    p = flat(r1 * a, r2 * b)
                    e = [flat(r1 * da * d, r2 * db * d) for d in (1, 1j)]
                    uv = np.stack([pa + k1 / N, -(pb + k2 / N)], -1)
                n = tk.unit(np.cross(*e))
                parts.append((p, n, uv))
    p, n, uv = (np.concatenate(x) for x in zip(*parts))
    tri = np.concatenate([tri + k * len(a) for k in range(len(parts))])
    face = np.cross(p[tri[:, 1]] - p[tri[:, 0]], p[tri[:, 2]] - p[tri[:, 0]])
    wrong = (face * n[tri].sum(1)).sum(1) < 0
    tri[wrong] = tri[wrong][:, ::-1]
    return p, n, uv, tri


def fit():
    """Middle and scale, so that the model fills the pickup shape."""
    p = surface(24, 24, 12)[0]
    middle = (p.min(0) + p.max(0)) / 2
    p = p - middle
    return middle, min(RADIUS / np.hypot(p[:, 0], p[:, 2]).max(), HEIGHT / np.abs(p[:, 1]).max())


def model(rings, side, top):
    middle, scale = fit()
    p, n, uv, tri = surface(rings, side, top)
    # The surface is open, so it is seen from both sides
    return tk.Mesh("calabi-yau.png").add((p - middle) * scale, n, uv, tri).two_sided()


def colours(size=512):
    """The hue is the sum of the picture coordinates, which are the phases of z1 and -z2. Brightness
    and saturation wave with one phase each, so that the patches can be told apart."""
    u, v = np.meshgrid(np.arange(size) / size, np.arange(size) / size)
    value = 0.8 + 0.2 * np.cos(2 * np.pi * 4 * u)
    saturation = 0.7 - 0.3 * np.sin(2 * np.pi * 3 * v)
    pure = np.clip(np.abs((u + v)[..., None] * 6 % 6 + [-3, -2, -4]) * [1, -1, -1] + [-1, 2, 2], 0, 1)
    return value[..., None] * (1 - saturation[..., None] * (1 - pure))


def main():
    folder = Path(sys.argv[1] if len(sys.argv) > 1 else
                  Path(__file__).resolve().parent.parent / "stk-assets/models")
    tk.write_picture(folder / "calabi-yau.png", colours())
    for name, detail in MODELS.items():
        mesh = model(*detail)
        tk.write_spm(folder / name, mesh)
        p = mesh.data[0]
        print(f"{name}: {mesh.triangles} triangles, {len(p)} corners, size {np.ptp(p, 0).round(3)}")


if __name__ == "__main__":
    main()
