"""Pose the skinned armature from world-space landmarks and convert to FK keys.

The animator works in ground coordinates. This keeps each support paw planted
while the pelvis, shoulders, neck and head describe independent overlapping arcs.
"""

from dataclasses import dataclass
from mathutils import Euler
from math import radians, tau, pi, sin, cos, sqrt
from anatomy import *


def rot(x=0, y=0, z=0):
    return Euler(tuple(radians(a) for a in (x, y, z)), "XYZ").to_quaternion()


def ease(a, b, t):
    return cubic(clamp((t - a) / (b - a)))


def bezier_path(points, n=NTAIL):
    # Equal arc length samples prevent a changing tip from collapsing a joint.
    points = [V(v) for v in points]
    dense = [curve(points, i / 12) for i in range((len(points) - 1) * 12 + 1)]
    ds = [0.0]
    for a, b in zip(dense, dense[1:]):
        ds.append(ds[-1] + (b - a).length)
    output = [points[0].copy()]
    j = 1
    for i in range(1, n + 1):
        t = ds[-1] * i / n
        while j < len(ds) - 1 and ds[j] < t:
            j += 1
        output.append(mix(dense[j - 1], dense[j], (t - ds[j - 1]) / max(1e-5, ds[j] - ds[j - 1])))
    return output


def tail_shape(key):
    return bezier_path(
        [(0, 0, 0)]
        + {
            "flag": [
                (0.058, 0.333, 0.167),
                (0.091, 0.558, 0.436),
                (0.111, 0.709, 0.77),
                (0.142, 0.77, 1.067),
                (0.099, 0.779, 1.368),
                (-0.014, 0.717, 1.647),
            ],
            "alert": [
                (0.175, 0.316, 0.167),
                (0.273, 0.458, 0.502),
                (0.258, 0.511, 0.853),
                (0.143, 0.463, 1.183),
                (-0.123, 0.353, 1.333),
                (-0.375, 0.304, 1.281),
            ],
            "walk": [
                (0.120, 0.344, 0.126),
                (0.241, 0.594, 0.40),
                (0.307, 0.759, 0.786),
                (0.273, 0.755, 1.125),
                (0.10, 0.598, 1.303),
                (-0.095, 0.421, 1.279),
            ],
            "sprint": [
                (0.016, 0.362, 0.038),
                (0.115, 0.707, 0.128),
                (0.265, 0.963, 0.315),
                (0.456, 1.077, 0.586),
                (0.706, 0.991, 0.772),
                (0.876, 0.84, 0.767),
            ],
            "swish": [
                (0.240, 0.264, 0.046),
                (0.601, 0.415, 0.110),
                (0.927, 0.435, 0.167),
                (1.28, 0.348, 0.253),
                (1.462, 0.121, 0.493),
                (1.484, -0.182, 0.575),
            ],
            "sit": [
                (0.178, 0.263, -0.134),
                (0.353, 0.505, -0.239),
                (0.625, 0.677, -0.262),
                (0.945, 0.753, -0.268),
                (1.255, 0.691, -0.276),
                (1.525, 0.594, -0.264),
                (1.71, 0.634, -0.241),
            ],
            "bed": [
                (0.219, 0.259, -0.108),
                (0.535, 0.264, -0.219),
                (0.81, 0.102, -0.235),
                (0.934, -0.268, -0.26),
                (0.863, -0.672, -0.244),
                (0.686, -0.949, -0.218),
                (0.426, -1.047, -0.178),
            ],
            "curl": [
                (0.305, 0.117, -0.05),
                (0.556, -0.033, -0.108),
                (0.674, -0.412, -0.166),
                (0.607, -0.941, -0.17),
                (0.287, -1.383, -0.159),
                (-0.131, -1.630, -0.133),
                (-0.507, -1.552, -0.105),
                (-0.701, -1.306, -0.052),
            ],
            "round": [
                (0.286, 0.138, -0.105),
                (0.604, 0.047, -0.189),
                (0.891, -0.160, -0.232),
                (0.956, -0.573, -0.236),
                (0.860, -0.995, -0.232),
                (0.685, -1.371, -0.201),
                (0.464, -1.561, -0.161),
                (0.278, -1.573, -0.113),
            ],
            "bow": [
                (0.164, 0.268, 0.193),
                (0.165, 0.472, 0.464),
                (0.138, 0.609, 0.724),
                (-0.076, 0.606, 0.897),
                (-0.349, 0.438, 1.042),
                (-0.581, 0.385, 1.04),
            ],
            "tuck": [
                (0.218, 0.199, 0.093),
                (0.489, 0.206, 0.224),
                (0.673, 0.026, 0.278),
                (0.72, -0.345, 0.238),
                (0.59, -0.675, 0.18),
                (0.386, -0.945, 0.109),
                (0.21, -1.076, -0.09),
            ],
            "ball": [
                (0.085, -0.020, -0.270),
                (0.140, -0.230, -0.520),
                (0.170, -0.520, -0.625),
                (0.155, -0.800, -0.585),
                (0.120, -1.010, -0.430),
            ],
            # Flat along the floor behind him while he is on his back.
            "flat": [
                (0.010, 0.250, 0.120),
                (0.035, 0.520, 0.215),
                (0.070, 0.790, 0.245),
                (0.085, 1.050, 0.240),
                (0.070, 1.290, 0.215),
                (0.030, 1.500, 0.160),
            ],
            # Flung out by a fast turn to the left, and left behind by it.
            "fling": [
                (0.090, 0.330, 0.060),
                (0.280, 0.660, 0.135),
                (0.560, 0.930, 0.235),
                (0.890, 1.100, 0.350),
                (1.230, 1.150, 0.480),
                (1.520, 1.060, 0.640),
            ],
            # Carried on past him when the turn stops.
            "whip": [
                (-0.070, 0.330, 0.110),
                (-0.240, 0.590, 0.330),
                (-0.440, 0.740, 0.620),
                (-0.620, 0.740, 0.940),
                (-0.700, 0.580, 1.240),
                (-0.640, 0.330, 1.440),
            ],
            # Straight out and up, for balance.
            "pole": [
                (0.010, 0.260, 0.190),
                (0.020, 0.500, 0.430),
                (0.020, 0.720, 0.700),
                (0.010, 0.920, 0.980),
                (-0.010, 1.100, 1.270),
                (-0.030, 1.260, 1.560),
            ],
        }[key]
    )


TEMPLATES = {
    k: tail_shape(k)
    for k in ("flag", "alert", "walk", "sprint", "swish", "sit", "bed", "curl", "round", "bow", "tuck", "ball", "flat", "fling", "whip", "pole")
}


class Pose:
    def __init__(self):
        self.hip = HIP.copy()
        self.chest = CHEST.copy()
        self.head = HEAD.copy()
        self.back = V((0, 0, 0))
        self.face = V((-4, -2, -5))  # pitch, cant, yaw
        self.bodyTwist = 0.0
        self.haunchTwist = 0.0
        self.ears = {s: V((0, 2 * s, 0)) for s, _ in SIDES}
        self.blink = {s: 0.0 for s, _ in SIDES}
        self.gaze = V((0, 0, 0))  # horizontal, vertical, dilation
        self.jaw = 0.0
        self.squeeze = 0.0
        self.tail = TEMPLATES["flag"].copy()
        self.tailRoot = TAIL - HIP
        self.paws = {}
        self.toes = {}
        self.elbows = {}
        self.shoulders = {}
        self.knees = {}
        self.hocks = {}
        self.thighs = {}
        for s, _ in SIDES:
            f, h = legs(s)
            self.elbows[s] = f[1]
            self.shoulders[s] = f[0]
            self.knees[s] = h[1]
            self.hocks[s] = h[2]
            self.thighs[s] = h[0]
            for i, l in enumerate((f, h)):
                self.paws[s, i] = l[-1]
                self.toes[s, i] = V((0, 0, 0))
        self.offset = V((0, 0, 0))
        self.pivot = V((0, 0, 0))
        self.turn = V((0, 0, 0))

    def lids(self, value):
        for s, _ in SIDES:
            self.blink[s] = value

    def tailTo(self, key, f=1):
        self.tail = [mix(a, b, f) for a, b in zip(self.tail, TEMPLATES[key])]

    def sway(self, time, amount=1.0, rise=0.0):
        self.tail = [
            v
            + V(
                (
                    0.085 * sin(time - 1.98 * u) + 0.039 * sin(2 * time - 2.7 * u),
                    0.176 * sin(time + 0.8 - 1.83 * u),
                    0.086 * cos(time - 2.72 * u) + rise,
                )
            )
            * u
            * u
            * amount
            for j, v in enumerate(self.tail)
            for u in [j / NTAIL]
        ]

    def plant(self, s, fore, tip, angles=(0, 0, 0), bend=None, hock=None):
        """Position wrists, elbows, knees and hocks without changing the root."""
        i = 0 if fore else 1
        tip = V(tip)
        self.paws[s, i] = tip
        self.toes[s, i] = V(angles)
        if fore:
            anchor = self.shoulders[s]
            self.elbows[s] = (
                V(bend) if bend is not None else mix(anchor, tip, 0.485) + V((s * 0.006, 0.114, -0.012))
            )
        else:
            hip = self.thighs[s]
            self.knees[s] = (
                V(bend) if bend is not None else mix(hip, tip, 0.454) + V((s * 0.031, -0.201, 0.012))
            )
            self.hocks[s] = V(hock) if hock is not None else mix(hip, tip, 0.785) + V((s * 0.01, 0.13, 0.0))

    def attach(self):
        for s, _ in SIDES:
            self.shoulders[s] = self.chest + rot(0, self.bodyTwist, 0) @ (legs(s)[0][0] - CHEST)
            self.thighs[s] = self.hip + rot(0, self.haunchTwist, 0) @ (legs(s)[1][0] - HIP)

    def blend(self, other, a):
        for name, x in vars(self).items():
            y = getattr(other, name)
            if isinstance(x, dict):
                z = {k: mix(x[k], y[k], a) for k in x}
            elif isinstance(x, list):
                z = [mix(u, v, a) for u, v in zip(x, y)]
            else:
                z = mix(x, y, a)
            setattr(self, name, z)
        return self


def transforms(p, rig):
    """Desired bone matrices in armature space; a unit diagonal is the rest pose."""
    result = {}
    bones = rig.data.bones
    global_transform = (
        M.Translation(p.offset + p.pivot) @ rot(*p.turn).to_matrix().to_4x4() @ M.Translation(-p.pivot)
    )

    def place(name, point, q=None, scale=(1.0, 1.0, 1.0)):
        b = bones[name]
        axis = b.matrix_local.to_3x3()
        if q:
            axis = q.to_matrix() @ axis
        result[name] = global_transform @ M.Translation(point) @ axis.to_4x4() @ M.Diagonal((*scale, 1.0))

    def reach(name, a, b, fat=0.23):
        bone = bones[name]
        limb = b - a
        q = (bone.tail_local - bone.head_local).rotation_difference(limb)
        length = clamp(limb.length / bone.length, 0.32, 2.75)
        w = clamp(length ** (-fat), 0.81, 1.20)
        place(name, a, q, (w, length, w))

    place("Root", ORIGIN)
    # Independent spine bow and chest orientation allow both a sit and a long bow.
    mid = mix(p.hip, p.chest, 0.5) + p.back
    reach("Pelvis", p.hip, mid, 0.115)
    reach("Spine", mid, p.chest, 0.115)
    slope = math.degrees(math.atan2(p.chest.z - p.hip.z, p.hip.y - p.chest.y)) - 3.07
    chestR = rot(-slope * 0.51, p.bodyTwist)
    place("Chest", p.chest, chestR)
    neck = p.chest + chestR @ (NECK - CHEST)
    reach("Neck", neck, p.head, 0.075)
    headR = rot(*p.face)
    place("Head", p.head, headR)

    def local(name, angle=Q(), shift=ORIGIN, scale=(1.0, 1.0, 1.0)):
        where = p.head + headR @ (bones[name].head_local - HEAD + shift)
        place(name, where, headR @ angle, scale)

    for s, side in SIDES:
        local("Ear." + side, rot(*p.ears[s]))
        blink = clamp(p.blink[s])
        compression = max(0.07, 1 - 0.86 * blink)
        disappear = ease(0.66, 0.84, blink)
        # Meet the eyelid where the iris vanishes, as in the live solver.
        height = -0.013 * blink + 0.012 * ease(0.55, 0.73, blink)
        shift = V((0, -0.021 * (1 - compression**2) + 0.156 * disappear, height))
        dx = p.gaze.x * 0.018
        dz = p.gaze.y * 0.018 * compression
        dilate = 1 + 0.064 * p.gaze.z
        local("Eye." + side, shift=shift, scale=(1, compression, 1))
        local(
            "Gaze." + side,
            shift=shift + V((dx, s * dx * 0.283 - dz * 0.025 - 0.004, dz)),
            scale=(dilate, compression, 1),
        )
        spiral = getattr(p, "spiral", 0.0) * (1 - disappear)
        local("Swirl." + side, shift=V((0, -0.188 * spiral, 0)))
        meet = ease(0.58, 0.709, blink) * (1 - ease(0.731, 0.91, blink))
        local("Lid." + side, shift=V((0, -0.147 * ease(0.55, 0.766, blink), -0.030 * meet)))
    jaw = clamp(p.jaw)
    local(
        "Jaw",
        shift=V((0, -0.097 * ease(0, 0.19, jaw), 0.018 * (1 - jaw))),
        scale=(0.82 + 0.18 * jaw, max(0.04, jaw), 1),
    )
    if abs(p.squeeze) > 1e-6:
        # A small volume-preserving deformation across the head assembly.
        # Strip shear from tilted appendages so the transforms are pure FK.
        z = 1 - clamp(p.squeeze, -0.09, 0.16)
        head_frame = global_transform @ M.Translation(p.head) @ headR.to_matrix().to_4x4()
        scal = head_frame @ M.Diagonal((1 / sqrt(z), 1 / sqrt(z), z, 1)) @ head_frame.inverted()
        for name in list(result):
            if (
                name == "Head"
                or name == "Jaw"
                or name.split(".")[0] in ("Ear", "Gaze", "Lid", "Eye", "Swirl")
            ):
                # Preserve the same first axis as Pose.hpp. Decomposing a
                # sheared matrix directly can rotate a tilted ear differently
                # as the entire animal turns, even at a constant squeeze.
                moved = scal @ result[name]
                a, b, c = moved.to_3x3().col
                x = a.normalized()
                z_axis = x.cross(b).normalized()
                y = z_axis.cross(x)
                axes = M((a, y * b.length, z_axis * c.length)).transposed()
                result[name] = M.Translation(moved.translation) @ axes.to_4x4()
    for s, side in SIDES:
        f, h = p.paws[s, 0], p.paws[s, 1]
        shoulder = p.shoulders[s]
        elbow = p.elbows[s]
        reach("Arm." + side, shoulder, elbow)
        reach("Forearm." + side, elbow, f)
        place("Hand." + side, f, rot(*p.toes[s, 0]))
        thigh = p.thighs[s]
        knee = p.knees[s]
        heel = p.hocks[s]
        reach("Thigh." + side, thigh, knee)
        reach("Shin." + side, knee, heel, 0.13)
        reach("Hock." + side, heel, h, 0.13)
        place("Foot." + side, h, rot(*p.toes[s, 1]))
    base = p.hip + p.tailRoot
    # Minimal-twist transport along the tail. Adjacent rings must agree
    # even when the curled tip points opposite its bind direction.
    for i in range(NTAIL):
        name = f"Tail.{i + 1:02}"
        b = bones[name]
        rest = b.tail_local - b.head_local
        dst = p.tail[i + 1] - p.tail[i]
        if i == 0:
            q = rest.rotation_difference(dst)
        else:
            q = lastDst.rotation_difference(dst) @ q @ rest.rotation_difference(lastRest)
        lastRest, lastDst = rest, dst
        stretch = clamp(dst.length / rest.length, 0.32, 2.4)
        width = clamp(stretch ** (-0.16), 0.85, 1.12)
        place(name, base + p.tail[i], q, (width, stretch, width))
    if hasattr(p, "toy"):
        ball, spin, size = p.toy
        place("Yarn", ball, rot(*spin), (size,) * 3)
        place("Thread", ball, rot(0, 0, spin.y * 0.08), (size,) * 3)
    else:
        for name in ("Yarn", "Thread"):
            place(name, p.chest, None, (0.0001,) * 3)
    for i, m in enumerate(getattr(p, "fireflies", [(p.chest, 0.0, 0.0)] * 3)):
        where, angle, size = m
        place(f"Mote.{i + 1:02}", where, rot(0, angle, angle / 3), (max(0.0001, size),) * 3)
    return result


def apply(rig, p, previous=None, verify=False):
    """Solve keys relative to rest and parent. Use Blender's own inherit-scale rules."""
    desired = transforms(p, rig)
    continuity = {}
    for pb in rig.pose.bones:
        b = pb.bone
        parent = b.parent
        opts = (
            {}
            if not parent
            else {"parent_matrix": desired[parent.name], "parent_matrix_local": parent.matrix_local}
        )
        local = b.convert_local_to_pose(desired[b.name], b.matrix_local, invert=True, **opts)
        pos, rotQ, size = local.decompose()
        if previous is not None and previous[b.name].dot(rotQ) < 0:
            rotQ.negate()
        pb.location = pos
        pb.rotation_quaternion = rotQ
        pb.scale = size
        continuity[b.name] = rotQ
    if verify:
        import bpy

        bpy.context.view_layer.update()
        diff = max(
            (max(abs(v) for row in (b.matrix - desired[b.name]) for v in row), b.name)
            for b in rig.pose.bones
        )
        assert diff[0] < 0.001, diff
    return continuity
