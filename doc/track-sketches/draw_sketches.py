"""Draws the layout sketches of the three proposed tracks, to scale (metres).

  python doc/track-sketches/draw_sketches.py

Prints the length, the tightest corner and the steepest slope of each, so that the shapes can go into a generator.
"""
import json
import os
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Polygon, Circle, Rectangle

HERE = os.path.dirname(os.path.abspath(__file__))
W = 11.0                                   # road width, like Lighthouse and Mobius Trip
BG, ROAD, EDGE, TXT, DIM = "#0e1626", "#5b6b86", "#dfe8f7", "#f2f5fb", "#93a3bd"
CYAN, GOLD, PINK, GREEN = "#4fd8e8", "#ffc857", "#ff6f91", "#7be495"
plt.rcParams.update({"font.family": "Segoe UI", "text.color": TXT})


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def resample(p, step=1.0, closed=True):
    q = np.vstack([p, p[:1]]) if closed else p
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
    n = int(round(s[-1] / step))
    u = np.linspace(0, s[-1], n + (not closed), endpoint=not closed)
    return np.c_[np.interp(u, s, q[:, 0]), np.interp(u, s, q[:, 1])]


def spline(ctrl):
    """Closed cubic spline through the control points, by chord length."""
    from scipy.interpolate import CubicSpline
    c = np.array(ctrl, float); c = np.vstack([c, c[:1]])
    s = np.r_[0, np.cumsum(np.sqrt(np.linalg.norm(np.diff(c, axis=0), axis=1)))]
    return resample(CubicSpline(s, c, bc_type="periodic")(np.linspace(0, s[-1], 6000)[:-1]))


def normals(p, closed=True):
    d = np.roll(p, -1, 0) - np.roll(p, 1, 0) if closed else np.gradient(p, axis=0)
    d = d / np.linalg.norm(d, axis=1)[:, None]
    return np.c_[-d[:, 1], d[:, 0]], d


def radius(p, k=6):
    a, b, c = np.roll(p, k, 0), p, np.roll(p, -k, 0)
    area = np.abs((b - a)[:, 0] * (c - a)[:, 1] - (b - a)[:, 1] * (c - a)[:, 0]) / 2
    ln = lambda u, v: np.linalg.norm(u - v, axis=1)
    return ln(a, b) * ln(b, c) * ln(a, c) / np.maximum(4 * area, 1e-6)


def stats(name, p, h):
    r = radius(p); g = np.abs(np.roll(h, -5) - np.roll(h, 5)) / 10
    # places where the road comes close to itself, to find crossings that aren't planned
    n = len(p); close = set()
    for i in range(0, n, 3):
        d = np.linalg.norm(p - p[i], axis=1); j = np.arange(n)
        far = np.minimum(np.abs(j - i), n - np.abs(j - i)) > 45
        for k in j[far & (d < W + 2)]:
            close.add((int(p[i][0] // 25 * 25), int(p[i][1] // 25 * 25), round(abs(h[i] - h[k]))))
    print(f"{name}: length {n} m, tightest radius {r.min():.0f} m at {p[r.argmin()].round()}, "
          f"max slope {100 * g.max():.0f} %, close to itself (x, y, height between): {sorted(close)[:8]}")
    return n, r.min(), 100 * g.max()


def road(ax, p, w=W, closed=True, z=3, color=ROAD):
    n, _ = normals(p, closed); w = np.broadcast_to(w, len(p))[:, None] / 2
    a, b = p + n * w, p - n * w
    if closed:
        a, b = np.vstack([a, a[:1]]), np.vstack([b, b[:1]])
    ax.add_patch(Polygon(np.vstack([a, b[::-1]]), closed=True, fc=color, ec="none", zorder=z))
    for e in (a, b):
        ax.plot(*e.T, color=EDGE, lw=1.1, zorder=z + .1)


def arrows(ax, p, at):
    _, d = normals(p)
    for i in at:
        ax.annotate("", p[i] + d[i] * 7, p[i] - d[i] * 7, zorder=9,
                    arrowprops=dict(arrowstyle="-|>", color=GOLD, lw=1.8, mutation_scale=15))


def start(ax, p, i, off, text="Start / finish"):
    n, d = normals(p)
    for k in range(6):
        for m in range(2):
            c = p[i] + n[i] * (k - 2.5) * W / 6 + d[i] * (m - .5) * 2
            ax.add_patch(Rectangle(c - 1, 2, 2, fc="white" if (k + m) % 2 else "black", zorder=8))
    label(ax, p[i], off, text, "white")


def label(ax, xy, off, text, color=TXT):
    ax.annotate(text, xy, np.add(xy, off), color=color, fontsize=12.5, ha="center", va="center", zorder=20,
                arrowprops=dict(arrowstyle="-", color=color, lw=1, alpha=.7, shrinkA=2, shrinkB=2),
                bbox=dict(fc=BG, ec="none", alpha=.85, pad=2.5))


def sheet(title, sub, xlim, ylim):
    fig = plt.figure(figsize=(16, 10), facecolor=BG)
    ax = fig.add_axes([.02, .23, .96, .66]); ax.set_facecolor(BG); ax.axis("off"); ax.set_aspect("equal")
    ax.set_xlim(*xlim); ax.set_ylim(*ylim)
    fig.text(.035, .945, title, fontsize=27, weight="bold"); fig.text(.035, .908, sub, fontsize=14.5, color=DIM)
    x, y = xlim[0] + 12, ylim[0] + 8
    ax.plot([x, x + 50], [y, y], color=TXT, lw=3); ax.text(x + 25, y + 4, "50 m", ha="center", fontsize=12)
    return fig, ax


def profile(fig, h, marks, st):
    ax = fig.add_axes([.06, .075, .66, .115]); ax.set_facecolor(BG); s = np.arange(len(h))
    lo = h.min() - 3
    ax.fill_between(s, lo, h, color=CYAN, alpha=.25); ax.plot(s, h, color=CYAN, lw=2)
    ax.set_xlim(0, len(h)); ax.set_ylim(lo, h.max() + 7)
    for i, t in marks:
        ax.plot([i, i], [lo, h.max() + 2], color=GOLD, lw=1); ax.text(i, h.max() + 2.5, t, color=GOLD, fontsize=11, ha="center")
    ax.tick_params(colors=DIM, labelsize=10.5); [v.set_color("#33425c") for v in ax.spines.values()]
    ax.set_xlabel("distance from the start (m)", color=DIM, fontsize=11); ax.set_ylabel("height (m)", color=DIM, fontsize=11)
    fig.text(.76, .165, f"{st[0]} m lap, {W:.0f} m wide", fontsize=14.5, weight="bold")
    fig.text(.76, .13, f"Tightest corner: {st[1]:.0f} m radius", fontsize=13, color=DIM)
    fig.text(.76, .098, f"Steepest slope: {st[2]:.0f} %", fontsize=13, color=DIM)


def near(p, x, y):
    return int(np.linalg.norm(p - (x, y), axis=1).argmin())


def turtle(moves, step=.5):
    """A path of straights and arcs. moves: ("to", x, y), or ("arc", cx, cy, degrees), clockwise if negative."""
    p = [np.array(moves[0], float)]
    for m in moves[1:]:
        if m[0] == "to":
            q = np.array(m[1:], float); k = max(2, int(np.linalg.norm(q - p[-1]) / step))
            p += list(p[-1] + (q - p[-1]) * np.linspace(0, 1, k + 1)[1:, None])
        elif m[0] == "arc":
            c = np.array(m[1:3], float); v = p[-1] - c; r = np.linalg.norm(v); a0 = np.arctan2(v[1], v[0])
            a = a0 + np.radians(m[3]) * np.linspace(0, 1, max(2, int(abs(np.radians(m[3])) * r / step)) + 1)[1:]
            p += list(c + r * np.c_[np.cos(a), np.sin(a)])
        else:
            p += list(np.array(m[1], float))
    return np.array(p)


def soften(p, sigma):
    """Rounds the changes of curvature, so that corners begin gradually."""
    from scipy.ndimage import gaussian_filter1d
    return resample(gaussian_filter1d(resample(p), sigma, axis=0, mode="wrap"))


def heights(n, marks, sigma=9):
    from scipy.interpolate import PchipInterpolator
    from scipy.ndimage import gaussian_filter1d
    m = sorted((i % n, h) for i, h in marks); m = [(m[-1][0] - n, m[-1][1])] + m + [(m[0][0] + n, m[0][1])]
    return gaussian_filter1d(PchipInterpolator(*zip(*m))(np.arange(n)), sigma, mode="wrap")


def box(ax, p, i, length, width, color, alpha=.3, z=6):
    nn, d = normals(p)
    q = np.array([p[i] + d[i] * a * length / 2 + nn[i] * b * width / 2 for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
    ax.add_patch(Polygon(q, fc=color, ec="none", alpha=alpha, zorder=z)); ax.add_patch(Polygon(q, fc="none", ec=color, lw=2, zorder=z + 1))


def kollider():
    # The real tunnels, 1 : 32.6. The PS and its booster are enlarged, and the SPS is moved in by 17 m, so that roads fit.
    d = json.load(open(HERE + "/cern_osm.json")); lhc = np.array(d["lhc"]); K = 130 / 4243
    c = (lhc.max(0) + lhc.min(0)) / 2; lhc = (lhc - c) * K
    P = {int(k): (np.array(v) - c) * K for k, v in d["points"].items()}
    ang = np.arctan2(lhc[:, 1], lhc[:, 0]); at = lambda q: np.arctan2(q[1], q[0])
    turn = (at(P[2]) - ang) % (2 * np.pi)                 # clockwise from point 2, as beam 1
    end = (at(P[1]) - at(P[2])) % (2 * np.pi)
    ring = lhc[np.argsort(turn)]; ring = ring[np.sort(turn) < 2 * np.pi - end + .02]
    sps = (np.array(d["sps"]) - c) * K; sc = (sps.max(0) + sps.min(0)) / 2 + (0, 17); R = 34.0
    x1, y1 = P[1]; e = ring[-1]
    path = turtle([(60, -225), ("to", -20, -225), ("arc", -20, -243, 270), ("to", -2, -205), ("arc", -22, -205, 90),
                   ("to", -90, -185), ("arc", -90, -209, 270), ("to", -66, -160), ("to", sc[0] - R, sc[1] - 28),
                   ("to", sc[0] - R, sc[1]), ("arc", sc[0], sc[1], -270), ("to", sc[0] - 45, sc[1] - R + 1), ("pts", ring[1:]),
                   ("to", e[0] - 4, e[1]), ("arc", e[0] - 4, e[1] - 20, 180), ("to", 66, e[1] - 41),
                   ("arc", 66, (e[1] - 41 - 225) / 2, -180)])
    p = soften(path, 6); p = np.roll(p, -near(p, 35, -225), 0); n = len(p)
    f = lambda x, y, lo=0, hi=n: lo + int(np.linalg.norm(p[lo:hi] - (x, y), axis=1).argmin())
    psb0, psb1 = f(-2, -225, 0, 60), f(-2, -225, 90, 190); ps0, ps1 = f(-66, -185, 180, 300), f(-66, -185, 300, 460)
    s0, s1 = f(sc[0] - R, sc[1]), f(sc[0], sc[1] - R); tt = f(-62, -112, ps1, s0); ti = f(p[tt][0], p[tt][1], s1 - 20, s1 + 70)
    I = {k: f(*q, s1 + 40) for k, q in P.items()}
    h = heights(n, [(0, 18), (psb0, 18), (psb1, 12), (ps0, 12), (ps1, 6), (tt + 12, 6), (s1 - 25, 0), (I[2], 0), (I[3], 2), (I[4], 5),
                    (I[5], 3), (I[6], 4), (I[7], 1), (I[8], 0), (I[1], 0), (n - 35, 18)])
    st = stats("Karticle Kollider", p, h)
    print("  height between roads:", [round(h[a] - h[b], 1) for a, b in ((psb0, psb1), (ps0, ps1), (tt, ti))])
    fig, ax = sheet("1. Karticle Kollider", "One lap is the life of a proton: linear accelerator, Booster, PS, SPS, then round the LHC. "
                    "Main ring and SPS from the real tunnel map.", (-250, 330), (-272, 140))
    nn, _ = normals(p); road(ax, p)
    for a, b in ((psb0, "x"), (ps0, "x"), (tt, "x")):
        road(ax, p[a - 13:a + 14], closed=False, z=5)
    M = np.arange(I[2] + 6, I[1] - 4)                      # blue dipole magnets beside the arcs of the main ring
    for i in M[::9]:
        if min(abs(i - I[k]) for k in I) > 17:
            box(ax, p + nn * (W / 2 + 4), i, 7, 3.6, "#4c8dff", .8, 4)
    for k, name, off in ((1, "ATLAS\n(point 1)", (46, 17)), (2, "ALICE (2)", (-34, 0)), (5, "CMS (5)", (0, -24)), (8, "LHCb (8)", (38, -8))):
        box(ax, p, I[k], 24, 30, PINK); label(ax, p[I[k]], off, name, PINK)
    for k, name, off in ((3, "Point 3: collimators,\nthe road narrows", (-58, 8)), (7, "Point 7: collimators,\nthe road narrows", (60, 4))):
        for side in (-1, 1):
            box(ax, p + nn * side * (W / 2 - 1), I[k], 14, 3.5, GOLD, .9, 7)
        label(ax, p[I[k]], off, name, GOLD)
    for j in range(-12, 13, 6):
        i = I[4] + j; ax.plot(*np.c_[p[i] - nn[i] * 4, p[i] + nn[i] * 4], color=GREEN, lw=3.5, zorder=7)
    label(ax, p[I[4]], (-58, 10), "Point 4: radio cavities,\na long boost", GREEN)
    v = normals(p)[1][I[6]]; dump = np.array([p[I[6]], p[I[6]] + v * 34 + nn[I[6]] * 16])
    ax.plot(*dump.T, color="#ff9a5c", lw=5, zorder=2); label(ax, dump[1], (40, 10), "Point 6: beam dump,\nmiss the bend and you're out", "#ff9a5c")
    label(ax, p[25], (-10, -22), "LINAC", CYAN); label(ax, (-20, -261), (-52, 0), "Booster", CYAN); label(ax, (-114, -209), (-34, 0), "PS", CYAN)
    ax.text(sc[0], sc[1], "SPS", ha="center", va="center", fontsize=14, color=CYAN, zorder=9)
    label(ax, p[tt - 16], (-60, -10), "Flyover to the SPS", CYAN); label(ax, p[f(20, e[1] - 41)], (118, 6), "Ramp back to\nthe surface", CYAN)
    ax.text(12, 25, "LHC", ha="center", fontsize=30, color="#4c8dff", weight="bold", alpha=.8)
    ax.text(12, 6, "blue dipole magnets, and glowing bunches\nof the other beam coming towards you", ha="center", va="center", fontsize=12.5, color=DIM)
    arrows(ax, p, [18, psb1 + 14, (ps0 + psb1) // 2 + 12, ps1 + 16, (s0 + s1) // 2, ti + 20] + [(I[a] + I[a + 1]) // 2 for a in range(2, 8)] + [n - 95])
    start(ax, p, 0, (34, -20))
    profile(fig, h, [(psb0 + 45, "Booster"), (ps0 + 65, "PS"), ((s0 + s1) // 2, "SPS")] + [(I[k], str(k)) for k in range(2, 9)] + [(I[1], "1")], st)
    fig.text(.76, .055, "Numbers: LHC points. Tunnel map \u00a9 OpenStreetMap contributors", fontsize=10.5, color=DIM)
    fig.savefig(HERE + "/1-karticle-kollider.png", dpi=110); plt.close(fig)


def slit():
    p = spline([(10, -100), (75, -100), (150, -97), (205, -60), (212, 10), (185, 68), (125, 90), (60, 90), (0, 90), (-60, 90),
                (-125, 88), (-190, 62), (-200, 0), (-155, -32), (-100, -30), (-58, -62), (-30, -93)])
    p = np.roll(p, -near(p, 60, -100), 0); n = len(p); s = np.arange(n)
    i0, i1 = near(p, 120, 90), near(p, -120, 88)
    h = 7 * smooth(near(p, 205, -60), near(p, 185, 68), s) * (1 - smooth(near(p, -190, 62), near(p, -100, -30), s))
    st = stats("Double slit", p, h)
    fig, ax = sheet("2. Double Slit", "You take one slit and your mirrored antikart takes the other. It drives forward beside you and knocks out anybody it hits.",
                    (-250, 262), (-140, 155))
    nn, _ = normals(p)
    rest = np.r_[p[i1:], p[:i0 + 1]]; road(ax, rest, closed=False)
    sep, wall, end = 24.0, 45.0, -78.0
    x = np.linspace(p[i0][0], wall - 8, 120)
    base = lambda x: np.interp(x, p[i1:i0:-1][:, 0] if p[i1][0] < p[i0][0] else p[i0:i1][:, 0], p[i1:i0:-1][:, 1])
    fork = [np.c_[x, base(x) + sg * sep * smooth(118, wall + 12, x)] for sg in (1, -1)]
    # hall behind the slits: wide floor that narrows to the road again
    hx = np.linspace(wall - 4, p[i1][0], 200)
    half = W / 2 + (sep + 8 - W / 2) * smooth(p[i1][0] + 4, end, hx)
    hy = base(hx)
    ax.add_patch(Polygon(np.r_[np.c_[hx, hy + half], np.c_[hx, hy - half][::-1]], fc="#33415c", ec=EDGE, lw=1.1, zorder=2))
    for f in fork:
        road(ax, f, closed=False)
    # real two-slit intensity on the floor: equal waves from both slits
    X, Y = np.meshgrid(np.linspace(end, wall - 4, 500), np.linspace(-32, 32, 260)); lam = 5.2
    r1, r2 = np.hypot(X - wall, Y - sep), np.hypot(X - wall, Y + sep)
    I = np.cos(np.pi * (r1 - r2) / lam) ** 2 * (1 - smooth(end + 20, wall - 20, X))
    img = np.zeros(I.shape + (4,)); img[..., :3] = matplotlib.colors.to_rgb(GREEN); img[..., 3] = .85 * I
    ax.imshow(img, extent=(end, wall - 4, 58, 122), origin="lower", zorder=3, interpolation="bilinear")
    ax.set_xlim(-250, 262); ax.set_ylim(-140, 155); ax.set_aspect("equal")
    y0 = 90; g = W / 2 + 1                                  # the wall with two gaps
    for a, b in ((y0 + sep + g, y0 + 46), (y0 - sep + g, y0 + sep - g), (y0 - 46, y0 - sep - g)):
        ax.add_patch(Rectangle((wall - 4, a), 8, b - a, fc=PINK, ec="white", lw=1, zorder=8))
    label(ax, (wall, y0 + 44), (52, 12), "Wall with two slits", PINK)
    label(ax, (-55, y0 - 28), (-62, -26), "Bright fringes boost,\ndark fringes slow you", GREEN)
    label(ax, (100, 82), (-4, -36), "Choose a slit", GOLD)
    X = np.linspace(wall - 2, -112, 90); wob = 24 - 21 * smooth(34, -62, X) * 1.0 + 7 * np.sin((wall - X) / 15) * smooth(wall, 20, X) * smooth(-112, -70, X)
    for sg, col, txt, off in ((1, GOLD, "You", (12, 23)), (-1, "#c9a2ff", "Antikart: steers\nas your mirror image", (72, -22))):
        q = np.c_[X, base(X) + sg * wob]; ax.plot(*q.T, color=col, lw=3, ls="-" if sg > 0 else (0, (3, 1.5)), zorder=10)
        ax.annotate("", q[-1], q[-5], zorder=11, arrowprops=dict(arrowstyle="-|>", color=col, lw=3, mutation_scale=18))
        ax.add_patch(Circle(q[28], 3.4, fc=col, ec="white", zorder=12)); label(ax, q[28], off if sg > 0 else (-4, -62), txt, col)
    label(ax, (-66, base(-66)), (-46, 48), "Best boost in the middle, but\nyour own antikart is there too", "white")
    label(ax, p[near(p, -200, 0)], (34, 28), "Downhill\nesses", CYAN)
    label(ax, p[near(p, 210, -30)], (-48, 4), "Climb to the\nsource", CYAN)
    arrows(ax, p, [40, near(p, 212, 10), near(p, -165, 78), near(p, -130, -32)])
    for f in fork:
        arrows(ax, f, [55])
    start(ax, p, 0, (0, -22)); profile(fig, h, [(near(p, 45, 90), "slits"), (near(p, -60, 90), "interference hall")], st)
    fig.savefig(HERE + "/2-double-slit.png", dpi=110); plt.close(fig)


def wormhole():
    A = turtle([(-55, 42), ("pts", spline([(-55, 42), (-95, 66), (-135, 98), (-190, 104), (-222, 72), (-200, 38), (-222, 2), (-262, -12),
        (-272, -52), (-238, -78), (-200, -58), (-165, -40), (-140, -66), (-108, -84), (-78, -58), (-55, -42), (0, -42), (55, -42), (300, 0), (55, 42), (0, 42)]))])
    a0, a1 = near(A, -55, 42), near(A, -55, -42); A = A[a0:a1 + 1] if a0 < a1 else np.r_[A[a0:], A[:a1 + 1]]
    r = 17; B = [(-55, -42)]                               # the city: right angles, two levels
    pts = [(-55, -42), (210, -42), (210, 85), (145, 85), (145, 15), (262, 15), (262, -98), (112, -98), (112, 42), (-55, 42)]
    for u, v, w in zip(pts, pts[1:], pts[2:]):
        u, v, w = map(lambda q: np.array(q, float), (u, v, w)); i, o = (v - u) / np.linalg.norm(v - u), (w - v) / np.linalg.norm(w - v)
        B += [("to", *(v - i * r)), ("arc", *(v - i * r + o * r), 90 * np.sign(i[0] * o[1] - i[1] * o[0]))]
    B = turtle(B + [("to", *pts[-1])])
    p = soften(np.r_[A[:-1], B[:-1]], 4); p = np.roll(p, -near(p, -150, 101), 0); n = len(p); nn, _ = normals(p)
    f = lambda x, y, lo=0, hi=n: lo + int(np.linalg.norm(p[lo:hi] - (x, y), axis=1).argmin())
    t1 = f(0, -42); c1 = f(112, -42, t1, t1 + 150); c2 = f(210, 15, c1); t2 = f(0, 42)
    k2 = f(210, 15, c2 + 60, t2); k1 = f(112, -42, k2 + 60, t2)
    h = heights(n, [(0, 12), (f(-222, 72), 14), (f(-222, 2), 5), (f(-272, -52), 11), (f(-165, -40), 6), (f(-108, -84), 7), (t1 - 30, 0), (t1 + 30, 0),
                    (c1, 0), (c2 + 12, 1), (k2 - 55, 9), (k1 + 12, 9), (t2 - 30, 0), (t2 + 30, 0)])
    st = stats("Wormhole", p, h); print("  height between roads:", round(h[k2] - h[c2], 1), round(h[k1] - h[c1], 1))
    fig, ax = sheet("3. Wormhole", "Each lap leaves a peaceful mountain circuit, crosses a rain-soaked neon city, and comes back",
                    (-335, 345), (-150, 165))
    rng = np.random.default_rng(4); free = lambda q, m: np.linalg.norm(p - q, axis=1).min() > m
    ax.add_patch(Rectangle((-312, -118), 262, 252, fc="#1d4a2c", ec="none", zorder=1)); ax.add_patch(Rectangle((50, -118), 262, 252, fc="#1c1433", ec="none", zorder=1))
    for _ in range(420):                                   # forest
        q = rng.uniform((-306, -112), (-60, 128))
        if free(q, 14) and np.linalg.norm(q - (-112, 10)) > 26:
            ax.add_patch(Circle(q, rng.uniform(2.5, 4.5), fc=rng.choice(["#2f7a45", "#3b8f4f", "#276a3b"]), ec="none", zorder=1.5))
    neon = ["#ff3d9a", "#26e0ff", "#a45cff", "#ffb02e"]
    for x in np.arange(60, 300, 17):                       # towers with neon edges
        for y in np.arange(-108, 122, 17):
            w, l = rng.uniform(9, 13, 2)
            if free((x + 6, y + 6), W / 2 + 9.5):
                ax.add_patch(Rectangle((x, y), w, l, fc="#2b2150", ec=rng.choice(neon), lw=1.2, alpha=.9, zorder=1.5))
    ax.text(-181, 145, "World A: idyllic mountain circuit", ha="center", fontsize=15.5, color=GREEN, weight="bold")
    ax.text(181, 145, "World B: cyberpunk dystopia", ha="center", fontsize=15.5, color="#ff5fb0", weight="bold")
    for y in (42, -42):
        x = np.linspace(-58, 58, 200); w = 9.5 + 12 * (np.abs(x) / 58) ** 2.4
        ax.add_patch(Polygon(np.r_[np.c_[x, y + w], np.c_[x, y - w][::-1]], fc="#6a4fb3", ec="#c3b0ff", lw=1.8, alpha=.8, zorder=2))
        for q in np.linspace(-48, 48, 9):
            ww = 9.5 + 12 * (abs(q) / 58) ** 2.4; ax.plot([q, q], [y - ww, y + ww], color="#c3b0ff", lw=.8, alpha=.7, zorder=2.5)
    road(ax, p)
    for k in (k1, k2):
        road(ax, p[k - 14:k + 15], closed=False, z=5)
    s = np.arange(n); inA = p[:, 0] < -62                  # red and white kerbs on one side, neon rails on the other
    for sd in (-1, 1):
        e = p + nn * sd * (W / 2 + .8)
        for j in range(0, n - 4, 4):
            if inA[j]:
                ax.plot(*e[j:j + 5].T, color="#e8403a" if j % 8 else "white", lw=2.6, zorder=3.5)
    ax.add_patch(Rectangle((-120, 2), 16, 16, fc="#cfc6b4", ec="white", zorder=4)); ax.text(-112, -7, "Castle", ha="center", fontsize=12, zorder=5)
    label(ax, p[f(-272, -52)], (6, -48), "Banked concrete\nhairpin", GREEN); label(ax, p[f(-222, 72)], (-52, 26), "Fast crest\nabove the valley", GREEN)
    label(ax, p[f(-140, -66)], (-6, -34), "Forest esses", GREEN); label(ax, (0, 50), (0, 42), "Throats: birdsong fades,\nrain and neon fade in", "#d9ccff")
    label(ax, p[f(210, -20)], (62, -12), "Canal street,\nwet neon market", "#ff5fb0"); label(ax, p[k2 + 22], (52, 46), "Skyway, 9 m up,\nbetween the towers", "#26e0ff")
    label(ax, p[f(180, -98)], (0, -26), "Elevated expressway with holograms", "#26e0ff")
    arrows(ax, p, [25, f(-262, -12), f(-175, -45), t1, f(165, -42), f(210, 55, c1, c2 + 60), f(145, 50), k2 + 34, f(262, -40), f(150, -98), f(112, 5), t2])
    start(ax, p, 0, (6, 23)); profile(fig, h, [(t1, "throat to city"), (c2, "canal street"), ((k1 + k2) // 2, "skyway"), (t2, "throat home")], st)
    fig.savefig(HERE + "/3-wormhole.png", dpi=110); plt.close(fig)


for f in (kollider, slit, wormhole):
    f()
