"""Assemble the animated Newton kart from the Meshy models, inside Blender.

    blender --background --python build_newton_kart.py

or exec() it in an open Blender: it works in its own scene "Newton" and leaves
the other scenes alone. Run "python add_hair.py newton" afterwards. Reads kart-sources/newton/meshy/{kart,driver_rigged}.glb,
writes kart-sources/newton/newton.blend and kart-sources/newton/export/*.spm.

Blender coordinates here: +X right, +Y forward, +Z up. The game uses +X right,
+Y up, +Z forward, left handed, so y and z are swapped and faces reversed.
"""

import os
import sys

import bpy
import numpy as np
from mathutils import Matrix

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "BlenderConversionScripts"))
import skinned_spm  # noqa: E402

SOURCE = os.path.join(REPO, "kart-sources", "newton")
EXPORT = os.path.join(SOURCE, "export")
TEXTURE = "newton.png"

KART_SCALE = 1.5 / 0.954
# Size of the previous Newton in game coordinates; keeps the handling.
SIZE_MIN = (-0.3699795, 0.0, -0.75)
SIZE_MAX = (0.3699795, 0.89209944, 0.75)

DRIVER_SCALE = 0.70
HIP = np.array([0, -0.33, 0.295])        # between the hip joints
ANKLE = np.array([0.060, 0.15, 0.150])   # right ankle, left is mirrored
WHEEL_SHIFT = 0.10                       # steering wheel towards the driver
GRIP_ANGLE = 15                          # degrees above three o'clock
STEER = 55                               # steering wheel angle at full lock
CURL = 0.034                             # finger curl radius, metres at 1.7 m

LEFT, STRAIGHT, RIGHT = 0, 10, 20
ANIMATIONS = {
    "left": LEFT, "straight": STRAIGHT, "right": RIGHT,
    "start-winning": 30, "start-winning-loop": 40, "end-winning": 64,
    "end-winning-straight": 74,
    "start-losing": 84, "start-losing-loop": 96, "end-losing": 136,
    "end-losing-straight": 146,
    "start-jump": 156, "start-jump-loop": 162, "end-jump": 182,
    "selection-start": 192, "selection-end": 312}


# --- small maths -----------------------------------------------------------
def unit(v):
    return np.asarray(v, float) / np.linalg.norm(v)


def rot(axis, degrees):
    return np.array(Matrix.Rotation(np.radians(degrees), 3, axis))


def frame(direction, side):
    """Orthonormal axes from a direction and a rough second direction."""
    d = unit(direction)
    s = unit(side - d * np.dot(side, d))
    return np.array([d, s, np.cross(d, s)]).T


def about(point, rotation, moved):
    """Rigid motion that rotates about point and puts it at moved."""
    m = np.eye(4)
    m[:3, :3] = rotation
    m[:3, 3] = moved - rotation @ point
    return m


def apply(m, p):
    return p @ m[:3, :3].T + m[:3, 3]


def two_bones(a, t, l1, l2, pole, name):
    d = np.linalg.norm(t - a)
    if d > 0.999 * (l1 + l2):
        print(f"WARNING {name}: target {d:.3f} beyond reach {l1 + l2:.3f}")
        d = 0.999 * (l1 + l2)
    u = unit(t - a)
    x = (d * d + l1 * l1 - l2 * l2) / (2 * d)
    p = unit(pole - u * np.dot(pole, u))
    return a + u * x + p * np.sqrt(max(l1 * l1 - x * x, 0)), a + u * d


# --- import ----------------------------------------------------------------
def new_scene():
    old = bpy.data.scenes.get("Newton")
    scene = bpy.data.scenes.new("Newton_new")
    if old:
        for o in list(old.objects):
            bpy.data.objects.remove(o)
        bpy.data.scenes.remove(old)
    scene.name = "Newton"
    bpy.context.window.scene = scene
    for a in list(bpy.data.actions):
        if a.users == 0:
            bpy.data.actions.remove(a)
    return scene


def load(name):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(
        filepath=os.path.join(SOURCE, "meshy", name + ".glb"))
    return [o for o in bpy.data.objects if o not in before]


def islands(points, faces):
    """Connected parts, ignoring uv seams. Returns a label per face."""
    _, weld = np.unique(np.round(points, 5), axis=0, return_inverse=True)
    weld = weld.reshape(-1)
    parent = np.arange(weld.max() + 1)

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i
    for a, b, c in weld[faces]:
        parent[find(a)] = find(b)
        parent[find(b)] = find(c)
    return np.array([find(weld[f[0]]) for f in faces])


def arrays(mesh):
    """Triangle corners: vertex index, position, normal, uv."""
    mesh.calc_loop_triangles()
    loops = np.array([t.loops[:] for t in mesh.loop_triangles])
    vertex = np.array([l.vertex_index for l in mesh.loops])
    normal = np.array([n.vector[:] for n in mesh.corner_normals])
    uv = np.array([u.uv[:] for u in mesh.uv_layers[0].data])
    return vertex[loops], normal[loops], uv[loops]


def split_kart(o):
    """Returns the kart's parts: body, steering wheel and four wheels."""
    m = np.array(o.matrix_world)
    p = apply(m, np.array([v.co[:] for v in o.data.vertices]))
    vertex, normal, uv = arrays(o.data)
    normal = normal @ m[:3, :3].T
    label = islands(p, vertex)

    # Lengthen the seat: Newton sits closer to the steering wheel.
    seat = ((p[:, 0] > 0.235) & (p[:, 0] < 0.262) & (p[:, 2] > -0.12)
            & (p[:, 2] < -0.015) & (abs(p[:, 1]) < 0.1))
    print("seat front vertices", seat.sum())
    p[seat, 0] -= 0.15

    turn = np.array([[0, 1, 0], [-1, 0, 0], [0, 0, 1.0]])
    p = (p + (0.002, 0, 0.159)) @ turn.T * KART_SCALE
    normal = normal @ turn.T
    parts = {"body": np.zeros(len(vertex), bool)}
    for i in np.unique(label):
        faces = label == i
        q = p[vertex[faces]].reshape(-1, 3)
        low, high = q.min(0), q.max(0)
        if high[2] < 0.26 and high[2] - low[2] > 0.2:
            name = ("front-" if low[1] > 0 else "rear-") + (
                "right" if low[0] > 0 else "left")
            # The axle stays with the wheel: the game moves the wheels with the
            # suspension and keeps them level while the body leans. Make the
            # front ones longer, so that they stay in the body when steering.
            inner = np.unique(vertex[faces])
            inner = inner[abs(p[inner, 0]) < 0.17]
            if low[1] > 0:
                p[inner, 0] -= np.sign(p[inner, 0]) * 0.03
            parts[name] = faces
        elif high[2] > 0.45 and faces.sum() > 600:
            parts["steering"] = faces
        else:
            parts["body"] |= faces
    print({k: int(v.sum()) for k, v in parts.items()})
    assert len(parts) == 6
    return {k: dict(p=p[vertex[f]].copy(), n=normal[f], uv=uv[f])
            for k, f in parts.items()}


def steering_geometry(part):
    """Move the wheel towards the driver. Returns centre, axis, radius."""
    q = part["p"].reshape(-1, 3)
    axis = unit([0, -0.861, 0.509])
    middle = q.mean(0)
    for _ in range(5):
        d = q - middle
        r = np.linalg.norm(d - np.outer(d @ axis, axis), axis=1)
        rim = q[r > 0.85 * r.max()]
        middle = (rim.min(0) + rim.max(0)) / 2
    t = (q - middle) @ axis
    base = t.min()
    move = np.clip((t - base) / (-0.02 - base), 0, 1) * WHEEL_SHIFT
    q += np.outer(move, axis)
    part["p"] = q.reshape(-1, 3, 3)
    middle = middle + axis * WHEEL_SHIFT
    d = rim + axis * WHEEL_SHIFT - middle
    radius = np.linalg.norm(d - np.outer(d @ axis, axis), axis=1)
    print("steering wheel centre", middle.round(3), "radius",
          radius.min().round(3), radius.max().round(3))
    return middle, axis, (radius.min() + radius.max()) / 2


def curl_fingers(p):
    """Bend the straight fingers of the T-pose hands (palms down) around a
    bar below the knuckles. Returns the centre of that bar per side."""
    centres = {}
    for name, side in (("Left", 1), ("Right", -1)):
        x = p[:, 0] * side
        tips = x > 0.75
        z0, y0 = np.median(p[tips, 2]), np.median(p[tips, 1])
        knuckle = 0.722
        bend = x > knuckle
        angle = (x[bend] - knuckle) / CURL
        radius = CURL + p[bend, 2] - z0
        p[bend, 0] = side * (knuckle + radius * np.sin(angle))
        p[bend, 2] = z0 - CURL + radius * np.cos(angle)
        centres[name] = np.array([side * knuckle, y0, z0 - CURL])
    return centres


# --- the rig ---------------------------------------------------------------
class Rig:
    def __init__(self, driver_parts, steering):
        arm = next(o for o in driver_parts if o.type == "ARMATURE")
        mesh = next(o for o in driver_parts if o.type == "MESH"
                    and o.vertex_groups)
        for o in driver_parts:
            if o not in (arm, mesh):
                bpy.data.objects.remove(o)
        arm.animation_data_clear()
        for b in arm.pose.bones:
            b.matrix_basis = Matrix()
        self.arm, self.mesh = arm, mesh
        self.centre, self.axis, self.radius = steering
        self.uv_corner = arrays(mesh.data)

        w = np.array(arm.matrix_world)
        p = apply(np.array(mesh.matrix_world),
                  np.array([v.co[:] for v in mesh.data.vertices]))
        grip = curl_fingers(p)
        heads = {b.name: apply(w, np.array(b.head_local))
                 for b in arm.data.bones}
        middle = (heads["LeftUpLeg"] + heads["RightUpLeg"]) / 2
        place = np.eye(4)
        place[:3, :3] = np.diag([-1, -1, 1]) * DRIVER_SCALE
        place[:3, 3] = HIP - place[:3, :3] @ middle
        self.p = apply(place, p)
        self.grip = {k: apply(place, v) for k, v in grip.items()}

        # Everything into the kart's space, with identity object transforms
        mesh.parent = None
        mesh.modifiers.clear()
        mesh.matrix_world = Matrix()
        arm.data.transform(Matrix(place @ w))
        arm.matrix_world = Matrix()
        for v, co in zip(mesh.data.vertices, self.p):
            v.co = co
        self.tidy_bones()
        self.rest = {b.name: np.array(b.matrix_local) for b in arm.data.bones}
        self.head = {k: m[:3, 3].copy() for k, m in self.rest.items()}
        self.names = [b.name for b in arm.data.bones]
        self.parent = {b.name: b.parent.name if b.parent else None
                       for b in arm.data.bones}

        groups = [g.name for g in mesh.vertex_groups]
        self.weights = np.zeros((len(self.p), len(self.names)))
        for v in mesh.data.vertices:
            for g in v.groups:
                name = groups[g.group]
                name = "Head" if name in ("headfront", "head_end") else name
                self.weights[v.index, self.names.index(name)] += g.weight
        self.weights /= self.weights.sum(1, keepdims=True)

    def tidy_bones(self):
        """Short bones, plus one for the kart and one for its wheel."""
        bpy.context.view_layer.objects.active = self.arm
        bpy.ops.object.mode_set(mode="EDIT")
        bones = self.arm.data.edit_bones
        for name in ("headfront", "head_end"):
            bones.remove(bones[name])
        for b in bones:
            b.use_connect = False
            b.length = 0.05
        kart = bones.new("Kart")
        kart.head, kart.tail = (0, 0, 0), (0, 0.2, 0)
        wheel = bones.new("SteeringWheel")
        wheel.head = self.centre
        wheel.tail = self.centre + self.axis * 0.1
        wheel.parent = bones["Hips"].parent = kart
        bpy.ops.object.mode_set(mode="OBJECT")
        self.arm.show_in_front = True

    def solve(self, steer=0, pitch=0, roll=0, twist=0, nod=0, turn=0, tilt=0,
              left=0, right=0, lift=0.0, spread=0.0,
              pump=0.0, wave=0.0, shrug=0.0):
        """steer -1 left .. 1 right. pitch, roll, twist: torso, nod, turn,
        tilt: head, in degrees; positive is forward, to the right.
        left, right: 0 hand on the wheel .. 1 fist in the air. pump raises
        the right hand and lowers the left, wave swings them sideways."""
        D = {"Kart": np.eye(4)}
        head = self.head

        def move(name, rotation, to=None):
            if to is None:
                to = apply(D[self.parent[name]], head[name])
            D[name] = about(head[name], rotation, to)

        def orient(forward, sideways, turned):
            return (rot("Z", -turned) @ rot("Y", sideways)
                    @ rot("X", -forward))

        # Seen by the driver, turning right is clockwise.
        move("SteeringWheel", np.array(Matrix.Rotation(
            np.radians(-STEER * steer), 3, self.axis.tolist())))
        torso = (6 + pitch, roll, twist)
        move("Hips", orient(-8, 0, 0))
        for i, name in enumerate(("Spine02", "Spine01", "Spine")):
            f = (i + 1) / 3
            move(name, orient(*(np.array((-8, 0, 0)) * (1 - f)
                                + np.array(torso) * f)))
        look = np.array((nod, tilt, turn), float)
        move("neck", orient(*(np.array(torso) + look) / 2))
        move("Head", orient(*look))

        for side, s, raised in (("Left", -1, left), ("Right", 1, right)):
            # Legs
            ankle = ANKLE * (s, 1, 1)
            a, b, c = (side + n for n in ("UpLeg", "Leg", "Foot"))
            hip = apply(D["Hips"], head[a])
            l1 = np.linalg.norm(head[b] - head[a])
            l2 = np.linalg.norm(head[c] - head[b])
            pole = np.array([0.25 * s, 0, 1.0])
            knee, end = two_bones(hip, ankle, l1, l2, pole, a)
            front = np.array([0, 1.0, 0])
            move(a, frame(knee - hip, pole)
                 @ frame(head[b] - head[a], front).T, hip)
            move(b, frame(end - knee, pole)
                 @ frame(head[c] - head[b], front).T, knee)
            move(c, orient(-35, 0, 0), end)
            D[side + "ToeBase"] = D[c]

            # Arms. The hand first: along, palm.
            move(side + "Shoulder", D["Spine"][:3, :3] @ rot("Z", 8 * s)
                 @ rot("Y", -s * (shrug + 14 * raised)))
            a, b, c = (side + n for n in ("Arm", "ForeArm", "Hand"))
            shoulder = apply(D[side + "Shoulder"], head[a])
            up = np.cross([1.0, 0, 0], -self.axis)
            up = unit(up if up[2] > 0 else -up)
            t = np.radians(GRIP_ANGLE)
            out = np.array([s * np.cos(t), 0, 0]) + up * np.sin(t)
            point = self.centre + out * self.radius
            turned = D["SteeringWheel"]
            point = apply(turned, point)
            out = turned[:3, :3] @ out
            along = -self.axis * 0.85 - out * 0.35 + (0, 0, 0.35)
            palm = -out
            air = shoulder + np.array(
                [s * (0.05 + spread) + wave, 0.07, 0.19 + lift + s * pump])
            point = point * (1 - raised) + air * raised
            # Swing the hand out on its way, clear of the steering wheel
            point += np.array([s * 0.05, -0.05, 0]) * np.sin(np.pi * raised)
            along = unit(along) * (1 - raised) + np.array(
                [s * 0.1 + wave * 6, 0.1, 1.0]) * raised
            palm = palm * (1 - raised) + np.array([-s * 0.6, 0.8, 0]) * raised
            hand = frame(along, palm) @ frame([s, 0, 0], np.array(
                [0, 0, -1.0])).T
            wrist = point - hand @ (self.grip[side] - head[c])
            pole = (np.array([0.75 * s, -0.25, -1.0]) * (1 - raised)
                    + np.array([1.0 * s, -0.1, -0.5]) * raised)
            l1 = np.linalg.norm(head[b] - head[a])
            l2 = np.linalg.norm(head[c] - head[b])
            elbow, end = two_bones(shoulder, wrist, l1, l2, pole, a)
            back = np.array([0, -1.0, 0])
            move(a, frame(elbow - shoulder, pole)
                 @ frame(head[b] - head[a], back).T, shoulder)
            # Half of the wrist's twist goes into the forearm
            fore = frame(end - elbow, pole) @ frame(head[c] - head[b], back).T
            twisted = frame(end - elbow, palm) @ frame(
                head[c] - head[b], np.array([0, 0, -1.0])).T
            q = Matrix(fore.tolist()).to_quaternion().slerp(
                Matrix(twisted.tolist()).to_quaternion(), 0.5)
            move(b, np.array(q.to_matrix()), elbow)
            move(c, hand, end)
        return D

    def key(self, number, D):
        """Store the pose on the Blender armature."""
        for name in self.names:
            b = self.arm.pose.bones[name]
            b.rotation_mode = "QUATERNION"
            m = np.linalg.inv(self.rest[name]) @ D[name] @ self.rest[name]
            if self.parent[name]:
                up = self.parent[name]
                # basis = rest_rel^-1 * pose_rel
                rel = np.linalg.inv(self.rest[up]) @ self.rest[name]
                pose = np.linalg.inv(D[up] @ self.rest[up]) @ (
                    D[name] @ self.rest[name])
                m = np.linalg.inv(rel) @ pose
            loc, q, _ = Matrix(m.tolist()).decompose()
            b.location, b.rotation_quaternion = loc, q
            b.keyframe_insert("location", frame=number)
            b.keyframe_insert("rotation_quaternion", frame=number)


def timeline():
    """Pose parameters per frame."""
    def ease(x):
        return x * x * (3 - 2 * x)

    def mix(a, b, f):
        return {k: a.get(k, 0) * (1 - f) + b.get(k, 0) * f
                for k in set(a) | set(b)}
    a = ANIMATIONS
    out = {}

    def corner(s):
        """Lean into the corner; the head leads and looks towards the exit."""
        lead = np.sin(s * np.pi / 2)
        return dict(steer=s, roll=10 * s, twist=9 * s, turn=30 * lead,
                    tilt=7 * s, pitch=3 * abs(s), nod=4 * abs(lead))
    for f in range(LEFT, RIGHT + 1):
        out[f] = corner((f - STRAIGHT) / 10)

    def cheer(phase):
        b = np.sin(2 * np.pi * phase)
        c = np.sin(4 * np.pi * phase)
        return dict(left=1, right=1, pitch=-9 + 3 * b, roll=6 * b, nod=-12,
                    pump=0.055 * c, tilt=6 * b, turn=12 * b, spread=0.04)

    def mourn(phase):
        b = np.sin(4 * np.pi * phase)
        c = np.sin(2 * np.pi * phase)
        return dict(pitch=14 + 2 * c, nod=36 + 3 * c, turn=20 * b,
                    twist=3 * b, shrug=-6)

    def air(phase):
        b = np.sin(2 * np.pi * phase)
        return dict(pitch=-9, nod=14 + 3 * b, shrug=12, roll=3 * b,
                    steer=0.12 * b, tilt=-2 * b)

    a = ANIMATIONS
    start, loop, end = a["start-jump"], a["start-jump-loop"], a["end-jump"]
    for f in range(start, loop):
        out[f] = mix({}, air(0), ease((f - start) / (loop - start)))
    for f in range(loop, end + 1):
        out[f] = air((f - loop) / (end - loop))

    # Kart selection: try the wheel both ways, then a wave. Loops.
    start, end = a["selection-start"], a["selection-end"]
    for f in range(start, end + 1):
        t = (f - start) / (end - start)
        if t < 0.55:
            u = t / 0.55
            out[f] = corner(np.sin(2 * np.pi * u) * np.sin(np.pi * u) ** 0.5)
        else:
            u = (t - 0.55) / 0.45
            up = ease(min(1, u / 0.25, (1 - u) / 0.25))
            greet = dict(right=1, turn=8, nod=-4, tilt=5, roll=-3, lift=0.02,
                         wave=0.035 * np.sin(2 * np.pi * 3 * u))
            out[f] = mix({}, greet, up)
    for start, loop, end, last, pose, turns in (
            ("start-winning", "start-winning-loop", "end-winning",
             "end-winning-straight", cheer, 1),
            ("start-losing", "start-losing-loop", "end-losing",
             "end-losing-straight", mourn, 1)):
        for f in range(a[start], a[loop], 1):
            t = (f - a[start]) / (a[loop] - a[start])
            out[f] = mix({}, pose(0), ease(t))
        for f in range(a[loop], a[end] + 1):
            out[f] = pose(turns * (f - a[loop]) / (a[end] - a[loop]))
        for f in range(a[end] + 1, a[last] + 1):
            t = (f - a[end]) / (a[last] - a[end])
            out[f] = mix(pose(0), {}, ease(t))
    return out


# --- export ----------------------------------------------------------------
SWAP = np.array([[1, 0, 0, 0], [0, 0, 1, 0], [0, 1, 0, 0], [0, 0, 0, 1.0]])


def atlas(uv, half):
    """Texture: driver in the left half, kart in the right. Game v is down."""
    return np.stack([(np.clip(uv[..., 0], 0, 1) + half) / 2,
                     1 - uv[..., 1]], -1)


def weld(p, n, uv, j=None, w=None):
    """Corner arrays [t, 3, ..] in Blender space to an indexed game mesh."""
    p, n = p.reshape(-1, 3)[:, [0, 2, 1]], n.reshape(-1, 3)[:, [0, 2, 1]]
    n = n / np.linalg.norm(n, axis=1, keepdims=True)
    uv = uv.reshape(-1, 2)
    keys = np.hstack([p.round(6), n.round(3), uv.round(6)] + (
        [] if j is None else [j, w.round(5)]))
    _, first, index = np.unique(keys, axis=0, return_index=True,
                                return_inverse=True)
    triangles = index.reshape(-1, 3)[:, ::-1]
    keep = ((triangles[:, 0] != triangles[:, 1])
            & (triangles[:, 1] != triangles[:, 2])
            & (triangles[:, 0] != triangles[:, 2]))
    out = dict(p=p[first], n=n[first], uv=uv[first])
    if j is not None:
        out.update(j=j[first], w=w[first])
    return out, triangles[keep]


def refine_wheel(corners, longest=0.035):
    """True up a wheel, corners [t, 3, 8] in game space, and split its long
    edges: evenly spaced vertices, which a shader can bend smoothly."""
    r = np.hypot(corners[..., 1], corners[..., 2])
    tyre = corners[r > 0.8 * r.max()]
    y, z = abs(tyre[:, 1]).max(), abs(tyre[:, 2]).max()
    radius = (y + z) / 2
    corners[..., 1] *= radius / y
    corners[..., 2] *= radius / z

    def middle(a, b):
        m = (a + b) / 2
        ra, rb = np.hypot(*a[1:3]), np.hypot(*b[1:3])
        # Only along a short arc: an edge across the wheel stays straight
        if (min(ra, rb) > 0.3 * radius and abs(ra - rb) < 0.1 * radius
                and np.dot(a[1:3], b[1:3]) > 0.7 * ra * rb):
            m[1:3] *= (ra + rb) / 2 / np.hypot(*m[1:3])   # stay round
        return m

    def near(a, b):
        # The axle, close to the axis, needs no more vertices
        return max(np.hypot(*a[1:3]), np.hypot(*b[1:3])) < 0.2 * radius
    return split_long(corners, longest, middle, near)


def split_long(corners, longest, middle=lambda a, b: (a + b) / 2,
               skip=lambda a, b: False):
    """Split edges longer than that, without gaps between neighbours."""
    todo, done = [t for t in corners], []
    while todo:
        t = todo.pop()
        length = [np.linalg.norm((t[i] - t[i - 2])[:3]) for i in range(3)]
        cut = [i for i in range(3) if length[i] > longest
               and not skip(t[i], t[i - 2])]
        if not cut:
            done.append(t)
            continue
        i = max(cut, key=lambda k: round(length[k], 6))
        a, b, c = t[i], t[i - 2], t[i - 1]
        m = middle(a, b)
        todo += [np.array([a, m, c]), np.array([m, b, c])]
    return np.array(done)


def write_wheel(path, data, triangles):
    from split_kart_wheels import write_spm
    corners = np.hstack([data["p"], data["n"], data["uv"]])[triangles]
    write_spm(path, corners, TEXTURE)


def blender_object(name, data, triangles, material, scene):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(data["p"][:, [0, 2, 1]].tolist(), [],
                     triangles[:, ::-1].tolist())
    layer = mesh.uv_layers.new(name="UV")
    for l in mesh.loops:
        u, v = data["uv"][l.vertex_index]
        layer.data[l.index].uv = (u, 1 - v)
    mesh.materials.append(material)
    mesh.normals_split_custom_set_from_vertices(
        data["n"][:, [0, 2, 1]].tolist())
    o = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(o)
    return o


def make_material():
    m = bpy.data.materials.new("Newton")
    m.use_nodes = True
    nodes = m.node_tree.nodes
    shader = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
    shader.inputs["Roughness"].default_value = 0.7
    image = nodes.new("ShaderNodeTexImage")
    image.image = bpy.data.images.load(os.path.join(EXPORT, TEXTURE),
                                       check_existing=True)
    image.image.reload()
    m.node_tree.links.new(image.outputs[0], shader.inputs["Base Color"])
    return m


def main():
    os.makedirs(EXPORT, exist_ok=True)
    scene = new_scene()
    kart_objects = load("kart")
    kart = split_kart(next(o for o in kart_objects if o.type == "MESH"))
    for o in kart_objects:
        bpy.data.objects.remove(o)
    steering = steering_geometry(kart["steering"])
    # The game displaces every vertex for its relativistic view. Large
    # triangles would stay flat, and let the axles through the nose.
    k = split_long(np.concatenate([kart["body"][x] for x in ("p", "n", "uv")],
                                  -1), 0.08)
    kart["body"] = dict(p=k[..., :3], n=k[..., 3:6], uv=k[..., 6:])
    rig = Rig(load("driver_rigged"), steering)
    material = make_material()
    frames = {f: rig.solve(**k) for f, k in timeline().items()}

    # Game skeleton: sorted so that parents come first
    names = sorted(rig.names, key=lambda n: 0 if n == "Kart" else 1)
    parents = [names.index(rig.parent[n]) if rig.parent[n] else -1
               for n in names]
    local = {}
    for f, D in frames.items():
        # Bones with the axes of the kart, as in build_kart.py: the game turns
        # the head in these
        world = {n: SWAP @ D[n] @ Matrix.Translation(rig.head[n].tolist())
                 @ SWAP for n in names}
        local[f] = np.array([skinned_spm.decompose(
            np.linalg.inv(world[rig.parent[n]]) @ world[n]
            if rig.parent[n] else world[n]) for n in names])

    # The driver, in the straight pose
    D = frames[STRAIGHT]
    all_d = np.array([D[n] for n in rig.names])
    w4 = np.argsort(-rig.weights, axis=1)[:, :4]
    w = np.take_along_axis(rig.weights, w4, 1)
    w[w < 0.01] = 0
    w /= w.sum(1, keepdims=True)
    skin = np.einsum("vk,vkab->vab", w, all_d[w4])
    posed = np.einsum("vab,vb->va", skin[:, :3, :3], rig.p) + skin[:, :3, 3]
    vertex, normal, uv = rig.uv_corner
    normal = normal * (-1, -1, 1)        # the driver was turned round
    normal = np.einsum("tcab,tcb->tca", skin[vertex][..., :3, :3], normal)
    joint = np.array([names.index(n) for n in rig.names])[w4]
    parts = [(posed[vertex], normal, atlas(uv, 0),
              joint[vertex].reshape(-1, 4), w[vertex].reshape(-1, 4))]
    print("driver", posed.min(0).round(3), posed.max(0).round(3))

    # The kart, one joint per part
    for name, bone in (("body", "Kart"), ("steering", "SteeringWheel")):
        k = kart[name]
        count = k["p"].shape[0] * 3
        parts.append((k["p"], k["n"], atlas(k["uv"], 1),
                      np.tile([names.index(bone), 0, 0, 0], (count, 1)),
                      np.tile([1.0, 0, 0, 0], (count, 1))))
        print(name, k["p"].min((0, 1)).round(3), k["p"].max((0, 1)).round(3))
    data, triangles = weld(*(np.concatenate(
        [x.reshape(-1, x.shape[-1]) for x in column])
        for column in zip(*parts)))

    # Keep the size, and with it the handling, of the previous kart
    low, high = data["p"].min(0), data["p"].max(0)
    print("size", low.round(4), high.round(4))
    if (low < np.array(SIZE_MIN) - 1e-4).any() or (
            high > np.array(SIZE_MAX) + 1e-4).any():
        print("WARNING: larger than the previous kart")
    count = len(data["p"])
    for key, extra in (("p", [SIZE_MIN, SIZE_MAX]), ("n", [[0, 1, 0]] * 2),
                       ("uv", [[0.75, 0.5]] * 2), ("j", [[0] * 4] * 2),
                       ("w", [[1, 0, 0, 0]] * 2)):
        data[key] = np.concatenate([data[key], np.array(extra, float)])
    data["j"] = data["j"].astype(int)
    game_triangles = np.concatenate([triangles, [[count] * 3,
                                                 [count + 1] * 3]])
    armature = dict(names=names, parents=parents, bind=STRAIGHT, frames=local)
    skinned_spm.write(os.path.join(EXPORT, "newton.spm"),
                      [(0, data, game_triangles)], [TEXTURE], armature)
    print("newton.spm", len(data["p"]), "vertices", len(game_triangles),
          "triangles", len(names), "joints", len(local), "stored frames")

    # Wheels
    lines = []
    for name in ("front-right", "front-left", "rear-right", "rear-left"):
        k = kart[name]
        q = k["p"].reshape(-1, 3)
        r = np.hypot(q[:, 1] - (q[:, 1].min() + q[:, 1].max()) / 2,
                     q[:, 2] - (q[:, 2].min() + q[:, 2].max()) / 2)
        tyre = q[r > 0.8 * r.max()]
        centre = (tyre.min(0) + tyre.max(0)) / 2
        wheel, faces = weld(k["p"] - centre, k["n"], atlas(k["uv"], 1))
        corners = refine_wheel(np.hstack(
            [wheel["p"], wheel["n"], wheel["uv"]])[faces])
        flat = corners[:, ::-1].reshape(-1, 8)
        wheel, faces = weld(flat[:, [0, 2, 1]].reshape(-1, 3, 3),
                            flat[:, [3, 5, 4]], flat[:, 6:])
        q = wheel["p"]
        print(name, len(q), "vertices", len(faces), "triangles, half size",
              abs(q[:, 1:]).max(0).round(4))
        write_wheel(os.path.join(EXPORT, f"wheel-{name}.spm"), wheel, faces)
        lines.append(f'    <{name} position="{centre[0]:.4f} {centre[2]:.4f} '
                     f'{centre[1]:.4f}" min-suspension="-0.025" '
                     f'max-suspension="0.02" model="wheel-{name}.spm" />')
        o = blender_object("Wheel " + name, wheel, faces, material, scene)
        o.location = centre
        o.parent = rig.arm
    print("\n".join(lines))
    print("    <animations " + " ".join(
        f'{k}="{v}"' for k, v in ANIMATIONS.items()) + " />")

    # The same in Blender: rest pose mesh, armature and keys
    rig.mesh.name = "Newton driver"
    layer = rig.mesh.data.uv_layers[0]
    for u in layer.data:
        u.uv = (u.uv[0] / 2, u.uv[1])
    rig.mesh.data.materials.clear()
    rig.mesh.data.materials.append(material)
    group = {g.name: g for g in rig.mesh.vertex_groups}
    for name in ("headfront", "head_end"):
        if name in group:
            for v in rig.mesh.data.vertices:
                for g in v.groups:
                    if g.group == group[name].index:
                        group["Head"].add([v.index], g.weight, "ADD")
            rig.mesh.vertex_groups.remove(group[name])
    objects = [rig.mesh]
    for name, bone in (("body", "Kart"), ("steering", "SteeringWheel")):
        k = kart[name]
        d, t = weld(k["p"], k["n"], atlas(k["uv"], 1))
        o = blender_object("Kart " + name, d, t, material, scene)
        o.vertex_groups.new(name=bone).add(range(len(d["p"])), 1, "REPLACE")
        objects.append(o)
    for o in objects:
        o.parent = rig.arm
        o.modifiers.new("Armature", "ARMATURE").object = rig.arm
    for f, D in frames.items():
        rig.key(f, D)
    scene.frame_start, scene.frame_end = 0, max(frames)
    scene.render.fps = 25
    for k, v in ANIMATIONS.items():
        scene.timeline_markers.new(k, frame=v)
    scene.frame_set(STRAIGHT)
    bpy.data.libraries.write(os.path.join(SOURCE, "newton.blend"), {scene},
                             fake_user=True, compress=True)


if __name__ == "__main__":
    main()
