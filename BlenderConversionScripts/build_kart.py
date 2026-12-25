"""Assemble an animated kart from its Meshy models, inside Blender.

    import build_kart; build_kart.build("einstein")

Works in its own scene. Reads kart-sources/<name>/meshy/, writes
kart-sources/<name>/<name>.blend, export/*.spm and export/kart-nodes.xml.
Run kart_texture.py first. Newton has a script of his own, build_newton_kart.py,
from which this one takes its tools.

Coordinates: +X right, +Y forward, +Z up, in game units. The game itself uses
+Y up and +Z forward.
"""

import os

import bpy
import numpy as np
from mathutils import Matrix

import build_newton_kart as base
import skinned_spm
from build_newton_kart import (about, apply, atlas, frame, rot, split_long,
                               two_bones, unit, weld, SWAP)

SOURCES = os.path.join(base.REPO, "kart-sources")
TALL = 1.7                 # height of the drivers in their T-pose
CURL = 0.034               # finger curl radius at that height

# hip: between the hip joints. ankle: right ankle. knee: direction in which
# the right knee bends. steering: boxes (raw model coordinates) whose parts
# turn. axis: of the steering column, towards the driver. shift: moves the
# steering wheel along it. squeeze: width factor. drop: boxes to leave out.
KARTS = {
    "minkowski": dict(
        rig="planck", scale=0.80, hip=(0, -0.20, 0.215),
        ankle=(0.155, 0.36, 0.15), knee=(0.45, 0, 1), pitch=2,
        steering=[((-0.18, -0.1, 0.037), (-0.015, 0.1, 0.18))], shift=0.05),
    "einstein": dict(
        scale=0.565, scalp=True, fine=True, hip=(0.0, -0.23, 0.56), ankle=(0.075, 0.03, 0.36),
        knee=(0.15, 0, 1), pitch=14, squeeze=0.925,
        steering=[((-0.035, -0.055, 0.16), (0.08, 0.075, 0.23))], shift=0.07),
    "curie": dict(
        fine=True, spokes=12, skirt=True,
        scale=0.78, hip=(0, -0.13, 0.60), ankle=(0.09, 0.17, 0.25),
        knee=(0.2, 0, 1), pitch=13,
        steering=[((-0.285, -0.12, 0.157), (-0.09, 0.12, 0.29))], shift=0.15,
        grow=0.86, steer=38, rod=0.36,
        omit=[((-0.01, 0.16, 0.70), (0.01, 0.32, 0.76))]),
    "maxwell": dict(
        rig="planck", fine=True, scale=0.68, hip=(0, 0.0, 0.31),
        ankle=(0.125, 0.34, 0.262), knee=(0.55, 0, 1), pitch=14, bar=True,
        steering=[((-0.29, -0.115, 0.013), (-0.21, 0.115, 0.143))],
        axis=(0, -0.41, 0.91), shift=0.04, steer=28),
    "feynman": dict(
        scale=0.70, hip=(-0.127, -0.13, 0.235), ankle=(0.07, 0.33, 0.17),
        knee=(0.1, 0, 1), pitch=4, grow=1.55,
        steering=[((-0.21, -0.126, -0.012), (-0.09, -0.036, 0.07))],
        shift=0.13),
    "oppenheimer": dict(
        scale=0.62, hip=(0, -0.18, 0.465), ankle=(0.205, 0.09, 0.285),
        knee=(1.0, 0, 0.8), pitch=25, bar=True,
        steering=[((-0.1, -0.1, 0.085), (-0.038, 0.1, 0.16))],
        axis=(0, -0.5, 0.86), shift=0.07, steer=12),
    "noether": dict(
        scale=0.52, hip=(0, -0.03, 0.325), ankle=(0.06, 0.2, 0.115),
        knee=(0.2, 0, 1), pitch=6, levers=True, wheels=False, tilt=5,
        squeeze=0.998, wide=0.05, screen=(0.44, 0.45),
        steering=[((0.22, -0.02, 0.03), (0.29, 0.02, 0.165))],
        drop=[((-0.16, -0.07, -0.027), (-0.024, 0.07, 0.102))]),
    "planck": dict(scale=0.635, board=True, steering=[]),
}


# --- original size ---------------------------------------------------------
def original_box(name):
    from split_kart_wheels import read_spm
    corners, _ = read_spm(os.path.join(SOURCES, name, "backup-original",
                                       name + ".spm"))
    q = corners.reshape(-1, 8)[:, :3]
    return q.min(0), q.max(0)


# --- the kart --------------------------------------------------------------
def inside(low, high, boxes):
    return any((low >= np.array(a) - 1e-4).all()
               and (high <= np.array(b) + 1e-4).all() for a, b in boxes)


def split_parts(o, c, size):
    """Cut the model into body, steering part, wheels (and trucks)."""
    m = np.array(o.matrix_world)
    p = apply(m, np.array([v.co[:] for v in o.data.vertices]))
    vertex, normal, uv = base.arrays(o.data)
    normal = normal @ m[:3, :3].T
    label = base.islands(p, vertex)
    low, high = p.min(0), p.max(0)
    scale = (size[1][2] - size[0][2]) / (high[0] - low[0])
    raw = p.copy()
    turn = np.array([[0, 1, 0], [-1, 0, 0], [0, 0, 1.0]])
    p = (p - [(low[0] + high[0]) / 2, 0, low[2]]) @ turn.T * scale
    p[:, 0] *= c.get("squeeze", 1)
    normal = normal @ turn.T

    parts = {i: vertex[label == i] for i in np.unique(label)}
    box = {i: (p[f].reshape(-1, 3).min(0), p[f].reshape(-1, 3).max(0))
           for i, f in parts.items()}
    kind = {i: "body" for i in parts}
    if c.get("wheels", True):
        for front in (True, False):
            for side in (1, -1):
                best = None
                for i, (a, b) in box.items():
                    d = b - a
                    mid = (a + b) / 2
                    if (mid[1] > 0) != front or mid[0] * side <= 0.03:
                        continue
                    if (abs(d[1] - d[2]) > 0.12 * d[1] or a[2] > 0.06
                            or d[1] < 0.06 or d[0] > d[1]):
                        continue
                    if best is None or d[1] * len(parts[i]) > best[0]:
                        best = (d[1] * len(parts[i]), i)
                a, b = box[best[1]]
                middle, r = (a + b) / 2, (b - a)[1] / 2
                name = ("front-" if front else "rear-") + (
                    "right" if side > 0 else "left")
                for i, f in parts.items():
                    q = p[f].reshape(-1, 3)
                    out = q[:, 0] * side
                    inner = min(a[0] * side, b[0] * side)
                    if (np.hypot(*(q - middle)[:, 1:].T).max() < 1.10 * r
                            and out.min() > inner - 0.25 * r):
                        kind[i] = name
    for i, f in parts.items():
        q = raw[f].reshape(-1, 3)
        if (inside(q.min(0), q.max(0), c.get("drop", []))
              or inside(p[f].reshape(-1, 3).min(0),
                        p[f].reshape(-1, 3).max(0), c.get("omit", []))):
            kind[i] = "drop"
        elif inside(q.min(0), q.max(0), c["steering"]):
            kind[i] = "steering"
        elif c.get("board") and kind[i] == "body" and q.max(0)[2] < 0.06:
            kind[i] = "trucks"
    out = {}
    for name in sorted(set(kind.values()) - {"drop"}):
        faces = np.isin(label, [i for i in kind if kind[i] == name])
        out[name] = dict(p=p[vertex[faces]].copy(), n=normal[faces],
                         uv=uv[faces])
    print({k: len(v["p"]) for k, v in out.items()})
    return out


def steering_wheel(part, c):
    """Returns centre, axis and the grip points, right hand first."""
    q = part["p"].reshape(-1, 3)
    if c.get("bar"):
        axis = unit(c["axis"])
        wide = abs(q[:, 0]).max()
        ends = q[abs(q[:, 0]) > 0.75 * wide]
        t = (q - ends.mean(0)) @ axis
        # Lengthen the column, not the bar
        move = np.clip((t - t.min()) / max(-0.03 - t.min(), 1e-3), 0, 1)
        q += np.outer(move * c.get("shift", 0), axis)
        ends = q[abs(q[:, 0]) > 0.75 * wide]
        grips = [ends[ends[:, 0] * s > 0].mean(0) for s in (1, -1)]
        middle = (grips[0] + grips[1]) / 2
        part["p"] = q.reshape(-1, 3, 3)
        return middle, axis, grips
    # The rim is flat: its plane gives the axis
    label = base.islands(q, np.arange(len(q)).reshape(-1, 3))
    names, count = np.unique(label, return_counts=True)

    def spread(i):
        r = q[np.repeat(label, 3) == i]
        return np.ptp(r[:, 0])
    rim = q[np.repeat(label, 3) == max(names, key=spread)]
    # A column may belong to the same piece: begin with the sides of the rim
    x = rim[:, 0] - (rim[:, 0].min() + rim[:, 0].max()) / 2
    rim = rim[abs(x) > 0.5 * x.max()]
    middle = rim.mean(0)
    axis = np.linalg.svd(rim - middle, full_matrices=False)[2][2]
    for _ in range(12):
        d = rim - middle
        r = np.linalg.norm(d - np.outer(d @ axis, axis), axis=1)
        edge = rim[r > 0.85 * r.max()]
        axis = np.linalg.svd(edge - edge.mean(0), full_matrices=False)[2][2]
        e1 = unit(np.cross(axis, [1.0, 0.01, 0]))
        e2 = np.cross(axis, e1)
        u = np.stack([(edge - middle) @ e1, (edge - middle) @ e2], 1)
        s = (u.min(0) + u.max(0)) / 2
        middle = middle + e1 * s[0] + e2 * s[1] + axis * np.mean(
            (edge - middle) @ axis)
    axis = axis if axis[1] < 0 else -axis
    axis = unit(axis * (0, 1, 1))
    grow = c.get("grow", 1)
    t = (q - middle) @ axis
    wheel = np.clip((t - t.min()) / max(-0.02 - t.min(), 1e-3), 0, 1)
    d = q - middle
    radial = d - np.outer(t, axis)
    q += radial * ((grow - 1) * (wheel > 0.6))[:, None]
    q += np.outer(wheel * c.get("shift", 0), axis)
    part["p"] = q.reshape(-1, 3, 3)
    middle = middle + axis * c.get("shift", 0)
    d = edge - middle + axis * c.get("shift", 0)
    radius = np.linalg.norm(d - np.outer(d @ axis, axis), axis=1)
    radius = grow * (radius.min() + radius.max()) / 2
    if c.get("rod"):                       # a longer steering column
        ring = [[0.013 * np.cos(a), 0.013 * np.sin(a)]
                for a in np.arange(8) * np.pi / 4]
        e1, e2 = np.array([1.0, 0, 0]), np.cross(axis, [1.0, 0, 0])
        ring = [e1 * a + e2 * b for a, b in ring]
        stops = np.linspace(0, -c["rod"], 7)
        t, n = [], []
        for a, b in zip(stops, stops[1:]):
            for i in range(8):
                u, v = ring[i], ring[(i + 1) % 8]
                for f in ((u + a * axis, u + b * axis, v + a * axis),
                          (v + a * axis, u + b * axis, v + b * axis)):
                    f = np.array(f)
                    if np.cross(f[1] - f[0], f[2] - f[0]) @ (u + v) < 0:
                        f = f[::-1]
                    t.append(f + middle)
                    n.append([unit(u + v)] * 3)
        dark = part["uv"].reshape(-1, 2)[np.argmin(q[:, 2])]
        part["p"] = np.concatenate([part["p"], t])
        part["n"] = np.concatenate([part["n"], n])
        part["uv"] = np.concatenate(
            [part["uv"], np.tile(dark, (len(t), 3, 1))])
    up = unit(np.cross([1.0, 0, 0], -axis))
    up = up if up[2] > 0 else -up
    t = np.radians(15)
    print("steering wheel", middle.round(3), axis.round(3), radius.round(3))
    return middle, axis, [middle + radius * (
        np.array([s * np.cos(t), 0, 0]) + up * np.sin(t)) for s in (1, -1)]


def make_levers(part):
    """Two control levers from the one behind the seat."""
    q = part["p"].reshape(-1, 3).copy()
    q -= [(q[:, 0].min() + q[:, 0].max()) / 2,
          (q[:, 1].min() + q[:, 1].max()) / 2, q[:, 2].min()]
    tall = q[:, 2].max()
    out, grips = {}, []
    for name, s in (("LeverRight", 1), ("LeverLeft", -1)):
        base_at = np.array([0.125 * s, 0.13, 0.225])
        r = q * (s, 1, 1)
        foot = r[:, 2] < 0.02              # down to the floor
        r[:, 2] = np.where(foot, -0.17, r[:, 2])
        t = dict(p=(r + base_at).reshape(-1, 3, 3), uv=part["uv"],
                 n=part["n"] * (s, 1, 1))
        if s < 0:
            t = {k: v[:, ::-1] for k, v in t.items()}
        out[name] = t
        grips.append(base_at + [0, 0, tall - 0.02])
    return out, grips


# --- the driver ------------------------------------------------------------
SIDES = (("Left", -1), ("Right", 1))
LIMBS = ("UpLeg", "Leg", "Foot", "ToeBase", "Shoulder", "Arm", "ForeArm",
         "Hand")
MIDDLE = ("Hips", "Spine02", "Spine01", "Spine", "neck", "Head")


def load(name, model):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(
        filepath=os.path.join(SOURCES, name, "meshy", model + ".glb"))
    return [o for o in bpy.data.objects if o not in before]


def mesh_points(o):
    return apply(np.array(o.matrix_world),
                 np.array([v.co[:] for v in o.data.vertices]))


def load_rigged(name):
    """The T-pose driver, 1.7 m tall: object, points, joints and weights."""
    objects = load(name, "driver_rigged")
    arm = next(o for o in objects if o.type == "ARMATURE")
    mesh = next(o for o in objects if o.type == "MESH" and o.vertex_groups)
    p = mesh_points(mesh)
    w = np.array(arm.matrix_world)
    head = {b.name: apply(w, np.array(b.head_local)) for b in arm.data.bones}
    # The automatic joints are a little crooked: make them symmetric
    for n in MIDDLE:
        head[n][0] = 0
    for n in LIMBS:
        a, b = head["Left" + n], head["Right" + n]
        m = (a + b * (-1, 1, 1)) / 2
        head["Left" + n], head["Right" + n] = m, m * (-1, 1, 1)
    names = list(MIDDLE) + [s + n for s, _ in SIDES for n in LIMBS]
    weights = np.zeros((len(p), len(names)))
    groups = [g.name for g in mesh.vertex_groups]
    for v in mesh.data.vertices:
        for g in v.groups:
            n = groups[g.group]
            n = "Head" if n in ("headfront", "head_end") else n
            weights[v.index, names.index(n)] += g.weight
    weights /= weights.sum(1, keepdims=True)
    mesh.parent = None
    mesh.modifiers.clear()
    mesh.vertex_groups.clear()
    for o in objects:
        if o is not mesh:
            bpy.data.objects.remove(o)
    return mesh, p, {n: head[n] for n in names}, names, weights


def load_driver(name, c):
    if "rig" not in c:
        return load_rigged(name)
    # No skeleton of its own: take one from a driver in the same T-pose
    other, q, head, names, weights = load_rigged(c["rig"])
    bpy.data.objects.remove(other)
    objects = load(name, "driver")
    mesh = next(o for o in objects if o.type == "MESH")
    p = mesh_points(mesh)
    p = (p - [(p[:, 0].min() + p[:, 0].max()) / 2,
              (p[:, 1].min() + p[:, 1].max()) / 2, p[:, 2].min()])
    p *= TALL / p[:, 2].max()
    p[:, 1] += (q[:, 1].min() + q[:, 1].max()) / 2
    wide = p[:, 0].max() / q[:, 0].max()
    head = {n: h * (wide, 1, 1) for n, h in head.items()}
    print("skeleton of", c["rig"], "width factor", round(float(wide), 3),
          "toes", p[p[:, 2] < 0.05, 1].min().round(3),
          q[q[:, 2] < 0.05, 1].min().round(3))
    out = np.zeros((len(p), len(names)))
    q = q * (wide, 1, 1)
    left = np.array([n.startswith("Left") for n in names])
    right = np.array([n.startswith("Right") for n in names])
    for i, v in enumerate(p):
        d = np.linalg.norm(q - v, axis=1)
        near = np.argpartition(d, 8)[:8]
        f = 1 / (d[near] + 0.004) ** 2
        w = f @ weights[near]
        if abs(v[0]) > 0.02:               # not across to the other leg
            w = np.where(right if v[0] > 0 else left, 0, w)
        out[i] = w / w.sum()
    mesh.parent = None
    return mesh, p, head, names, out


def curl_fingers(p, head):
    centres = {}
    # In the T-pose the driver looks at us: the left hand is at +x
    for name, s in (("Left", 1), ("Right", -1)):
        x = p[:, 0] * s
        wrist, tip = head[name + "Hand"][0] * s, x.max()
        knuckle = wrist + 0.468 * (tip - wrist)
        tips = x > wrist + 0.6 * (tip - wrist)
        z0, y0 = np.median(p[tips, 2]), np.median(p[tips, 1])
        bend = x > knuckle
        angle = (x[bend] - knuckle) / CURL
        radius = CURL + p[bend, 2] - z0
        p[bend, 0] = s * (knuckle + radius * np.sin(angle))
        p[bend, 2] = z0 - CURL + radius * np.cos(angle)
        centres[name] = np.array([s * knuckle, y0, z0 - CURL])
    return centres


def orient(forward, sideways, turned):
    return rot("Z", -turned) @ rot("Y", sideways) @ rot("X", -forward)


def add_scalp(mesh, p, names, weights):
    """A skull under hair with gaps, coloured like the hair on top."""
    import bmesh
    top = p[:, 2].max()
    q = p[(p[:, 2] > top - 0.24) & (abs(p[:, 0]) < 0.2)]
    low, high = q.min(0), q.max(0)
    centre = (low + high) / 2 + (0, 0.012, 0.012)
    size = (high - low) / 2 * (0.72, 0.74, 0.80)
    bm = bmesh.new()
    bm.from_mesh(mesh.data)
    layer = bm.loops.layers.uv.active
    bm.verts.ensure_lookup_table()
    crown = bm.verts[int(np.argmin(np.linalg.norm(
        p - (centre[0], high[1] - 0.03, high[2] - 0.06), axis=1)))]
    uv = crown.link_loops[0][layer].uv.copy()
    made = bmesh.ops.create_icosphere(bm, subdivisions=3, radius=1)["verts"]
    back = np.linalg.inv(np.array(mesh.matrix_world))
    new = []
    for v in made:
        new.append(centre + np.array(v.co) * size)
        for loop in v.link_loops:
            loop[layer].uv = uv
        for f in v.link_faces:
            f.smooth = True
    for v, co in zip(made, new):
        v.co = apply(back, co)
    bm.verts.index_update()
    order = [v.index for v in made]
    bm.to_mesh(mesh.data)
    bm.free()
    mesh.data.normals_split_custom_set_from_vertices(
        [(0, 0, 0)] * len(mesh.data.vertices))
    assert order == list(range(len(p), len(p) + len(new)))
    extra = np.zeros((len(new), len(names)))
    extra[:, names.index("Head")] = 1
    return np.concatenate([p, new]), np.concatenate([weights, extra])


class Driver:
    def __init__(self, name, c):
        self.c = c
        self.mesh, p, head, self.names, self.weights = load_driver(name, c)
        if c.get("scalp"):
            p, self.weights = add_scalp(self.mesh, p, self.names,
                                        self.weights)
        self.corner = base.arrays(self.mesh.data)
        m = np.array(self.mesh.matrix_world)
        self.corner = (self.corner[0], self.corner[1] @ m[:3, :3].T,
                       self.corner[2])
        grip = (curl_fingers(p, head) if not c.get("board")
                else {s: head[s + "Hand"] for s, _ in SIDES})
        s = c["scale"]
        # Face forward, feet on the ground, 1:1 with the kart
        self.place = np.diag([-s, -s, s, 1.0])
        self.p = apply(self.place, p)
        self.head = {n: apply(self.place, h) for n, h in head.items()}
        self.grip = {n: apply(self.place, h) for n, h in grip.items()}
        self.parent = {n: None for n in self.names}
        chain = ("Hips", "Spine02", "Spine01", "Spine", "neck", "Head")
        for a, b in zip(chain, chain[1:]):
            self.parent[b] = a
        for side, _ in SIDES:
            for a, b in zip(("Hips", side + "UpLeg", side + "Leg",
                             side + "Foot"), ("UpLeg", "Leg", "Foot",
                                              "ToeBase")):
                self.parent[side + b] = a
            for a, b in zip(("Spine", side + "Shoulder", side + "Arm",
                             side + "ForeArm"), ("Shoulder", "Arm", "ForeArm",
                                                 "Hand")):
                self.parent[side + b] = a

    def body(self, hip, hips, torso, look):
        """Trunk and head. Angles as (forward, right, turned right)."""
        head, D = self.head, {}
        middle = (head["LeftUpLeg"] + head["RightUpLeg"]) / 2
        r = orient(*hips)
        D["Hips"] = about(middle, r, np.array(hip, float))
        for i, n in enumerate(("Spine02", "Spine01", "Spine")):
            f = (i + 1) / 3
            D[n] = about(head[n], orient(*(np.array(hips) * (1 - f)
                                           + np.array(torso) * f)),
                         apply(D[self.parent[n]], head[n]))
        half = (np.array(torso, float) + look) / 2
        D["neck"] = about(head["neck"], orient(*half),
                          apply(D["Spine"], head["neck"]))
        D["Head"] = about(head["Head"], orient(*look),
                          apply(D["neck"], head["Head"]))
        return D

    def leg(self, D, side, s, ankle, pole, foot):
        head = self.head
        a, b, c = (side + n for n in ("UpLeg", "Leg", "Foot"))
        hip = apply(D["Hips"], head[a])
        l1 = np.linalg.norm(head[b] - head[a])
        l2 = np.linalg.norm(head[c] - head[b])
        pole = np.array(pole, float)
        knee, end = two_bones(hip, np.array(ankle, float), l1, l2, pole,
                              side + " leg")
        front = np.array([0, 1.0, 0])
        D[a] = about(head[a], frame(knee - hip, pole)
                     @ frame(head[b] - head[a], front).T, hip)
        D[b] = about(head[b], frame(end - knee, pole)
                     @ frame(head[c] - head[b], front).T, knee)
        D[c] = about(head[c], foot, end)
        D[side + "ToeBase"] = D[c]

    def shoulder(self, D, side, s, shrug=0, raised=0):
        n = side + "Shoulder"
        D[n] = about(self.head[n], D["Spine"][:3, :3] @ rot("Z", 8 * s)
                     @ rot("Y", -s * (shrug + 14 * raised)),
                     apply(D["Spine"], self.head[n]))
        return apply(D[n], self.head[side + "Arm"])

    def arm(self, D, side, s, shoulder, point, along, palm, pole):
        """Hand with its grip at point, fingers along, palm facing palm."""
        head = self.head
        a, b, c = (side + n for n in ("Arm", "ForeArm", "Hand"))
        hand = frame(along, palm) @ frame([s, 0, 0],
                                          np.array([0, 0, -1.0])).T
        wrist = point - hand @ (self.grip[side] - head[c])
        l1 = np.linalg.norm(head[b] - head[a])
        l2 = np.linalg.norm(head[c] - head[b])
        elbow, end = two_bones(shoulder, wrist, l1, l2, pole, side + " arm")
        back = np.array([0, -1.0, 0])
        D[a] = about(head[a], frame(elbow - shoulder, pole)
                     @ frame(head[b] - head[a], back).T, shoulder)
        fore = frame(end - elbow, pole) @ frame(head[c] - head[b], back).T
        twisted = frame(end - elbow, palm) @ frame(
            head[c] - head[b], np.array([0, 0, -1.0])).T
        q = Matrix(fore.tolist()).to_quaternion().slerp(
            Matrix(twisted.tolist()).to_quaternion(), 0.5)
        D[b] = about(head[b], np.array(q.to_matrix()), elbow)
        D[c] = about(head[c], hand, end)


class Seated(Driver):
    """Sits and holds a steering wheel, a handlebar or two levers."""

    def __init__(self, name, c, parts):
        super().__init__(name, c)
        self.pivots = {"Kart": np.zeros(3)}
        if c.get("levers"):
            levers, self.points = make_levers(parts.pop("steering"))
            parts.update(levers)
            for n, g in zip(("LeverRight", "LeverLeft"), self.points):
                self.pivots[n] = g * (1, 1, 0) + (0, 0, 0.21)
            self.bone = {n: n for n in levers}
        else:
            self.centre, self.axis, self.points = steering_wheel(
                parts["steering"], c)
            self.pivots["SteeringWheel"] = self.centre
            self.bone = {"steering": "SteeringWheel"}
        self.bone["body"] = "Kart"

    def solve(self, steer=0, pitch=0, roll=0, twist=0, nod=0, turn=0, tilt=0,
              left=0, right=0, lift=0.0, spread=0.0, pump=0.0, wave=0.0,
              shrug=0.0, spin=0.0):
        c = self.c
        hip = np.array(c["hip"], float)
        torso = (6 + c.get("pitch", 0) + pitch, roll, twist)
        D = self.body(hip, (-8 + c.get("pitch", 0) / 2, 0, 0), torso,
                      np.array((nod, tilt, turn), float))
        turned = {}
        if c.get("levers"):
            for n in ("LeverRight", "LeverLeft"):
                turned[n] = about(self.pivots[n], rot("Y", 20 * steer)
                                  @ rot("X", -6 * abs(steer)),
                                  self.pivots[n])
        else:
            turned["SteeringWheel"] = about(
                self.centre, np.array(Matrix.Rotation(np.radians(
                    -c.get("steer", 45) * steer), 3, self.axis.tolist())),
                self.centre)
        for side, s in SIDES:
            raised = left if s < 0 else right
            ankle = np.array(c["ankle"], float) * (s, 1, 1) + (hip[0], 0, 0)
            self.leg(D, side, s, ankle, np.array(c["knee"], float)
                     * (s, 1, 1), orient(c.get("foot", -20), 0, 6 * s))
            shoulder = self.shoulder(D, side, s, shrug, raised)
            grip = self.points[0 if s > 0 else 1]
            if c.get("levers"):
                t = turned["LeverRight" if s > 0 else "LeverLeft"]
                along = t[:3, :3] @ np.array([-0.25 * s, 1.0, -0.15])
                palm = t[:3, :3] @ np.array([-s, -0.25, 0])
                out = np.array([s, 0, 0.0])
            elif c.get("bar"):
                t = turned["SteeringWheel"]
                along = t[:3, :3] @ np.array([-0.15 * s, 0.9, -0.3])
                palm = t[:3, :3] @ np.array([0, -0.3, -1.0])
                out = np.array([s, 0, 0.0])
            else:
                t = turned["SteeringWheel"]
                out = t[:3, :3] @ unit(grip - self.centre)
                along = -self.axis * 0.85 - out * 0.35 + (0, 0, 0.35)
                palm = -out
            point = apply(t, grip)
            size = c["scale"] / 0.7
            air = shoulder + np.array([s * (0.05 + spread + c.get("wide", 0)) + wave, 0.07,
                                       0.19 + lift + s * pump]) * size
            point = point * (1 - raised) + air * raised
            point = point + np.array([s * 0.05, -0.05, 0]) * size * np.sin(
                np.pi * raised)
            along = unit(along) * (1 - raised) + np.array(
                [s * 0.1 + wave * 6, 0.1, 1.0]) * raised
            palm = palm * (1 - raised) + np.array([-s * 0.6, 0.8, 0]) * raised
            pole = (np.array([0.75 * s, -0.25, -1.0]) * (1 - raised)
                    + np.array([1.0 * s, -0.1, -0.5]) * raised)
            self.arm(D, side, s, shoulder, point, along, palm, pole)
        D.update(turned)
        whole = about(np.array([0, 0, 0.2]), rot("Z", -spin)
                      @ rot("Y", c.get("tilt", 0) * steer),
                      np.array([0, 0, 0.2]))
        D["Kart"] = np.eye(4)
        return {n: whole @ m for n, m in D.items()}

    def timeline(self):
        frames = base.timeline()
        if self.c.get("tilt"):             # the saucer also turns once
            a, b = (base.ANIMATIONS[k] for k in ("selection-start",
                                                 "selection-end"))
            for f in range(a, b + 1):
                frames[f]["spin"] = 360 * (f - a) / (b - a)
        return frames, base.ANIMATIONS, ""


class Boarder(Driver):
    """Stands on a skateboard: left foot in front, pushes with the right."""
    TOP = 0.157                            # of the deck
    PIVOT = np.array([0, 0, 0.09])

    def __init__(self, name, c, parts):
        super().__init__(name, c)
        # A thinner deck, closer to the ground: the foot has to reach it
        z = parts["body"]["p"][..., 2]
        low, high = z.min(), z.max()
        z[:] = self.TOP + (z - high) * 0.062 / (high - low)
        self.pivots = {"Kart": np.zeros(3), "Trucks": np.zeros(3)}
        self.bone = {"body": "Kart", "trucks": "Trucks"}
        self.sole = self.head["RightFoot"][2]

    def solve(self, steer=0.0, crouch=0.0, push=0.0, foot=(0.0, 0.0, 0.0),
              heel=0.0, yaw=0.0, pitch=0.0, nod=0.0, turn=0.0, swing=0.0,
              up=0.0, tuck=0.0, arms=0.0, wave=0.0, bob=0.0, sway=0.0,
              balance=0.0):
        """push: 0 riding .. 1 pushing stance, foot: the right sole then.
        crouch, up (arms in the air), tuck (arms in): 0..1."""
        lean = 13 * steer
        # Riding, the hips face half to the right; pushing, forward
        face = 52 * (1 - push) + 8 * push + yaw
        height = 0.485 - 0.14 * crouch - 0.115 * push + bob
        hip = np.array([0.012 * (1 - push) + 0.075 * push + sway,
                        -0.02 + 0.09 * push - 0.03 * crouch,
                        self.TOP + height])
        torso = np.array([12 + 20 * crouch + 14 * push + pitch, 0,
                          face * 0.62])
        # Bend forward towards the board's nose while pushing or crouching
        D = self.body(hip, (6 + 10 * crouch + 6 * push, 0, face), torso,
                      np.array([4 + 5 * crouch + nod, 3 * steer,
                                4 + 22 * steer + turn], float))
        # Feet: left in front, turned to the side unless pushing
        turned = {"Left": 48 * (1 - push) + 6 * push, "Right": 74}
        soles = {"Left": np.array([-0.012, 0.215 - 0.05 * push, self.TOP]),
                 "Right": np.array([-0.015, -0.225, self.TOP])}
        soles["Right"] = soles["Right"] * (1 - push) + np.array(foot) * push
        turned["Right"] = 74 * (1 - push) + 4 * push
        for side, s in SIDES:
            t = np.radians(turned[side])
            pole = np.array([np.sin(t), np.cos(t), 0.25])
            tip = heel if side == "Right" else 0
            r = orient(tip, 0, turned[side])
            # Lift the ankle when the heel rises: the toes keep contact
            ankle = soles[side] + [0, 0, self.sole] + np.array(
                [0, -0.02, 0.085]) * np.sin(np.radians(max(tip, 0)))
            self.leg(D, side, s, ankle, pole, r)
        chest = rot("Z", -torso[2])
        for side, s in SIDES:
            shoulder = self.shoulder(D, side, s, 4 * crouch, up)
            wide = np.array([s * (0.165 - 0.03 * crouch), 0.075 + 0.04 * crouch,
                             -0.135 + 0.03 * crouch + balance * s])
            wide[2] += -0.075 * steer * s
            close = np.array([s * 0.075, 0.10 - s * swing, -0.205])
            high = np.array([s * 0.10 + wave, 0.03, 0.25])
            f = max(push, tuck)
            target = wide * (1 - f) + close * f
            target = target * (1 - up) + high * up
            if arms and s > 0:             # greet with the right hand
                target = target * (1 - arms) + (high + [0.02, 0, 0]) * arms
            along = unit(target) + np.array([0, 0.25, 0.1]) * (1 - up)
            palm = np.array([0, -0.15, -1.0]) * (1 - f) + np.array(
                [-s, 0, -0.2]) * f
            lifted = max(up, arms if s > 0 else 0)
            palm = palm * (1 - lifted) + np.array(
                [-0.2 * s, 1.0, 0]) * lifted
            pole = np.array([0.2 * s, -1.0, -0.55])
            self.arm(D, side, s, shoulder, shoulder + chest @ target,
                     chest @ along, chest @ palm, chest @ pole)
        board = about(self.PIVOT, rot("Y", lean), self.PIVOT)
        D = {n: board @ m for n, m in D.items()}
        D["Kart"], D["Trucks"] = board, np.eye(4)
        return D

    def timeline(self):
        def ease(x):
            x = min(max(x, 0), 1)
            return x * x * (3 - 2 * x)

        def mix(a, b, f):
            out = {}
            for k in set(a) | set(b):
                zero = (0.195, 0.0, 0.0) if k == "foot" else 0.0
                u, v = a.get(k, zero), b.get(k, zero)
                out[k] = (tuple(np.array(u) * (1 - f) + np.array(v) * f)
                          if k == "foot" else u * (1 - f) + v * f)
            return out

        def corner(s, crouch=0.0):
            return dict(steer=s, crouch=min(1.0, crouch + 0.35 * abs(s)),
                        balance=0.02 * s)
        frames, a = {}, {"left": 0, "straight": 10, "right": 20}
        steps, levels = 21, 6
        for level in range(levels):
            for i in range(steps):
                frames[level * steps + i] = corner(
                    (i - 10) / 10, level / (levels - 1) * 0.95)
        ride = f' ride-start="0" ride-steps="{steps}" ride-levels="{levels}"'
        f0 = steps * levels + 9

        # One push, 1.2 s: step off, sweep the foot back, step on again
        length = 30
        for i in range(length + 1):
            t = i / length
            on = ease(t / 0.22) * ease((1 - t) / 0.27)
            sweep = ease((t - 0.22) / 0.40)
            back = ease((t - 0.62) / 0.15)
            y = 0.27 - 0.50 * sweep + 0.12 * back
            z = 0.10 * (1 - ease((t - 0.08) / 0.14)) + 0.15 * back
            frames[f0 + i] = dict(
                push=on, foot=(0.195, y, max(z, 0.0)),
                heel=38 * ease((sweep - 0.45) / 0.55) * (1 - 0.6 * back) * on,
                swing=0.11 * (1 - 2 * sweep) * on, pitch=4 * sweep * on,
                nod=-6 * on, bob=-0.022 * np.sin(np.pi * sweep) * on)
        push = (f' push-start="{f0}" push-end="{f0 + length}"'
                ' push-speed="0.7" push-interval="3"')
        f = f0 + length + 10

        def block(start, loop, end, last, pose, lead, count):
            nonlocal f
            a[start] = f
            for i in range(lead):
                frames[f + i] = mix({}, pose(0), ease(i / lead))
            f += lead
            a[loop] = f
            for i in range(count + 1):
                frames[f + i] = pose(i / count)
            f += count
            a[end] = f
            if last:
                for i in range(1, 11):
                    frames[f + i] = mix(pose(0), {}, ease(i / 10))
                f += 10
                a[last] = f
            f += 10

        def wave1(t, n=1):
            return np.sin(2 * np.pi * n * t)
        block("start-winning", "start-winning-loop", "end-winning",
              "end-winning-straight",
              lambda t: dict(up=1.0, pitch=-14, nod=-14, yaw=8 * wave1(t),
                             bob=0.012 * wave1(t, 2), wave=0.03 * wave1(t),
                             crouch=0.25 + 0.15 * wave1(t, 2)), 10, 24)
        block("start-losing", "start-losing-loop", "end-losing",
              "end-losing-straight",
              lambda t: dict(tuck=1.0, pitch=16 + 2 * wave1(t), nod=34,
                             turn=16 * wave1(t, 2), crouch=0.1), 12, 40)
        block("start-jump", "start-jump-loop", "end-jump", None,
              lambda t: dict(crouch=0.95, balance=0.03 * wave1(t),
                             nod=8, pitch=-4, bob=0.01 * wave1(t)), 6, 20)
        a["selection-start"] = f
        for i in range(121):
            t = i / 120
            if t < 0.55:
                u = t / 0.55
                s = np.sin(2 * np.pi * u) * np.sin(np.pi * u) ** 0.5
                frames[f + i] = corner(s, 0.4 * np.sin(np.pi * u))
            else:
                u = (t - 0.55) / 0.45
                e = ease(min(1, u / 0.25, (1 - u) / 0.25))
                frames[f + i] = dict(arms=e, turn=10 * e, nod=-4 * e,
                                     wave=0.035 * wave1(u, 3) * e)
        a["selection-end"] = f + 120
        return frames, a, ride + push


def texel_map(p, uv, size=1024):
    """Position and normal of every texel, for kart_texture.py."""
    out = np.full((size, size, 6), np.nan, np.float32)
    normal = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    normal /= np.linalg.norm(normal, axis=1, keepdims=True) + 1e-12
    pixel = np.stack([uv[..., 0] * size, (1 - uv[..., 1]) * size], -1) - 0.5
    for q, t, n in zip(p, pixel, normal):
        a, b = np.floor(t.min(0)).astype(int), np.ceil(t.max(0)).astype(int)
        x, y = np.meshgrid(np.arange(max(a[0], 0), min(b[0] + 1, size)),
                           np.arange(max(a[1], 0), min(b[1] + 1, size)))
        m = np.array([t[1] - t[0], t[2] - t[0]]).T
        if abs(np.linalg.det(m)) < 1e-9 or not x.size:
            continue
        w = np.linalg.solve(m, np.stack([x.ravel() - t[0, 0],
                                         y.ravel() - t[0, 1]]))
        e = 0.7 / max(np.sqrt(abs(np.linalg.det(m))), 0.7)
        ok = (w.min(0) > -e) & (w.sum(0) < 1 + e)
        x, y, w = x.ravel()[ok], y.ravel()[ok], w[:, ok]
        out[y, x, :3] = q[0] + w.T @ (q[1:] - q[0])
        out[y, x, 3:] = n
    return out


def tube(rings):
    """Triangles and smooth normals around a list of rings of points."""
    rings = np.array(rings)
    around = np.roll(rings, -1, 1) - np.roll(rings, 1, 1)
    along = np.gradient(rings, axis=0)
    normal = np.cross(around, along)
    normal /= np.linalg.norm(normal, axis=-1, keepdims=True) + 1e-12
    if ((rings - rings.mean(1, keepdims=True)) * normal).sum() < 0:
        normal = -normal
    p, n = [], []
    count = rings.shape[1]
    for i in range(len(rings) - 1):
        for j in range(count):
            k = (j + 1) % count
            for t in (((i, j), (i + 1, j), (i, k)),
                      ((i, k), (i + 1, j), (i + 1, k))):
                q = np.array([rings[a] for a in t])
                m = np.array([normal[a] for a in t])
                if np.cross(q[1] - q[0], q[2] - q[0]) @ m.sum(0) < 0:
                    q, m = q[::-1], m[::-1]
                p.append(q)
                n.append(m)
    return np.array(p), np.array(n)


def add_spokes(k, count):
    """The generator saw the spokes of a turning wheel as a blur."""
    q = k["p"].reshape(-1, 3)
    middle = (q.min(0) + q.max(0)) / 2
    r = np.hypot(*(q - middle)[:, 1:].T)
    radius = r.max()
    tyre = q[r > 0.85 * radius]
    middle = (tyre.min(0) + tyre.max(0)) / 2
    hub = np.argmin(abs(r - 0.25 * radius) + 10 * (r < 0.15 * radius))
    uv = k["uv"].reshape(-1, 2)[hub]
    for a in np.arange(count) * 2 * np.pi / count:
        out = np.array([0, np.cos(a), np.sin(a)])
        side = np.array([0, -np.sin(a), np.cos(a)])
        rings = [[middle + out * f * radius + 0.026 * radius * (
            np.array([1.0, 0, 0]) * np.cos(b) + side * np.sin(b))
            for b in np.arange(6) * np.pi / 3] for f in np.linspace(
                0.12, 0.88, 9)]
        p, n = tube(rings)
        k["p"] = np.concatenate([k["p"], p])
        k["n"] = np.concatenate([k["n"], n])
        k["uv"] = np.concatenate([k["uv"], np.tile(uv, (len(p), 3, 1))])


def skirt(driver, D, posed, uv, vertex, names):
    """Cloth around both legs. They do not move, so it hangs on the hips."""
    head = driver.head
    hip, knee, ankle = (sum(apply(D[s + n], head[s + n]) for s, _ in SIDES)
                        / 2 for n in ("UpLeg", "Leg", "Foot"))
    main = np.array(driver.names)[np.argmax(driver.weights, 1)]
    legs = posed[np.isin(main, [s + n for s, _ in SIDES
                                for n in ("UpLeg", "Leg")] + ["Hips"])]
    legs = legs - (hip[0], 0, 0)
    path = [hip + (knee - hip) * f for f in (0.05, 0.2, 0.4, 0.6, 0.8, 0.95)]
    path += [knee + (ankle - knee) * f for f in (0.1, 0.3, 0.5, 0.7, 0.9)]
    path = np.array(path)
    rings = []
    for i, m in enumerate(path):
        t = unit(path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)])
        up = unit(np.cross([1.0, 0, 0], t))
        near = legs[abs((legs - m) @ t) < 0.035] - m
        wide = 1.12 * np.percentile(abs(near[:, 0]), 99.5) + 0.012
        a, b = np.percentile(near @ up, (1, 99.5)) + (-0.012, 0.024)
        rings.append([m + (hip[0], 0, 0) + np.array([1.0, 0, 0]) * wide
                      * np.sign(np.cos(u)) * abs(np.cos(u)) ** 0.75
                      + up * ((a + b) / 2 + (b - a) / 2 * np.sign(np.sin(u))
                              * abs(np.sin(u)) ** 0.85)
                      for u in np.arange(28) * 2 * np.pi / 28])
    rings = np.array(rings)
    for _ in range(2):                     # even out the folds
        rings[1:-1] = (rings[:-2] + 2 * rings[1:-1] + rings[2:]) / 4
    p, n = tube(rings)
    # The colour of the thigh
    thigh = np.flatnonzero(main == "LeftUpLeg")
    v = thigh[np.argmin(np.linalg.norm(
        posed[thigh] - posed[thigh].mean(0), axis=1))]
    at = uv[vertex == v][0]
    count = len(p) * 3
    back = np.linalg.inv(D["Hips"])
    driver.extra = dict(p=apply(back, p), n=n @ back[:3, :3].T,
                        uv=np.tile(at, (len(p), 3, 1)), atlas=0)
    print("skirt", len(p), "triangles")
    return (p, n, atlas(driver.extra["uv"], 0),
            np.tile([names.index("Hips"), 0, 0, 0], (count, 1)),
            np.tile([1.0, 0, 0, 0], (count, 1)))


# --- assembly --------------------------------------------------------------
def build(name, blend=True):
    c = KARTS[name]
    source = os.path.join(SOURCES, name)
    export = os.path.join(source, "export")
    texture = name + ".png"
    size = original_box(name)              # in game axes

    title = name.capitalize()
    old = bpy.data.scenes.get(title)
    scene = bpy.data.scenes.new(title + "_new")
    if old:
        for o in list(old.objects):
            bpy.data.objects.remove(o)
        bpy.data.scenes.remove(old)
    scene.name = title
    bpy.context.window.scene = scene

    objects = load(name, "kart")
    kart = split_parts(next(o for o in objects if o.type == "MESH"), c, size)
    maps = texel_map(np.concatenate([k["p"] for k in kart.values()]),
                     np.concatenate([k["uv"] for k in kart.values()]))
    for o in objects:
        bpy.data.objects.remove(o)
    if c.get("screen"):                    # do not hide the driver
        z = kart["body"]["p"][..., 2]
        rim, factor = c["screen"]
        z[:] = np.where(z > rim, rim + (z - rim) * factor, z)
    driver = (Boarder if c.get("board") else Seated)(name, c, kart)
    np.savez_compressed(
        os.path.join(source, "meshy", "maps.npz"), kart=maps,
        driver=texel_map(driver.p[driver.corner[0]], driver.corner[2]))
    for part in driver.bone:
        k = kart[part]
        k = split_long(np.concatenate([k[x] for x in ("p", "n", "uv")], -1),
                       0.08)
        kart[part] = dict(p=k[..., :3], n=k[..., 3:6], uv=k[..., 6:])
    timeline, animations, extra = driver.timeline()
    straight = animations["straight"]
    frames = {f: driver.solve(**k) for f, k in timeline.items()}

    bones = list(driver.pivots)
    names = bones + driver.names
    parent = {n: driver.parent.get(n) or (None if n == "Kart" else "Kart")
              for n in names}
    rest = {}
    for n in names:
        rest[n] = np.eye(4)
        rest[n][:3, 3] = driver.pivots[n] if n in bones else driver.head[n]
    local = {}
    for f, D in frames.items():
        world = {n: SWAP @ D[n] @ rest[n] @ SWAP for n in names}
        local[f] = np.array([skinned_spm.decompose(
            np.linalg.inv(world[parent[n]]) @ world[n] if parent[n]
            else world[n]) for n in names])

    # The driver in the straight pose
    D = frames[straight]
    every = np.array([D[n] for n in driver.names])
    w4 = np.argsort(-driver.weights, axis=1)[:, :4]
    w = np.take_along_axis(driver.weights, w4, 1)
    w[w < 0.01] = 0
    w /= w.sum(1, keepdims=True)
    joint = np.array([names.index(n) for n in driver.names])[w4]

    def pose(matrices):
        skin = np.einsum("vk,vkab->vab", w, matrices[w4])
        return skin, np.einsum("vab,vb->va", skin[:, :3, :3],
                               driver.p) + skin[:, :3, 3]
    skin, posed = pose(every)
    vertex, normal, uv = driver.corner
    normal = np.einsum("tcab,tcb->tca", skin[vertex][..., :3, :3],
                       normal * (-1, -1, 1))
    parts = [(posed[vertex], normal, atlas(uv, 0),
              joint[vertex].reshape(-1, 4), w[vertex].reshape(-1, 4))]
    for part, bone in driver.bone.items():
        k = kart[part]
        moved = D[bone]
        count = k["p"].shape[0] * 3
        parts.append((apply(moved, k["p"]), k["n"] @ moved[:3, :3].T,
                      atlas(k["uv"], 1),
                      np.tile([names.index(bone), 0, 0, 0], (count, 1)),
                      np.tile([1.0, 0, 0, 0], (count, 1))))
        print(part, k["p"].min((0, 1)).round(3), k["p"].max((0, 1)).round(3))
    if c.get("skirt"):
        parts.append(skirt(driver, D, posed, uv, vertex, names))
    data, triangles = weld(*(np.concatenate(
        [x.reshape(-1, x.shape[-1]) for x in column])
        for column in zip(*parts)))

    low, high = data["p"].min(0), data["p"].max(0)
    print("straight pose", low.round(3), high.round(3), "original",
          size[0].round(3), size[1].round(3))
    if (low < size[0] - 1e-4).any() or (high > size[1] + 1e-4).any():
        print("WARNING: larger than the original kart")
    reach = [pose(np.array([D[n] for n in driver.names]))[1]
             for D in list(frames.values())[::7]]
    reach = np.concatenate(reach)
    print("driver in all poses", reach.min(0).round(3), reach.max(0).round(3))

    count = len(data["p"])
    for key, more in (("p", [size[0], size[1]]), ("n", [[0, 1, 0]] * 2),
                      ("uv", [[0.75, 0.5]] * 2), ("j", [[0] * 4] * 2),
                      ("w", [[1, 0, 0, 0]] * 2)):
        data[key] = np.concatenate([data[key], np.array(more, float)])
    data["j"] = data["j"].astype(int)
    skinned_spm.write(
        os.path.join(export, name + ".spm"),
        [(0, data, np.concatenate([triangles, [[count] * 3,
                                               [count + 1] * 3]]))],
        [texture], dict(names=names,
                        parents=[names.index(parent[n]) if parent[n] else -1
                                 for n in names],
                        bind=straight, frames=local))
    print(name + ".spm", len(data["p"]), "vertices", len(triangles) + 2,
          "triangles", len(names), "joints", len(local), "stored frames")

    base.EXPORT, base.TEXTURE = export, texture
    material = base.make_material()
    material.name = title

    lines = ["  <animations " + "\n              ".join(
        [" ".join(f'{k}="{v}"' for k, v in list(animations.items())[i:i + 4])
         for i in range(0, len(animations), 4)]) + extra + " />"]
    wheels = []
    if c.get("wheels", True):
        lines.append("  <wheels>")
        for n in ("front-right", "front-left", "rear-right", "rear-left"):
            k = kart[n]
            if c.get("spokes"):
                add_spokes(k, c["spokes"])
            q = k["p"].reshape(-1, 3)
            mid = (q.min(0) + q.max(0)) / 2
            r = np.hypot(*(q - mid)[:, 1:].T)
            tyre = q[r > 0.8 * r.max()]
            centre = (tyre.min(0) + tyre.max(0)) / 2
            wheel, faces = weld(k["p"] - centre, k["n"], atlas(k["uv"], 1))
            corners = base.refine_wheel(np.hstack(
                [wheel["p"], wheel["n"], wheel["uv"]])[faces],
                *([0.105 * r.max()] if c.get("fine") else []))
            flat = corners[:, ::-1].reshape(-1, 8)
            wheel, faces = weld(flat[:, [0, 2, 1]].reshape(-1, 3, 3),
                                flat[:, [3, 5, 4]], flat[:, 6:])
            radius = abs(wheel["p"][:, 1:]).max()
            # Wheels of slightly different size all stand on the ground
            centre[2] = radius
            print(n, len(wheel["p"]), "vertices", len(faces), "triangles",
                  "radius", radius.round(4), "centre", centre.round(3))
            base.write_wheel(os.path.join(export, f"wheel-{n}.spm"), wheel,
                             faces)
            lines.append(
                f'    <{n} position="{centre[0]:.4f} {centre[2]:.4f} '
                f'{centre[1]:.4f}" min-suspension="-0.025" '
                f'max-suspension="0.02" model="wheel-{n}.spm" />')
            wheels.append((n, wheel, faces, centre))
        lines.append("  </wheels>")
    with open(os.path.join(export, "kart-nodes.xml"), "w") as f:
        f.write("\n".join(lines) + "\n")

    make_scene(scene, title, driver, kart, wheels, names, bones, parent, rest,
               frames, animations, material, straight)
    if blend:
        bpy.data.libraries.write(os.path.join(source, name + ".blend"),
                                 {scene}, fake_user=True, compress=True)


def make_scene(scene, title, driver, kart, wheels, names, bones, parent, rest,
               frames, animations, material, straight):
    """The same as an ordinary Blender scene: armature, skin and keys."""
    arm = bpy.data.objects.new(title + " rig",
                               bpy.data.armatures.new(title + " rig"))
    scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    made = {}
    for n in names:
        b = arm.data.edit_bones.new(n)
        b.head = rest[n][:3, 3]
        b.tail = rest[n][:3, 3] + (0, 0.05, 0)
        if parent[n]:
            b.parent = made[parent[n]]
        made[n] = b
    bpy.ops.object.mode_set(mode="OBJECT")

    mesh = driver.mesh
    mesh.name = title + " driver"
    mesh.matrix_world = Matrix()
    for v, co in zip(mesh.data.vertices, driver.p):
        v.co = co
    for u in mesh.data.uv_layers[0].data:
        u.uv = (u.uv[0] / 2, u.uv[1])
    mesh.data.materials.clear()
    mesh.data.materials.append(material)
    groups = [mesh.vertex_groups.new(name=n) for n in driver.names]
    for v, g in zip(*np.nonzero(driver.weights > 0.01)):
        groups[g].add([int(v)], float(driver.weights[v, g]), "REPLACE")
    objects = [mesh]
    for part, bone in driver.bone.items():
        k = kart[part]
        d, t = weld(k["p"], k["n"], atlas(k["uv"], 1))
        o = base.blender_object(f"{title} {part}", d, t, material, scene)
        o.vertex_groups.new(name=bone).add(range(len(d["p"])), 1, "REPLACE")
        objects.append(o)
    if hasattr(driver, "extra"):
        k = driver.extra
        d, t = weld(k["p"], k["n"], atlas(k["uv"], k["atlas"]))
        o = base.blender_object(f"{title} skirt", d, t, material, scene)
        o.vertex_groups.new(name="Hips").add(range(len(d["p"])), 1, "REPLACE")
        objects.append(o)
    for o in objects:
        o.parent = arm
        o.modifiers.new("Armature", "ARMATURE").object = arm
    for n, wheel, faces, centre in wheels:
        o = base.blender_object(f"{title} wheel {n}", wheel, faces, material,
                                scene)
        o.location = centre
        o.parent = arm
    for f, D in frames.items():
        for n in names:
            b = arm.pose.bones[n]
            b.rotation_mode = "QUATERNION"
            pose = D[n] @ rest[n]
            r = rest[n]
            if parent[n]:
                up = parent[n]
                pose = np.linalg.inv(D[up] @ rest[up]) @ pose
                r = np.linalg.inv(rest[up]) @ rest[n]
            loc, q, _ = Matrix((np.linalg.inv(r) @ pose).tolist()).decompose()
            b.location, b.rotation_quaternion = loc, q
            b.keyframe_insert("location", frame=f)
            b.keyframe_insert("rotation_quaternion", frame=f)
    scene.frame_start, scene.frame_end = 0, max(frames)
    scene.render.fps = 25
    for k, v in animations.items():
        scene.timeline_markers.new(k, frame=v)
    scene.frame_set(straight)
