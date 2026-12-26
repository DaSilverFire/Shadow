"""One closed, softly blended quad surface from the neck to all four toes.

The field is authored in rest space. Surface nets are evaluated once here,
then the regular Blender armature modifier drives the resulting editable mesh.
"""

import numpy as np
from anatomy import *
from topology import Mesh


def union(a, b, k):
    t = np.clip(0.5 + (b - a) * (0.5 / k), 0.0, 1.0)
    return b + (a - b) * t - k * t * (1 - t)


def distance(x, y, z):
    def volume(center, r):
        return (
            np.sqrt(
                ((x - center[0]) / r[0]) ** 2
                + ((y - center[1]) / r[1]) ** 2
                + ((z - center[2]) / r[2]) ** 2
            )
            - 1.0
        ) * min(r)

    def line(a, b, r0, r1, scale=1.0):
        # Tapered segment with a rounded cap and an elliptical cross section.
        dx, dy, dz = b[0] - a[0], (b[1] - a[1]) / scale, b[2] - a[2]
        xx, yy, zz = x - a[0], (y - a[1]) / scale, z - a[2]
        f = np.clip((xx * dx + yy * dy + zz * dz) / (dx * dx + dy * dy + dz * dz), 0, 1)
        return np.sqrt((xx - f * dx) ** 2 + (yy - f * dy) ** 2 + (zz - f * dz) ** 2) - (r0 + (r1 - r0) * f)

    flank = volume((0, 0.061, 0.833), (0.464, 0.919, 0.473))
    flank = union(flank, volume((0, 0.482, 0.833), (0.49, 0.53, 0.481)), 0.103)
    rib = volume((0, -0.406, 0.877), (0.44, 0.437, 0.505))
    body = union(flank, rib, 0.164)
    # The neck is flared at its base. A rounded back line continues into the head.
    body = union(body, line((0, -0.35, 0.961), (0, -0.606, 1.385), 0.396, 0.405, 0.965), 0.165)
    for s in (-1, 1):
        front = line((s * 0.275, -0.404, 0.786), (s * 0.313, -0.509, 0.179), 0.232, 0.168, 1.109)
        tip = volume((s * 0.313, -0.537, 0.173), (0.17, 0.201, 0.176))
        front = union(front, tip, 0.027)
        rear = line((s * 0.279, 0.488, 0.741), (s * 0.311, 0.552, 0.176), 0.269, 0.183, 1.146)
        tip = volume((s * 0.311, 0.523, 0.173), (0.179, 0.214, 0.176))
        rear = union(rear, tip, 0.023)
        body = union(body, front, 0.176)
        body = union(body, rear, 0.177)
    # A shallow flat spot keeps the feet grounded without squared-off ends.
    return -union(-body, z - 0.002, 0.022)


def surface_net(step=0.033):
    # Dual of the cubic grid. Each sign-changing edge creates a quad, and
    # each active cell gets one vertex at the mean of its edge intersections.
    origin = np.array([-0.792, -1.32, -0.132], np.float32)
    shape = (49, 77, 65)
    grid = np.indices(shape, dtype=np.float32)
    field = distance(*(origin[i] + step * grid[i] for i in range(3)))
    for axis in range(3):
        assert np.min(np.take(field, [0, -1], axis=axis)) > 0
    total = np.zeros((np.prod(shape), 3), np.float32)
    count = np.zeros(np.prod(shape), np.int32)
    faces = []
    axes = np.eye(3, dtype=np.int32)
    for axis in range(3):
        a = np.take(field, np.arange(shape[axis] - 1), axis=axis)
        b = np.take(field, np.arange(1, shape[axis]), axis=axis)
        ends = np.nonzero((a < 0) != (b < 0))
        cells = np.column_stack(ends).astype(np.int32)
        frac = a[ends] / (a[ends] - b[ends])
        cuts = cells + frac[:, None] * axes[axis]
        u, v = axes[(axis + 1) % 3], axes[(axis + 2) % 3]
        order = []
        for off in (0 * u, u, u + v, v):
            idx = np.ravel_multi_index((cells - off).T, shape)
            total[idx] += cuts
            count[idx] += 1
            order.append(idx)
        faces.append(np.column_stack(order))
    active = count > 0
    points = origin + step * (total[active] / count[active, None])
    quad = (np.cumsum(active) - 1)[np.vstack(faces)]
    a = quad.ravel()
    b = np.roll(quad, -1, axis=1).ravel()
    # Relax the nonuniformly spaced cell centers tangentially.
    u = np.concatenate((a, b))
    v = np.concatenate((b, a))
    count = np.bincount(u)
    for _ in range(3):
        avg = np.column_stack([np.bincount(u, points[v, axis]) / count for axis in range(3)])
        points = points * 0.62 + avg * 0.38
    return points, quad


def skin(point):
    x, y, z = point
    side = "L" if x >= 0 else "R"
    # Neutral torso. Feather into the upper limb before the elbow, stopping
    # the moving foreleg from dragging the centerline around with it.
    along = clamp((y + 0.415) / 0.447, 0, 2)
    trunk = fractions(["Chest", "Spine", "Pelvis"], along)
    neck = cubic(clamp((z - 0.93) / 0.47)) * cubic(clamp((-0.01 - y) / 0.442))
    if neck > 0:
        for k in trunk:
            trunk[k] *= 1 - neck
        trunk["Neck"] = neck
    fore = y < 0.0
    reach = cubic(clamp((0.915 - z) / 0.513))
    underarm = cubic(clamp((abs(y) - 0.013) / 0.302))
    center = cubic(clamp((abs(x) - 0.003) / 0.163))
    blend = reach * underarm * center
    if z < 0.339:
        blend = mix(1.0, blend, cubic(clamp((z - 0.221) / 0.118)))
    if fore:
        k = np.interp(z, [0, 0.158, 0.309, 0.431, 0.568, 0.742], [0, 0, 0.865, 1.01, 1.54, 2])
        names = ["Hand", "Forearm", "Arm"]
    else:
        k = np.interp(z, [0, 0.158, 0.278, 0.338, 0.450, 0.573, 0.751], [0, 0, 0.58, 1.27, 2, 2.57, 3])
        names = ["Foot", "Hock", "Shin", "Thigh"]
    ws = fractions([n + "." + side for n in names], k)
    return {**{n: v * (1 - blend) for n, v in trunk.items()}, **{n: v * blend for n, v in ws.items()}}


def create(bank, group):
    v, f = surface_net()
    m = Mesh()
    for p in v:
        m.vertex(p, skin(p))
    for q in f:
        m.face(q, "coat")
    m.create("01  ·  Continuous body and paws", bank, group, 1)
