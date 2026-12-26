"""Ten companions built around Shadow's rig.

    blender -b --factory-startup --python Art/Pipeline/cats.py -- Shadow.blend folder [names ...]

They keep his bones, his paws and the place of his eyes, so each of them can do everything he does.
The last part of this file has one function for each cat: his shape, his markings, his eyes and the
light on him. The parts before it are shared. The same Shadow.blend always gives the same cats.

Light fur shows what black fur hides, so a few things are made differently for all of them.

- The head is new, from Shadow's own skull, with ears that grow out of it without a crease.
- The tail is modelled as he stands, so that it is smooth there, and has a wide root deep in his hip.
- The coats are subdivided here, and get edges along the borders of the markings. That keeps the
  borders clean at any size. So these meshes no longer have the modifier for it.
- Each sole is fitted to the final coat by beans.py and follows the same hand or foot joint.
"""

import math, sys
from pathlib import Path

import bpy
import numpy as np

sys.dont_write_bytecode = True  # keeps cache files out of the synced folder
HERE = Path(__file__).resolve().parent
for place in (HERE.parent / "tools/pipeline", HERE):
    if (place / "anatomy.py").exists():
        sys.path.insert(0, str(place))
import actions, armature, beans, build, motions, pose, studio
from anatomy import HEAD, NTAIL, TAIL_STEP, V, curve
from sculpt import RX, RZ, surface

SKULL = np.array(HEAD)
BODY, TAIL, CROWN = "Continuous body", "Inkbrush", "Single crown"
FACE = ("Honey eye", "Whirlpool", "Closed eyelid", "Mew")
TAILS = [f"Tail.{i + 1:02}" for i in range(NTAIL)]


def ramp(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def union(a, b, k):
    """Two solids as one, with a soft seam. A solid is below nothing inside."""
    t = np.clip(0.5 + (b - a) * (0.5 / k), 0, 1)
    return b + (a - b) * t - k * t * (1 - t)


def ink(code):
    """A colour the way it looks on screen, 0 to 1."""
    return np.array([int(code[i : i + 2], 16) / 255 for i in (0, 2, 4)])


def parts(word):
    return [o for o in bpy.context.scene.objects if o.type == "MESH" and word in o.name]


def read(mesh):
    co = np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertices.foreach_get("co", co)
    return co.reshape(-1, 3).astype(float)


def write(mesh, co):
    mesh.vertices.foreach_set("co", np.asarray(co, np.float32).ravel())
    mesh.update()


# ---------------------------------------------------------------- the head


def skull(x, y, z, cheeks, crown):
    """Shadow's skull from sculpt.py as a solid. Fuller or slimmer cheeks, and a height for the crown."""
    v = np.where(z > 0, z / crown, z / RZ)
    wide = 1 - 0.052 * v + 0.013 * np.exp(-(((v + 0.21) / 0.43) ** 2))
    wide += cheeks * np.exp(-(((v + 0.34) / 0.42) ** 2))
    cy = 0.031 * v - 0.009 * np.exp(-(((v + 0.18) / 0.32) ** 2))
    q = (np.abs(x / (RX * wide)) ** 2.25 + np.abs((y - cy) / 0.592) ** 2.25) ** (1 / 2.25)
    return ((q**2.16 + np.abs(v) ** 2.27) ** (1 / 2.21) - 1) * 0.56


class Ear:
    """His left ear, seen from the middle of the head. The right one is its mirror image.

    base and tip are the middle of its two ends, wide and point how wide it is there, and full how far
    its sides curve outward. thick is its depth for its width, and turn the angle it looks outward.
    """

    def __init__(
        self,
        base=(0.30, 0.03, 0.22),
        tip=(0.424, 0.045, 0.88),
        wide=0.30,
        point=0.05,
        full=0.03,
        thick=0.92,
        turn=34,
    ):
        self.base, self.tip = np.array(base), np.array(tip)
        self.wide, self.point, self.full, self.thick = wide, point, full, thick
        self.length = np.linalg.norm(self.tip - self.base)
        self.axis = (self.tip - self.base) / self.length
        # It looks forward and a little out to the side.
        a = math.radians(turn)
        face = np.array((math.sin(a), -math.cos(a), 0.0))
        face -= self.axis * face.dot(self.axis)
        self.face = face / np.linalg.norm(face)
        self.side = np.cross(self.axis, self.face)

    def place(self, x, y, z):
        """How far a point is along the ear, across it, and out of its front."""
        u = (x - self.base[0], y - self.base[1], z - self.base[2])
        return tuple(sum(p * q for p, q in zip(u, d)) for d in (self.axis, self.side, self.face))

    def width(self, t):
        return self.wide + (self.point - self.wide) * t + self.full * 4 * t * (1 - t)

    def front(self, t, across):
        """The front is hollow like a hand. The hollow runs out before the tip."""
        r = self.width(t)
        return r * (0.55 * (across / r) ** 2 - 0.05 + 0.75 * ramp(t, 0.40, 1.05))

    def solid(self, x, y, z):
        """A flattened cone with a round tip."""
        along, across, out = self.place(x, y, z)
        t = np.clip(along / self.length, 0, 1)
        cone = np.sqrt((along - t * self.length) ** 2 + across**2 + (out / self.thick) ** 2) - self.width(t)
        return -union(-cone, self.front(t, across) - out, 0.045)


def slope(field, p):
    e = 1e-4
    shift = e * np.eye(3)
    return np.column_stack([(field(*(p + d).T) - field(*(p - d).T)) / (2 * e) for d in shift])


def net(field, low, high, step):
    """A net of even quads around a solid. The same idea as in body.py, for any solid."""
    # Now and then two parts of the surface share an edge. A slightly shifted grid avoids that.
    for nudge in np.arange(8) / 8 * step:
        p, quads = weave(field, np.array(low) - nudge, high, step)
        edges = np.sort(np.vstack([quads[:, [i, (i + 1) % 4]] for i in range(4)]), axis=1)
        if (np.unique(edges, axis=0, return_counts=True)[1] == 2).all():
            break
    else:
        raise ValueError("No closed net around this solid")
    a, b = quads.ravel(), np.roll(quads, -1, axis=1).ravel()
    u, v = np.concatenate((a, b)), np.concatenate((b, a))
    n = np.bincount(u)
    for _ in range(6):
        # Spread the points evenly, then put them back on the surface.
        p = 0.5 * p + 0.5 * np.column_stack([np.bincount(u, p[v, i]) / n for i in range(3)])
        g = slope(field, p)
        p = p - g * (field(*p.T) / np.maximum((g**2).sum(1), 1e-9))[:, None]
    return p, quads


def weave(field, low, high, step):
    shape = tuple(math.ceil((b - a) / step) + 1 for a, b in zip(low, high))
    grid = np.indices(shape)
    value = field(*(low[i] + step * grid[i] for i in range(3)))
    total, count, faces = np.zeros((np.prod(shape), 3)), np.zeros(np.prod(shape), int), []
    axes = np.eye(3, dtype=int)
    for axis in range(3):
        a = np.take(value, np.arange(shape[axis] - 1), axis=axis)
        b = np.take(value, np.arange(1, shape[axis]), axis=axis)
        ends = np.nonzero((a < 0) != (b < 0))
        cells = np.column_stack(ends)
        cuts = cells + (a[ends] / (a[ends] - b[ends]))[:, None] * axes[axis]
        u, v = axes[(axis + 1) % 3], axes[(axis + 2) % 3]
        quad = np.column_stack(
            [np.ravel_multi_index((cells - off).T, shape) for off in (0 * u, u, u + v, v)]
        )
        for corner in quad.T:
            np.add.at(total, corner, cuts)
            np.add.at(count, corner, 1)
        inward = a[ends] > 0
        quad[inward] = quad[inward][:, ::-1]
        faces.append(quad)
    active = count > 0
    return low + step * (total[active] / count[active, None]), (np.cumsum(active) - 1)[np.vstack(faces)]


def new_head(bone, ear, other):
    """Skull and ears in one skin."""

    def field(x, y, z):
        return union(union(bone(x, y, z), ear.solid(x, y, z), 0.13), other.solid(-x, y, z), 0.13)

    p, quads = net(field, (-0.90, -0.74, -0.64), (0.90, 0.74, 1.20), 0.0235)
    # The ears turn on their own. The crown between them stays with the head.
    left = p[:, 0] > 0
    height = np.where(left, ear.tip[2], other.tip[2])
    lift = ramp(p[:, 2], 0.209, 0.84 * height) * ramp(np.abs(p[:, 0]), 0, 0.2)
    weights = np.column_stack((1 - lift, lift * left, lift * ~left))
    follow(field)
    return Skin(CROWN, p + SKULL, quads, weights, ["Head", "Ear.L", "Ear.R"])


def follow(field):
    """The eyes and the mouth lie in the face, so they move along with it."""
    for o in [o for word in FACE for o in parts(word)]:
        co = read(o.data)
        x, _, z = (co - SKULL).T
        was = np.array([surface(a, b) for a, b in zip(x, z)])
        y = was.copy()
        for _ in range(30):
            g = (field(x, y + 1e-4, z) - field(x, y - 1e-4, z)) / 2e-4
            y -= np.clip(field(x, y, z) / np.where(np.abs(g) < 0.2, -0.2, g), -0.05, 0.05)
        co[:, 1] += y - was
        write(o.data, co)


# ---------------------------------------------------------------- the trunk


def new_body(wide=1.0, low=0.0, legs=1.0, bib=0.0, haunch=0.0):
    """A rounder or slimmer trunk, a lower belly, thicker or thinner legs. The paws stay in place."""
    obj = parts(BODY)[0]
    co = read(obj.data)
    x, y, z = co.T.copy()
    # Cut the coat above the feet. The forepaw and hind paw anchors never move.
    coat = ramp(z, 0.34, 0.66) * (1 - ramp(z, 1.20, 1.52))
    shoulders = np.exp(-(((y + 0.42) / 0.30) ** 2))
    hips = np.exp(-(((y - 0.48) / 0.34) ** 2))
    co[:, 0] = x * (1 + (wide - 1 + bib * shoulders + haunch * hips) * coat)
    co[:, 1] -= 0.66 * bib * ramp(-y, 0.47, 0.77) * coat
    co[:, 2] += 0.42 * haunch * hips * ramp(z, 0.92, 1.30)
    co[:, 2] -= low * np.exp(-(((y - 0.04) / 0.40) ** 2)) * (1 - ramp(z, 0.42, 0.95)) * ramp(z, 0.36, 0.46)
    for s in (1, -1):
        for a, b in (
            ((0.275, -0.404, 0.786), (0.313, -0.525, 0.179)),
            ((0.279, 0.488, 0.741), (0.311, 0.540, 0.176)),
        ):
            t = np.clip((a[2] - z) / (a[2] - b[2]), 0, 1)
            dx, dy = x - s * (a[0] + (b[0] - a[0]) * t), y - a[1] - (b[1] - a[1]) * t
            k = (legs - 1) * (1 - ramp(np.hypot(dx, dy), 0.20, 0.36)) * (1 - ramp(z, 0.42, 0.72))
            co[:, 0] += dx * k
            co[:, 1] += dy * k
    write(obj.data, co)
    skin = Skin(BODY, *subdivided(obj))
    soften(skin)
    return skin


def subdivided(obj):
    """The mesh as the packer would see it, at rest, with its weights."""
    bend = next(m for m in obj.modifiers if m.type == "ARMATURE")
    bend.show_viewport = False
    bpy.context.view_layer.update()
    graph = bpy.context.evaluated_depsgraph_get()
    shown = obj.evaluated_get(graph)
    mesh = shown.to_mesh(preserve_all_data_layers=True, depsgraph=graph)
    p = read(mesh)
    quads = np.empty(len(mesh.loops), np.int32)
    mesh.loops.foreach_get("vertex_index", quads)
    weights = np.zeros((len(p), len(obj.vertex_groups)))
    for v in mesh.vertices:
        for g in v.groups:
            weights[v.index, g.group] = g.weight
    shown.to_mesh_clear()
    bend.show_viewport = True
    return p, quads.reshape(-1, 4).astype(int), weights, [g.name for g in obj.vertex_groups]


def soften(skin, rounds=60):
    """Spread the pull of each bone a little wider, so that a folded leg creases less. Paws keep theirs."""
    a, b = skin.quads.ravel(), np.roll(skin.quads, -1, axis=1).ravel()
    n = np.bincount(a, minlength=len(skin.p))[:, None]
    z = skin.p[:, 2]
    free = (0.7 * ramp(z, 0.20, 0.34) * (1 - ramp(z, 1.10, 1.35)))[:, None]
    w = skin.weights
    for _ in range(rounds):
        # Every edge is in two faces, once each way, so this is the mean of the neighbours.
        w = w + free * (
            np.column_stack([np.bincount(a, w[b, j], len(w)) for j in range(w.shape[1])]) / n - w
        )
    skin.weights = w / w.sum(1, keepdims=True)


# ---------------------------------------------------------------- the tail


class Stand:
    """The pose he stands in, as moves from rest, with the pelvis left where it is."""

    def __init__(self):
        rig = bpy.data.objects[armature.RIG]
        p = motions.CLIPS["idle"].pose(0)
        now = pose.transforms(p, rig)
        move = {
            n: np.array(now[n]) @ np.linalg.inv(np.array(b.matrix_local)) for n, b in rig.data.bones.items()
        }
        hold = np.linalg.inv(move["Pelvis"])
        self.moves = np.array([hold @ move[n] for n in TAILS])
        root = p.hip + p.tailRoot
        self.joints = [V((hold @ np.array((*(root + v), 1.0)))[:3]) for v in p.tail]

    def middle(self, b):
        """The middle of the tail, b bones from its root."""
        k = min(max(b, 0), NTAIL)
        p = curve(self.joints, k)
        if b != k:
            way = curve(self.joints, k + 0.01) - curve(self.joints, k - 0.01)
            p = p + way.normalized() * TAIL_STEP * (b - k)
        return np.array(p)

    def rest(self, q, weights):
        """Where points have to be at rest to end up at q."""
        back = np.linalg.inv(np.einsum("nb,bij->nij", weights, self.moves))
        return np.einsum("nij,nj->ni", back, np.c_[q, np.ones(len(q))])[:, :3]


def tail_weights(b):
    """Every ring listens to three bones. With two, the tail gets a small kink in each bone."""
    x = np.abs(b[:, None] - np.arange(-2, NTAIL + 2) - 0.5)
    w = np.where(x < 0.5, 0.75 - x**2, 0.5 * np.clip(1.5 - x, 0, None) ** 2)
    w[:, 2] += w[:, :2].sum(1)
    w[:, -3] += w[:, -2:].sum(1)
    return w[:, 2:-2]


def new_tail(thick, n=26, steps=7, feather=0.0, joints=NTAIL):
    """How thick it is, at even steps from the root to the tip. It flares into a wide, round root."""
    stand = Stand()

    def size(b):
        flare = 0.11 * math.exp(-((b / 1.15) ** 2))
        return float(np.interp(b, np.linspace(0, joints, len(thick)), thick) + flare)

    whole = joints + 0.36
    end = whole - thick[-1] / TAIL_STEP
    hip, tip = size(0), size(end)
    # Every ring: how many bones along it is, and how wide.
    low, high = np.radians((0, 18, 36, 54, 72)), np.radians((18, 36, 52, 66, 78, 90))
    rows = [(-hip * math.cos(a) / TAIL_STEP, hip * math.sin(a)) for a in low]
    rows += [(b, size(b)) for b in np.linspace(0, end, int(end * steps) + 1)]
    rows += [(end + tip * math.sin(a) / TAIL_STEP, tip * math.cos(a)) for a in high]
    points, along, quads, tris, last = [], [], [], [], []
    side = np.array((1.0, 0.0, 0.0))
    around = np.arange(n) * 2 * math.pi / n
    for k, (b, r) in enumerate(rows):
        middle, way = stand.middle(b), stand.middle(b + 0.02) - stand.middle(b - 0.02)
        way /= np.linalg.norm(way)
        side = side - way * side.dot(way)
        side /= np.linalg.norm(side)
        # Fine ridges flow around a plume. Keep the root round where it joins the coat.
        spread = feather * ramp(b, 2.0, 5.5) * (1 - ramp(b, 9.0, end))
        profile = r * (1 + spread * (np.sin(4 * around - 0.52 * b) + 0.5 * np.cos(2 * around)))
        ring = middle + profile[:, None] * (
            np.cos(around)[:, None] * side + np.sin(around)[:, None] * np.cross(way, side)
        )
        row = [len(points) + i for i in range(n)]
        if k in (0, len(rows) - 1):
            ring, row = [middle], [len(points)] * n
        points += list(ring)
        along += [b] * len(ring)
        for i in range(n if last else 0):
            j = (i + 1) % n
            if last[i] == last[j]:
                tris.append((last[i], row[j], row[i]))
            elif row[i] == row[j]:
                tris.append((last[i], last[j], row[i]))
            else:
                quads.append((last[i], last[j], row[j], row[i]))
        last = row
    q, along = np.array(points), np.array(along)
    weights = tail_weights(along)
    skin = Skin(TAIL, stand.rest(q, weights), np.array(quads), weights, TAILS)
    skin.tris, skin.q, skin.t = np.array(tris), q, along / whole
    return skin


# ---------------------------------------------------------------- the skin, its markings and their edges


class Skin:
    """One of the three coats, as plain arrays.

    p is where every point is at rest and q where it is as he stands. That only differs in the tail.
    t is how far along the tail a point is, from 0 to 1.
    """

    def __init__(self, word, p, quads, weights, bones):
        self.word, self.p, self.q, self.weights, self.bones = word, p, p, weights, bones
        self.quads, self.tris, self.t = quads, np.empty((0, 3), int), np.zeros(len(p))
        self.markings = []

    def base(self, colour):
        self.markings = [(colour, lambda s: np.ones(len(s.p)), 1.0, False, 1.0)]

    def mark(self, colour, field, soft=0.022, cut=True, strength=1.0):
        """Paint where the field is above nothing, over what is there already.

        soft is how wide the border is. A border that isn't cut into the mesh has to be wide.
        """
        self.markings.append((colour, field, soft, cut, strength))

    def cut(self, field, level):
        """Give the mesh an edge where the field has this level."""
        f = field(self) - level
        side = np.sign(f)
        mixed = np.ptp(side[self.quads], axis=1) == 2
        q, self.quads = self.quads[mixed], self.quads[~mixed]
        self.tris = np.vstack((self.tris, q[:, [0, 1, 2]], q[:, [0, 2, 3]]))
        e = np.vstack([self.tris[:, k] for k in ([0, 1], [1, 2], [2, 0])])
        e = np.unique(np.sort(e, axis=1), axis=0)
        e = e[side[e[:, 0]] * side[e[:, 1]] < 0]
        if not len(e):
            return
        # A point that is almost on the line is on it. That keeps out slivers.
        a, b = e.T
        k = f[a] / (f[a] - f[b])
        side[a[k < 0.12]] = side[b[k > 0.88]] = 0
        a, b = e[side[a] * side[b] < 0].T
        k = f[a] / (f[a] - f[b])
        n = len(self.p)
        for name in ("p", "q", "weights", "t"):
            v = getattr(self, name)
            h = k if v.ndim == 1 else k[:, None]
            setattr(self, name, np.concatenate((v, v[a] * (1 - h) + v[b] * h)))
        key = a * n + b
        order = np.argsort(key)
        new = lambda u, v: (
            n + order[np.searchsorted(key, np.minimum(u, v) * n + np.maximum(u, v), sorter=order)]
        )
        turned = lambda t, r: (t[np.arange(len(t)), (r + m) % 3] for m in range(3))
        s = side[self.tris]
        hit = np.ptp(s, axis=1) == 2
        whole, t, s = self.tris[~hit], self.tris[hit], s[hit]
        # One corner on the line and the others on either side: halve it.
        half = (s == 0).any(1)
        i, j, k = turned(t[half], np.argmax(s[half] == 0, axis=1))
        m = new(j, k)
        pieces = [whole, np.column_stack((i, j, m)), np.column_stack((i, m, k))]
        # One corner cut off from the other two.
        t, s = t[~half], s[~half]
        i, j, k = turned(t, np.argmax(s == -np.sign(s.sum(1))[:, None], axis=1))
        u, v = new(i, j), new(k, i)
        self.tris = np.vstack(pieces + [np.column_stack(c) for c in ((i, u, v), (u, j, k), (u, k, v))])

    def normals(self):
        n = np.zeros_like(self.q)
        for f in (self.tris, self.quads[:, [0, 1, 2]], self.quads[:, [0, 2, 3]]):
            a, b, c = (self.q[f[:, i]] for i in range(3))
            for i in range(3):
                np.add.at(n, f[:, i], np.cross(b - a, c - a))
        return n / np.maximum(np.linalg.norm(n, axis=1), 1e-12)[:, None]

    def colours(self):
        c = np.ones((len(self.p), 3))
        for colour, field, soft, cut, strength in self.markings:
            f = field(self)
            k = np.clip(0.5 + 1.08 * f / soft, 0, 1) if cut else ramp(f, -soft / 2, soft / 2)
            c += ((colour(self) if callable(colour) else colour) - c) * (k * strength)[:, None]
        return np.clip(c, 0, 1)

    def finish(self):
        """Put it in the place of Shadow's."""
        for _, field, soft, cut, _ in self.markings:
            if cut:
                self.cut(field, soft / 2)
                self.cut(field, -soft / 2)
        obj = parts(self.word)[0]
        old = obj.data
        mesh = bpy.data.meshes.new(old.name)
        mesh.from_pydata(self.p.tolist(), [], self.quads.tolist() + self.tris.tolist())
        mesh.materials.append(old.materials[0])
        mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), bool))
        coat = mesh.color_attributes.new("Coat", "FLOAT_COLOR", "POINT")
        coat.data.foreach_set(
            "color", np.c_[self.colours(), np.ones(len(self.p))].astype(np.float32).ravel()
        )
        mesh.update()
        obj.data = mesh
        bpy.data.meshes.remove(old)
        for m in [m for m in obj.modifiers if m.type == "SUBSURF"]:
            obj.modifiers.remove(m)
        # The app moves a point with four bones at most, so keep the strongest four.
        weights = self.weights.copy()
        np.put_along_axis(weights, np.argsort(-weights, axis=1, kind="stable")[:, 4:], 0, axis=1)
        weights[weights < 1e-4] = 0
        weights /= weights.sum(1, keepdims=True)
        obj.vertex_groups.clear()
        for name, w in zip(self.bones, weights.T):
            group = obj.vertex_groups.new(name=name)
            for i in np.nonzero(w)[0].tolist():
                group.add([i], float(w[i]), "REPLACE")


# ---------------------------------------------------------------- light, eyes and the line around him


def ball(n=512):
    yy, xx = np.mgrid[0:n, 0:n]
    x, y = (xx + 0.5) / n * 2 - 1, (yy + 0.5) / n * 2 - 1
    return x, y, np.sqrt(np.maximum(0, 1 - x * x - y * y))


def picture(word, values):
    """A new picture for the material that has this word in its name."""
    material = next(m for m in bpy.data.materials if word in m.name)
    img = next(n.image for n in material.node_tree.nodes if n.type == "TEX_IMAGE")
    px = np.ones((*values.shape[:2], 4), np.float32)
    px[:, :, :3] = np.clip(values, 0, 1)
    img.pixels.foreach_set(px.ravel())
    img.update()
    img.pack()


def light(shade, rim):
    """Lit from the upper left, like Shadow. Away from the light and at the rim the coat takes a tint."""
    x, y, z = ball()
    lit = ramp(0.66 * y - 0.45 * x + 0.60 * z, -0.45, 0.80)[..., None]
    edge = ((1 - z) ** 2.6)[..., None]
    c = ink(shade) * (1 - lit) + lit
    picture("velvet", c * (1 - edge) + c * ink(rim) * edge)


def plush(shade, lit, fuzz):
    """Thick fur: it is palest where it is seen from the side, most of all at the top."""
    x, y, z = ball()
    k = ramp(0.66 * y - 0.45 * x + 0.60 * z, -0.45, 0.85)[..., None]
    edge = (0.75 * (1 - z) ** 1.5 * (0.5 + 0.5 * ramp(y - 0.4 * x, -0.9, 0.8)))[..., None]
    picture("velvet", (ink(shade) * (1 - k) + ink(lit) * k) * (1 - edge) + ink(fuzz) * edge)


def eyes(ring, pupil, line, lid, size=0.68):
    """Two rings. size is the part of an eye that its dark middle takes."""
    x, y, _ = ball()
    inside = np.clip((size - np.hypot(x, y)) * 130 + 0.5, 0, 1)[..., None]
    # Keep the simple ring. The lower arc catches the light, so a gold
    # or green eye still reads as a circle when it is only a few pixels wide.
    colour = ink(ring)
    band = ramp(-y, -0.8, 0.78)[..., None]
    light = colour + (1 - colour) * np.array([0.34, 0.28, 0.20])
    edge = (colour * np.array([0.75, 0.79, 0.87])) * (1 - band) + light * band
    glint = np.exp(-(((x + 0.35) / 0.25) ** 2 + ((y - 0.48) / 0.21) ** 2))[..., None]
    inner = ink(pupil) + glint * 0.09
    picture("iris", (edge + 0.21 * glint) * (1 - inside) + inner * inside)
    flat("Line", line)
    flat("Lid", lid)
    # The whirl in a dizzy eye has the colour of a closed lid. On a light cat that is dark, and it
    # would be lost. It has no map, so with this material it takes the colour of the ring.
    iris = next(m for m in bpy.data.materials if "iris" in m.name)
    for o in parts("Whirlpool"):
        o.data.materials[0] = iris


def flat(name, code):
    c = ink(code)
    node = next(n for n in bpy.data.materials[name].node_tree.nodes if n.type == "EMISSION")
    node.inputs["Color"].default_value = (
        *np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4),
        1,
    )


def outline(code, strength):
    bpy.context.scene["outline"] = (*ink(code).tolist(), strength)


def page(code):
    """The colour his pages in the app are painted in. It goes with his eyes."""
    bpy.context.scene["page"] = ink(code).tolist()


# ---------------------------------------------------------------- places on him
# A field says how far inside a marking every point of a skin is. Outside it is below nothing.


def on_head(s):
    """Seen from the middle of the head: to his left, back and up."""
    return (s.p - SKULL).T


def leaf(u, a, b, w):
    """Half the width of a stroke from a to b that is pointed at both ends."""
    return w * (1 - np.abs((2 * u - a - b) / (b - a)) ** 2.4)


def drop(u, a, b, w):
    """The same, round at a and pointed at b."""
    t = (u - a) / (b - a)
    start = np.sqrt(np.clip(1 - np.clip(1 - t / 0.10, 0, None) ** 2, 1e-6, 1))
    return w * start * (1 - np.clip(t, 0, None) ** 1.5) - 2 * w * np.clip(-t, 0, None)


def egg(s, centre, size, at=(0, 0, 0)):
    d = (s.p - np.array(at) - np.array(centre)) / np.array(size)
    return (1 - np.sqrt((d**2).sum(1))) * min(size)


def blot(*eggs, at=(0, 0, 0)):
    """A patch made of round ones that flow together. Each is a centre and a size."""

    def field(s):
        f = -egg(s, *eggs[0], at)
        for e in eggs[1:]:
            f = union(f, -egg(s, *e, at), 0.12)
        return -f

    return field


def beyond(t):
    """The tail from here to its tip."""
    return lambda s: (s.t - t) * 2


def inner_ear(ear, other=None):
    """A drop in the hollow of each ear, round below and pointed above."""

    def field(s):
        x, y, z = on_head(s)

        def inset(e):
            along, across, out = e.place(np.abs(x), y, z)
            t = np.clip(along / e.length, 0.43, 0.785)
            r = e.width(t)
            front = out - e.front(np.clip(along / e.length, 0, 1), across)
            # Stay in the cup, clear of the rounded rim and the forehead.
            patch = 0.59 * r - np.hypot(across, along - t * e.length)
            return np.minimum.reduce((patch, front + 0.18 * r, r * 0.34 - front, z - 0.368))

        return inset(ear) if other is None else np.where(x > 0, inset(ear), inset(other))

    return field


def muzzle(top, slim, spread):
    """A bell that comes up between his eyes and takes in all of the chin."""

    def field(s):
        x, y, z = on_head(s)
        w = slim * np.sqrt(np.clip((top - z) / (2.2 * slim), 1e-6, 1)) - 2 * np.maximum(0, z - top)
        w += (0.30 - slim) * ramp(-z, 0.02, 0.02 + spread)
        return np.minimum(0.8 * (w - np.abs(x)), -y - 0.02)

    return field


def bib(wide, low):
    """From the chin down his chest, ending round between the front legs."""

    def field(s):
        x, y, z = s.p.T
        w = wide * np.sqrt(np.clip((z - low) / 0.42, 1e-6, 1)) - 4 * np.maximum(0, low - z)
        return np.minimum(w - np.abs(x), -y - 0.30)

    return field


def belly(s):
    """An oval underneath, narrow enough to stay off the legs when they are in the air."""
    x, y, z = s.p.T
    return np.minimum((1 - np.hypot(x / 0.18, (y + 0.02) / 0.48)) * 0.18, 0.62 - z)


def socks(fore, hind):
    """Up to these heights, with an edge that isn't quite straight."""

    def field(s):
        x, y, z = s.p.T
        return np.where(y < 0, fore, hind) + 0.02 * np.sin(9 * y + 4 * x) - z

    return field


# ---------------------------------------------------------------- the cats


class Cat:
    """Shadow in another shape, ready to be painted. See Ear, new_body and new_tail for the numbers."""

    def __init__(
        self, cheeks=0.0, crown=0.52, ear=None, trunk=None, tail=(), other=None, ruff=0.0, feather=0.0
    ):
        self.ear = ear if isinstance(ear, Ear) else Ear(**(ear or {}))
        self.other = Ear(**{**(ear or {}), **other}) if other else self.ear

        def outline(x, y, z):
            shape = skull(x, y, z, cheeks, crown)
            if ruff:
                # A pair of swept locks on each cheek. Their inner edges disappear
                # into the head, leaving the entire face on a continuous surface.
                xx = np.abs(x)
                for height, reach, tilt in [(-0.119, 0.225, -0.04), (-0.238, 0.178, -0.32)]:
                    # A soft triangle, tilted from the temple toward the jaw.
                    start = xx - 0.566
                    t = np.clip(start / (ruff * reach), 0, 1)
                    d = np.sqrt(
                        (start - t * ruff * reach) ** 2
                        + (z - height - tilt * start) ** 2
                        + ((y + 0.062 - 0.085 * t) * 0.55) ** 2
                    )
                    shape = union(shape, d - (0.136 - 0.107 * t), 0.044)
            return shape

        self.skull = outline
        self.head = new_head(self.skull, self.ear, self.other)
        self.tail = new_tail(tail, feather=feather)
        self.body = new_body(**(trunk or {}))
        self.coats = (self.body, self.tail, self.head)

    def ears(self, inner, upper):
        def lining(s):
            x, y, z = on_head(s)
            # Dark at the bottom and lit at the tip.
            a = ramp(z, 0.41, 0.86)[:, None]
            return ink(inner) * (1 - a) + ink(upper) * a

        self.head.mark(lining, inner_ear(self.ear, self.other), soft=0.042)

    def all_over(self, colour):
        for s in self.coats:
            s.base(colour)


def mango():
    """A sunny marmalade tabby. A broken whorl on each side, tangerine rings and apple-green eyes."""
    cat = Cat(
        cheeks=0.051,
        crown=0.53,
        ear=dict(tip=(0.461, 0.031, 0.863), point=0.052, wide=0.303, full=0.023),
        other=dict(tip=(0.42, 0.017, 0.824)),
        trunk=dict(wide=1.045, low=0.029, legs=1.06, haunch=0.066),
        tail=(0.15, 0.122, 0.117, 0.128, 0.146, 0.146, 0.138, 0.105, 0.082),
    )
    amber, red, cream = ink("FFAE50"), ink("CA5620"), ink("FFF3D6")

    def marmalade(s):
        # The bright side of the coat runs to a deeper orange along the spine.
        ratio = ramp(s.q[:, 2], 0.31, 1.56)[:, None]
        return amber + ratio * (ink("FE9336") - amber)

    def bars(s):
        x, y, z = s.p.T
        around = np.arctan2(np.abs(x), z - 0.80)

        def stroke(pos, width, extent, drift):
            return leaf(around, -extent, extent, width) - np.abs(y - pos - drift * around**2)

        back = np.maximum.reduce(
            [
                stroke(-0.346, 0.084, 1.96, 0.057),
                stroke(0.01, 0.083, 1.08, 0.04),
                stroke(0.315, 0.083, 0.99, 0.02),
                stroke(0.582, 0.088, 1.88, 0.032),
            ]
        )
        return np.maximum(back, np.minimum(0.058 - np.abs(x), z - 1.18))

    def whorl(s):
        # Curved mark on the flank, broad at the base and tucked in at the end.
        x, y, z = s.p.T
        side = np.sign(x)
        u = (y - 0.175 - 0.017 * side) * 0.85
        v = z - 0.819 + 0.065 * u
        bend = np.arctan2(v, u)
        curl = np.full_like(x, -1.0)
        for k in [0, 1, 2]:
            angle = bend + 1.25 + math.tau * k
            local = np.clip(angle, 0, math.tau * 1.11)
            rest = 0.060 + 0.193 * local / (math.tau * 1.11)
            d = np.hypot(u - rest * np.cos(local - 1.25), v - rest * np.sin(local - 1.25))
            curl = np.maximum(curl, 0.038 + 0.010 * np.sin(local * 0.68) - d)
        return np.minimum(curl, np.abs(x) - 0.31)

    def bands(s):
        x, y, z = s.p.T
        a = np.arctan2(y - np.where(y < 0, -0.47, 0.52), np.abs(x) - 0.30)
        return np.maximum(
            leaf(a, -1.47, 1.47, 0.040) - np.abs(z - 0.332),
            leaf(a, -1.05, 1.13, 0.032) - np.abs(z - 0.471),
        )

    def brow(s):
        x, y, z = on_head(s)
        a = np.degrees(np.arctan2(z, -y))
        line = np.abs(x) - 0.175 - 0.054 * np.sin((a - 46) * 0.022)
        return np.maximum(leaf(a, 23, 139, 0.075) - np.abs(x), leaf(a, 30, 95, 0.062) - np.abs(line))

    def cheeks(s):
        x, y, z = on_head(s)
        w = drop(y, 0.29, -0.36, 0.050)
        line = 0.18 * (y + 0.37)
        return np.minimum(
            np.maximum(w - np.abs(z + 0.032 - line), 0.86 * w - np.abs(z + 0.226 - line)), np.abs(x) - 0.40
        )

    def rings(s):
        u = s.t + 0.011 * np.sin(15 * s.t)
        return np.maximum.reduce(
            [w - np.abs(u - at) for at, w in [(0.24, 0.038), (0.425, 0.037), (0.615, 0.042), (0.808, 0.044)]]
        )

    cat.all_over(marmalade)
    cat.body.mark(red, bars)
    cat.body.mark(red, whorl)
    cat.body.mark(red, bands)
    cat.body.mark(cream, bib(0.26, 0.48))
    cat.body.mark(cream, belly)
    cat.body.mark(cream, socks(0.213, 0.215))
    cat.tail.mark(red, rings, soft=0.012)
    cat.tail.mark(cream, beyond(0.901))
    cat.head.mark(red, brow)
    cat.head.mark(red, cheeks)
    cat.head.mark(cream, muzzle(0.035, 0.071, 0.309))
    cat.ears("F39374", "FFD4AF")
    light("E9CAC2", "D6ACC7")
    eyes("ACDD42", "1D1821", "45251B", "73321B", size=0.661)
    outline("7E4021", 0.66)
    page("C6DC5F")
    return cat


def mochi():
    """Soft white fur, two swept cheek tufts and a plumed tail. Pink ear cups and sky-blue eyes."""
    cat = Cat(
        cheeks=0.068,
        crown=0.572,
        ruff=1,
        feather=0.059,
        ear=dict(
            base=(0.326, 0.019, 0.227),
            tip=(0.494, 0.029, 0.77),
            wide=0.315,
            point=0.067,
            full=0.038,
            turn=30,
        ),
        trunk=dict(wide=1.072, low=0.04, legs=1.04, bib=0.135, haunch=0.064),
        tail=(0.154, 0.138, 0.145, 0.157, 0.187, 0.218, 0.224, 0.198, 0.157, 0.099, 0.061),
    )
    cat.all_over(ink("FFFFFF"))

    # Pearl in shadow, white in the light. A softly scalloped chest ruff remains
    # readable against the white front legs, without an outline across the neck.
    def ruff(s):
        x, y, z = s.q.T
        low = 0.584 - 0.093 * np.cos(17 * x)
        return np.minimum.reduce((z - low, 0.393 - np.abs(x), -y - 0.43))

    def shade(s):
        x, y, z = s.q.T
        return np.minimum.reduce((0.84 - z, -y - 0.31, 0.405 - np.abs(x)))

    cat.body.mark(ink("CFDCF7"), shade, soft=0.58, cut=False, strength=0.52)
    cat.body.mark(ink("FFFFFF"), ruff, soft=0.115, cut=False)
    cat.ears("FFA6BA", "FFD8DD")
    plush("BECDE9", "FFFFFF", "E5EEFF")
    eyes("50B7FA", "151B39", "253961", "3F5279", size=0.666)
    outline("5F739B", 0.65)
    page("92B6F7")
    return cat


def latte():
    """A slender Siamese. Flared ears, a tapered tail, cocoa points and clear blue eyes."""
    cat = Cat(
        cheeks=-0.060,
        crown=0.49,
        ear=dict(
            base=(0.304, 0.036, 0.20),
            tip=(0.59, -0.029, 0.942),
            wide=0.345,
            point=0.044,
            thick=0.78,
            turn=38,
            full=0.022,
        ),
        # One ear pricks forward, so the tip clears the floor as he rolls upright.
        other=dict(tip=(0.550, -0.123, 0.914)),
        trunk=dict(wide=0.823, low=-0.02, legs=0.86, bib=0.022, haunch=0.052),
        tail=(0.131, 0.110, 0.092, 0.077, 0.071, 0.063, 0.058, 0.051),
    )
    dark, toast, milk = ink("472D33"), ink("B57E60"), ink("FFF1D8")

    def body(s):
        x, y, z = s.q.T
        k = ramp(z, 0.57, 1.4) * 0.34 + ramp(y, 0.14, 0.95) * 0.14
        return milk + (toast - milk) * k[:, None]

    def mask(s):
        # A pair of soft brow arches slopes into the dark bridge and chin.
        x, y, z = on_head(s)
        w = 0.561 - 0.195 * ramp(-z, 0.02, 0.46)
        lift = 0.078 * np.exp(-(((np.abs(x) - 0.285) / 0.163) ** 2))
        cheek = (1 - np.hypot(x / w, (z + 0.13 - lift) / 0.386)) * 0.422
        return np.minimum(cheek, -y - 0.035)

    def ears(s):
        x, y, z = on_head(s)
        # Rounded ear roots, drawn down just a little further at the temples.
        temple = np.hypot((np.abs(x) - 0.50) * 1.20, np.minimum(z - 0.566, 0))
        root = 0.271 - temple - 0.13 * y**2
        return union(root, cat.skull(x, y, z) + 0.041, 0.057)

    def ear_lining(s):
        x, y, z = on_head(s)
        return ramp(z, 0.408, 0.853)[:, None] * (ink("BE7778") - ink("70424D")) + ink("70424D")

    def crown(s):
        x, y, z = on_head(s)
        return np.minimum((z - 0.075) * 0.58, np.abs(x) - 0.247)

    cat.all_over(milk)
    cat.body.base(body)
    cat.body.mark(toast, socks(0.41, 0.45), soft=0.28, cut=False)
    cat.body.mark(dark, socks(0.266, 0.298), soft=0.17, cut=False)
    cat.tail.mark(toast, lambda s: s.t - 0.05, soft=0.31, cut=False)
    cat.tail.mark(dark, lambda s: s.t - 0.235, soft=0.38, cut=False)
    cat.head.mark(toast, mask, soft=0.346, cut=False)
    cat.head.mark(toast, crown, soft=0.38, cut=False, strength=0.37)
    cat.head.mark(dark, mask, soft=0.125, cut=False)
    cat.head.mark(toast, ears, soft=0.293, cut=False)
    cat.head.mark(dark, ears, soft=0.164, cut=False)
    cat.head.mark(ear_lining, inner_ear(cat.ear, cat.other), soft=0.068, cut=False)
    light("E2C8C1", "C9988F")
    eyes("65DBFF", "101625", "291F30", "FFE7D0", size=0.645)
    flat("Mouth", "902645")
    outline("875E54", 0.69)
    page("7ED0F2")
    return cat


def poppy():
    """A calico. A crooked blaze, a tilted black ear, an apricot mitten and amber eyes."""
    cat = Cat(
        cheeks=0.02,
        crown=0.522,
        ear=dict(base=(0.3, 0.02, 0.22), tip=(0.392, 0.057, 0.886), wide=0.297, point=0.050, full=0.031),
        other=dict(tip=(0.566, 0.098, 0.724), turn=43, wide=0.315, point=0.063, full=0.043),
        trunk=dict(wide=0.963, bib=0.043, haunch=0.057),
        tail=(0.14, 0.126, 0.105, 0.091, 0.095, 0.111, 0.122, 0.105),
    )
    ginger, coal, ivory = ink("FD8A32"), ink("3A3042"), ink("FFFDF3")
    cat.all_over(ivory)

    def cap(s):
        x, y, z = on_head(s)
        return z - (0.32 - 0.54 * np.abs(x) + 0.117 * np.sin(7 * x) - 0.34 * ramp(y, -0.33, 0.38))

    def split(s):
        x, y, z = on_head(s)
        return x - 0.051 + 0.090 * np.sin(4 * y - 2 * z)

    def one_side(colour):
        return lambda s: np.minimum(cap(s), colour * split(s))

    cat.head.mark(ginger, one_side(1))
    cat.head.mark(coal, one_side(-1))
    # Leave the lids and mouth on clean cream. The orange hugs just one eye.
    cat.head.mark(
        ginger,
        blot(
            ((0.407, -0.264, 0.095), (0.332, 0.341, 0.334)),
            ((0.419, 0.029, 0.565), (0.328, 0.367, 0.461)),
            at=SKULL,
        ),
    )
    cat.head.mark(coal, blot(((-0.480, 0.098, 0.184), (0.298, 0.405, 0.378)), at=SKULL))
    cat.ears("F98C8C", "FFD4B4")
    # Carry both pigments over the back. The outside contour is visible from
    # either side, with a small white bay between shoulder and saddle.
    cat.body.mark(
        coal,
        blot(
            ((-0.273, -0.204, 1.08), (0.443, 0.366, 0.436)),
            ((-0.412, 0.007, 0.932), (0.218, 0.26, 0.29)),
            ((0.112, -0.139, 1.208), (0.427, 0.273, 0.307)),
        ),
    )
    cat.body.mark(
        ginger,
        blot(
            ((0.308, 0.219, 1.056), (0.43, 0.397, 0.406)),
            ((0.459, 0.453, 0.811), (0.224, 0.274, 0.313)),
            ((-0.131, 0.363, 1.235), (0.399, 0.27, 0.249)),
        ),
    )
    cat.body.mark(
        coal,
        blot(
            ((-0.426, 0.586, 0.841), (0.277, 0.266, 0.354)),
            ((-0.101, 0.738, 1.017), (0.388, 0.309, 0.34)),
            ((0.328, 0.729, 0.826), (0.315, 0.298, 0.354)),
        ),
    )
    cat.body.mark(ginger, blot(((-0.335, -0.522, 0.177), (0.251, 0.274, 0.249))))
    cat.body.mark(coal, blot(((0.305, 0.559, 0.147), (0.259, 0.274, 0.148))))
    cat.tail.base(coal)
    cat.tail.mark(ginger, beyond(0.244))
    cat.tail.mark(ivory, beyond(0.49))
    cat.tail.mark(coal, beyond(0.742))
    cat.tail.mark(ginger, beyond(0.87))
    light("DFD2DB", "C2ABBA")
    eyes("FFBB37", "23162A", "43212B", "573244", size=0.679)
    outline("776577", 0.73)
    page("FDB65A")
    return cat


def domino():
    """An inky tuxedo, a white shirtfront, mint eyes, two white pips on one hip and a white tail tip."""
    cat = Cat(
        cheeks=-0.018,
        crown=0.512,
        ear=dict(tip=(0.365, 0.036, 0.921), wide=0.284, point=0.046, full=0.019, turn=29),
        other=dict(tip=(0.438, 0.056, 0.889)),
        trunk=dict(wide=0.947, bib=0.09),
        tail=(0.144, 0.123, 0.108, 0.095, 0.088, 0.080, 0.083, 0.083),
    )

    def black(s):
        # The same deep ink across the crown, shoulders and tail.
        a = ramp(s.normals()[:, 2], -0.49, 1.0)
        if s.word == TAIL:
            a = 0.62 + (a - 0.62) * ramp(s.t, 0.055, 0.22)
        return ink("18182A") + (ink("3B4057") - ink("18182A")) * a[:, None]

    def white(s):
        x, y, z = on_head(s)
        # Cut a clean tapered blaze without running into either eye.
        width = 0.096 * np.sqrt(np.clip((0.158 - z) / 0.255, 0, 1))
        width += 0.205 * ramp(-z, 0.025, 0.295)
        bend = x - 0.046 * np.sin(5 * z + 0.495)
        return np.minimum.reduce((width - np.abs(bend), 0.165 - z, -y - 0.094))

    def bib_drop(s):
        x, y, z = s.p.T
        tuck = np.hypot(x * 0.90, 0.125) - 0.125
        return np.minimum.reduce((0.306 - np.abs(x), -y - 0.363, z - 0.424 - 1.45 * tuck))

    cat.all_over(black)
    cream = ink("FFFCF2")
    cat.body.mark(cream, bib_drop)
    cat.body.mark(cream, belly)
    cat.body.mark(cream, socks(0.263, 0.231))
    # A pair of white pips on one hip.
    cat.body.mark(
        cream,
        blot(((0.493, 0.382, 1.030), (0.217, 0.128, 0.130)), ((0.493, 0.598, 0.805), (0.178, 0.090, 0.093))),
    )
    cat.tail.mark(cream, beyond(0.825))
    cat.head.mark(cream, white)
    cat.head.mark(cream, lambda s: np.minimum(s.p[:, 2] - SKULL[2] - 0.775, s.p[:, 0] - 0.01))
    cat.ears("4B425B", "A27089")
    light("CAD6E6", "C3BCD0")
    eyes("59E5AE", "0B101D", "0C0C18", "B6FFD5", size=0.674)
    outline("8C97B1", 0.75)
    page("83D8A8")
    return cat


def pebble():
    """A round, plush blue-grey cat with little ears, a broad brush tail and copper eyes."""
    cat = Cat(
        cheeks=0.132,
        crown=0.568,
        ear=dict(
            base=(0.314, 0.028, 0.208),
            tip=(0.532, 0.034, 0.690),
            wide=0.322,
            point=0.078,
            full=0.048,
            turn=37,
        ),
        trunk=dict(wide=1.207, low=0.072, legs=1.15, haunch=0.035, bib=0.051),
        tail=(0.163, 0.148, 0.146, 0.149, 0.153, 0.155, 0.164, 0.162, 0.148),
    )
    cat.all_over(ink("F6F9FF"))

    def cheek(s):
        x, y, z = on_head(s)
        return np.minimum(0.35 - np.hypot(0.73 * x, z + 0.412), -y)

    def chest(s):
        x, y, z = s.q.T
        return 0.387 - np.hypot(0.81 * x, 0.88 * (z - 1.035)) - 0.75 * ramp(y, -0.69, -0.30)

    def velvet(s):
        x, y, z = on_head(s)
        return 0.146 - np.hypot(0.42 * x, (z - 0.529) * 0.8)

    cat.head.mark(ink("BBC3DB"), velvet, soft=0.46, cut=False, strength=0.44)
    cat.head.mark(ink("FFFFFF"), cheek, soft=0.295, cut=False)
    cat.head.mark(
        ink("BDC6E5"),
        lambda s: 0.300 - np.hypot(s.p[:, 0] * 0.5, s.p[:, 2] - SKULL[2] - 0.496),
        soft=0.46,
        cut=False,
        strength=0.49,
    )
    cat.body.mark(ink("ADB6D5"), lambda s: 0.495 - s.q[:, 2], soft=0.453, cut=False, strength=0.6)
    cat.body.mark(
        ink("C6CDE9"), lambda s: 0.5 - np.abs(s.p[:, 2] - 0.98), soft=0.51, cut=False, strength=0.58
    )
    cat.body.mark(ink("FFFFFF"), chest, soft=0.195, cut=False)
    cat.tail.mark(ink("DCE1F3"), lambda s: 0.25 - s.t, soft=0.45, cut=False)
    cat.tail.mark(ink("9CA9CF"), lambda s: s.t - 0.711, soft=0.327, cut=False)
    cat.head.mark(ink("E7B8CF"), inner_ear(cat.ear), soft=0.06, cut=False)
    plush("525E7A", "ADB8CE", "DCE8FF")
    eyes("FFA33A", "211824", "3A2630", "303046", size=0.64)
    outline("48546C", 0.68)
    page("F39A6B")
    return cat


def atlas():
    """A Maine Coon with dark lynx tips, a swept mane and a heavy striped plume."""
    c = Cat(
        cheeks=0.097, crown=0.56, ruff=1.14, feather=0.083,
        ear=dict(base=(0.365, 0.008, 0.224), tip=(0.536, -0.020, 0.992), point=0.028,
                 wide=0.351, full=0.008, thick=0.96, turn=25),
        other=dict(tip=(0.502, -0.023, 0.968)),
        trunk=dict(wide=1.142, low=0.038, bib=0.156, legs=1.089, haunch=0.103),
        tail=(0.163, 0.149, 0.175, 0.198, 0.225, 0.241, 0.245, 0.218, 0.185, 0.127, 0.085),
    )
    warm, ash, cream = ink("CA8D5E"), ink("5D4037"), ink("FFE6C7")
    c.all_over(warm)
    c.body.mark(ink("8B5E48"), lambda s: s.q[:, 2] - 0.83, soft=0.71, cut=False)

    def waterfall(s):
        x, y, z = s.q.T
        turn = np.arctan2(np.abs(x), z - 0.84)
        bars = [
            leaf(turn, -reach, reach, w) - np.abs(y - u - 0.062 * turn * turn)
            for u, reach, w in [(-0.50, 1.82, 0.076), (-0.221, 2.06, 0.095), (0.049, 1.69, 0.075),
                                (0.294, 1.88, 0.081), (0.535, 1.41, 0.071)]
        ]
        return np.maximum.reduce(bars)

    def mantle(s):
        x, y, z = s.q.T
        scallop = 0.466 + 0.60 * np.abs(x) - 0.052 * np.cos(22 * x)
        return np.minimum.reduce((z - scallop, -y - 0.369 + 0.116 * (z - 0.50), 0.546 - np.abs(x)))

    def face(s):
        x, y, z = on_head(s)
        bottom = 0.14 - np.abs(z + 0.29 - 0.173 * np.abs(x))
        side = np.minimum(-y + 0.08, -z - 0.176 + 0.071 * np.sin(12 * np.abs(x)))
        return np.maximum(np.minimum(bottom, -y - 0.31), side)

    def streaks(s):
        x, y, z = on_head(s)
        xx = np.abs(x)
        cheek = np.maximum(leaf(y, -0.42, 0.34, 0.056) - np.abs(z - 0.227 * y + 0.041),
                           leaf(y, -0.303, 0.291, 0.048) - np.abs(z - 0.287 * y - 0.133))
        return np.minimum(cheek, xx - 0.421)

    def crown(s):
        x, y, z = on_head(s)
        arc = np.degrees(np.arctan2(z, -y))
        stripe = np.maximum(leaf(arc, 19, 140, 0.076) - np.abs(x),
                            leaf(arc, 26, 107, 0.061) - np.abs(np.abs(x) - 0.155 - 0.084 * np.sin(arc * 0.016)))
        return np.maximum(stripe, z - 0.810 + 0.039 * np.sin(19 * x))

    def tail(s):
        t = s.t + 0.024 * np.sin(13 * s.q[:, 0] + 10 * s.t)
        return np.maximum.reduce((t - 0.879, 0.052 - np.abs(t - 0.23), 0.043 - np.abs(t - 0.452),
                                  0.047 - np.abs(t - 0.664)))

    c.body.mark(ash, waterfall, soft=0.032)
    c.body.mark(cream, mantle, soft=0.072)
    c.body.mark(cream, socks(0.246, 0.191))
    c.body.mark(cream, belly)
    c.tail.mark(ash, tail, soft=0.054)
    c.head.mark(ink("F4C586"), face, soft=0.088)
    c.head.mark(cream, muzzle(0.046, 0.089, 0.236))
    c.head.mark(ash, streaks)
    c.head.mark(ash, crown)
    c.ears("B06A61", "FCC299")
    plush("CEB5B0", "FFF4DE", "DBC0AF")
    eyes("8EE6A7", "2A2024", "39292B", "37262A", size=0.676)
    outline("654338", 0.76)
    page("92D6B7")
    return c


class Folded(Ear):
    """A broad ear that folds forward and follows the dome, with a soft, low tip."""

    def __init__(self):
        super().__init__(base=(0.403, 0.041, 0.397), tip=(0.632, -0.341, 0.235))
        # Weight the upper part of the fold independently of its low, soft tip.
        self.tip[2] = 0.575

    def solid(self, x, y, z):
        t = np.clip((0.397 * (-y + 0.029) + 0.213 * (0.472 - z)) / 0.203, 0, 1)
        wide = 0.206 - 0.137 * t
        center_x = 0.420 + 0.215 * t
        center_y = 0.029 - 0.397 * t
        center_z = 0.472 - 0.213 * t + 0.064 * np.sin(np.pi * t)
        d = np.sqrt(
            ((x - center_x) * 0.93) ** 2 + (y - center_y) ** 2 + ((z - center_z) * 1.53) ** 2
        )
        return d - wide


def dumpling():
    """A pale apricot Scottish Fold with double folds, tiny socks and a round, cream face."""
    c = Cat(
        cheeks=0.113, crown=0.555, ear=Folded(),
        trunk=dict(wide=1.136, low=0.094, legs=1.075, bib=0.046, haunch=0.117),
        tail=(0.159, 0.137, 0.129, 0.131, 0.147, 0.146, 0.137, 0.124, 0.112),
    )
    c.all_over(ink("FFDAA6"))
    cream, ginger = ink("FFF7E9"), ink("EDAA6B")

    def folds(s):
        x, y, z = on_head(s)
        t = ramp(y, 0.07, -0.39)
        center = 0.436 + 0.172 * t
        hood = 0.235 - np.hypot(np.abs(x) - center, z - 0.446 + 0.182 * t)
        return np.minimum(hood, 0.28 - y)

    def chin(s):
        x, y, z = on_head(s)
        return np.minimum(-y + 0.066, -z - 0.118 - 0.13 * np.abs(x))

    def streak(s):
        x, y, z = on_head(s)
        a = np.arctan2(z, -y)
        return np.maximum(
            leaf(a, 0.32, 1.48, 0.057) - np.abs(x),
            leaf(a, 0.414, 1.29, 0.045) - np.abs(np.abs(x) - 0.177),
        )

    c.body.mark(ink("F2B77A"), lambda s: s.p[:, 2] - 1.038, soft=0.456, cut=False)
    c.body.mark(cream, socks(0.197, 0.173))
    c.body.mark(cream, bib(0.381, 0.351), soft=0.057)
    c.body.mark(cream, belly)
    c.head.mark(cream, chin, soft=0.055)
    c.head.mark(ginger, folds, soft=0.066)
    c.head.mark(ginger, streak, soft=0.040)
    c.tail.mark(ginger, lambda s: np.maximum(0.053 - np.abs(s.t - 0.466), 0.055 - np.abs(s.t - 0.707)))
    c.tail.mark(cream, beyond(0.857))
    light("E7C9C7", "D1B7BB")
    eyes("B56F36", "2A1D28", "5B3E34", "5E4438", size=0.708)
    outline("95664C", 0.70)
    page("FFBC9C")
    return c


def chai():
    """A golden Bengal. Open rosettes down the flanks, a dark tail brush and chartreuse eyes."""
    c = Cat(
        cheeks=0.018, crown=0.532,
        ear=dict(base=(0.308, 0.014, 0.213), tip=(0.484, 0.004, 0.727), wide=0.291,
                 point=0.087, thick=1.04, full=0.041, turn=26),
        trunk=dict(wide=0.975, low=-0.012, legs=0.943, bib=0.029, haunch=0.029),
        tail=(0.133, 0.119, 0.098, 0.088, 0.088, 0.090, 0.099, 0.099, 0.092),
    )
    tawny, dark, gold, toast = ink("F2AA4E"), ink("543029"), ink("FFDD9E"), ink("B76225")

    def body(s):
        x, y, z = s.q.T
        return gold + ramp(z, 0.28, 1.029)[:, None] * (tawny - gold)

    def spots(s, center=False):
        x, y, z = s.q.T
        # Vary the lobes and openings on each side of the back. A rosette has
        # a russet center and stays clear of the dark stripe along the spine.
        rings = []
        for j, (cy, cz, width, high, turn) in enumerate(
            [
                (-0.406, 0.814, 0.095, 0.084, -0.90), (-0.288, 1.084, 0.124, 0.086, 0.53),
                (-0.121, 0.886, 0.161, 0.132, -0.56), (0.037, 1.134, 0.157, 0.087, 0.26),
                (0.187, 0.803, 0.141, 0.094, 0.49), (0.369, 1.076, 0.155, 0.130, -0.50),
                (0.526, 0.794, 0.113, 0.131, -0.28), (0.691, 1.011, 0.104, 0.091, 0.62),
                (0.493, 0.535, 0.101, 0.065, -0.22), (-0.490, 0.522, 0.116, 0.057, -0.40),
            ]
        ):
            u = y - cy + (x < 0) * (0.032 * math.sin(3.2 * j + 0.74))
            v = z - cz + (x < 0) * (0.028 * math.cos(2.4 * j))
            r = (u * math.cos(turn) + v * math.sin(turn)) / width
            h = (v * math.cos(turn) - u * math.sin(turn)) / high
            a = np.arctan2(h, r)
            radius = np.hypot(r, h)
            wobble = 0.067 * np.sin(a * 3 - j) + 0.051 * np.sin(a * 4 + 2.31 * j)
            if center:
                if j in (0, 1, 7, 8, 9):
                    continue
                value = 0.56 + wobble - np.hypot(r + 0.118, h - 0.038)
            else:
                value = 1 + wobble - radius
                if j in (2, 4, 5):
                    notch = np.cos(a - j * 1.91)
                    value = np.minimum(value, np.maximum(0.93 - notch, 0.52 - radius))
            rings.append(np.minimum(min(width, high) * value, np.abs(x) - 0.186))
        return np.maximum.reduce(rings)

    def spine(s):
        x, y, z = s.p.T
        w = 0.093 + 0.026 * np.sin(y * 18.7)
        main = w - np.abs(x)
        bars = leaf(y, -0.44, 0.79, 0.051) - np.abs(np.abs(x) - 0.203 - 0.031 * np.sin(17 * y))
        return np.minimum(np.maximum(main, bars), z - 1.13)

    def eyestripe(s):
        x, y, z = on_head(s)
        a = np.arctan2(z, -y)
        brow = np.maximum(
            leaf(a, 0.391, 2.417, 0.059) - np.abs(x),
            leaf(a, 0.302, 1.216, 0.046) - np.abs(np.abs(x) - 0.114 - 0.144 * (a - 0.302)),
        )
        cheek = leaf(y, -0.441, 0.382, 0.051) - np.abs(z + 0.096 - 0.274 * (y + 0.36))
        dots = np.maximum(0.069 - np.hypot(y + 0.091, z + 0.133),
                          0.061 - np.hypot(y - 0.164, z + 0.089))
        return np.maximum(brow, np.minimum(np.abs(x) - 0.43, np.maximum(cheek, dots)))

    def rings(s):
        t = s.t + 0.009 * np.sin(10 * s.t + 5 * s.q[:, 0])
        return np.maximum(t - 0.875, 0.043 - np.abs((t - 0.098) % 0.174 - 0.087))

    c.all_over(tawny)
    c.body.base(body)
    c.body.mark(dark, spine)
    c.body.mark(dark, spots, soft=0.015)
    c.body.mark(toast, lambda s: spots(s, True), soft=0.012)
    c.body.mark(ink("FFF0C8"), bib(0.245, 0.443))
    c.body.mark(ink("FFF0C8"), belly)
    c.head.mark(ink("FFE0A0"), lambda s: -on_head(s)[2] - 0.121, soft=0.260, cut=False)
    c.head.mark(dark, eyestripe)
    c.head.mark(dark, lambda s: on_head(s)[2] - 0.633 + 0.019 * np.sin(on_head(s)[0] * 24))
    c.head.mark(ink("FFF0CE"), muzzle(0.025, 0.085, 0.274))
    c.tail.mark(dark, rings)
    c.ears("B75D46", "FFC288")
    light("E3B7A4", "D2A392")
    eyes("C6EC50", "24201D", "513022", "5F3928", size=0.653)
    outline("6C3928", 0.75)
    page("CFDD73")
    return c


def miso():
    """A seal bicolor Ragdoll with a broad inverted blaze, a silk ruff and sapphire eyes."""
    c = Cat(
        cheeks=0.075, crown=0.571, ruff=0.837, feather=0.065,
        ear=dict(base=(0.331, 0.018, 0.232), tip=(0.531, 0.022, 0.804),
                 wide=0.301, point=0.061, full=0.054, turn=33),
        other=dict(tip=(0.458, 0.043, 0.790)),
        trunk=dict(wide=1.077, low=0.069, legs=1.057, bib=0.136, haunch=0.059),
        tail=(0.140, 0.114, 0.134, 0.151, 0.177, 0.209, 0.225, 0.233, 0.219, 0.179, 0.121),
    )
    snow, pearl, smoke, seal = ink("FFF9F3"), ink("E8D5C7"), ink("9E8886"), ink("695865")
    c.all_over(snow)

    def cloak(s):
        x, y, z = s.p.T
        lift = 0.74 + 0.184 * np.cos(4.41 * y) + 0.044 * np.sin(9.6 * y + 3 * x)
        return np.minimum(y + 0.343, z - lift)

    def mask(s):
        x, y, z = on_head(s)
        line = 0.331 - 1.502 * np.abs(x - 0.025 - 0.035 * np.sin(z * 5.2)) ** 0.88
        around = np.maximum.reduce((line, 0.112 * np.abs(x) - 0.337, 0.21 * y - 0.26))
        return z - around

    def shade(s):
        x, y, z = on_head(s)
        t = ramp(y, -0.504, 0.209) * (1 - ramp(z, 0.284, 0.525))
        return seal + (pearl - seal) * t[:, None]

    c.body.mark(pearl, cloak, soft=0.17, cut=False)
    c.body.mark(smoke, lambda s: np.minimum(s.p[:, 1] - 0.282, s.p[:, 2] - 0.773),
                soft=0.52, cut=False, strength=0.748)
    c.body.mark(snow, bib(0.433, 0.324), soft=0.084, cut=False)
    c.head.mark(shade, mask, soft=0.047)
    c.tail.base(lambda s: smoke + (seal - smoke) * ramp(s.t, 0.0, 0.526)[:, None])
    c.ears("B97983", "FFD2C4")
    plush("DBCFDD", "FFFEFC", "EBDDE6")
    eyes("5B9EF9", "192641", "28233F", "47364E", size=0.619)
    outline("74647B", 0.655)
    page("A4BAFF")
    return c



CATS = {
    design.__name__.capitalize(): design
    for design in (atlas, chai, domino, dumpling, latte, mango, miso, mochi, pebble, poppy)
}


def show_markings():
    """The live renderer multiplies the coat colour by the light. Do the
    same in the editable file, converting the display colours to scene linear.
    """
    mat = next(m for m in bpy.data.materials if "velvet" in m.name)
    tree = mat.node_tree
    mix = next(n for n in tree.nodes if n.type == "MIX_RGB")
    source = mix.inputs[1].links[0].from_socket
    colour = tree.nodes.new("ShaderNodeAttribute")
    colour.attribute_name = "Coat"
    colour.label = "Coat • painted on the skin"
    colour.location = (-1110, -445)
    bias = tree.nodes.new("ShaderNodeVectorMath")
    bias.operation = "MULTIPLY_ADD"
    bias.inputs[1].default_value = (1 / 1.055,) * 3
    bias.inputs[2].default_value = (0.055 / 1.055,) * 3
    bias.location = (-875, -445)
    gamma = tree.nodes.new("ShaderNodeGamma")
    gamma.inputs["Gamma"].default_value = 2.4
    gamma.label = "Display to linear"
    gamma.location = (-645, -445)
    pigment = tree.nodes.new("ShaderNodeMixRGB")
    pigment.label = "Coat × light"
    pigment.blend_type = "MULTIPLY"
    pigment.inputs[0].default_value = 1.0
    pigment.location = (-148, 128)
    tree.links.new(colour.outputs["Color"], bias.inputs[0])
    tree.links.new(bias.outputs[0], gamma.inputs[0])
    tree.links.new(gamma.outputs[0], pigment.inputs[2])
    tree.links.new(source, pigment.inputs[1])
    tree.links.new(pigment.outputs[0], mix.inputs[1])
    mix.inputs[0].default_value = 0.22


def save(name, path, design=None):
    bpy.context.scene["variant"] = name
    actions.add_pet(bpy.context.scene, bpy.data.objects[armature.RIG])
    show_markings()
    bpy.context.scene.name = f"{name}   /   Moonlight"
    build.configure(bpy.data.objects[armature.RIG])
    for word, use in (("velvet", "coat"), ("iris", "eyes")):
        material = next(m for m in bpy.data.materials if word in m.name)
        img = next(n.image for n in material.node_tree.nodes if n.type == "TEX_IMAGE")
        img.name = f"{name} {use}"
        img.filepath_raw = f"//{name} {use}.png"  # it is packed in the file
    note = bpy.data.texts["Read me · Shadow"]
    note.name = f"Read me · {name}"
    note.clear()
    design = design or CATS[name]
    note.write(f"{name}   /   {design.__doc__}\n\n")
    script = "dogs.py" if bpy.context.scene.get("breed") else "cats.py"
    note.write(f"Made from Shadow.blend. To reproduce the design, edit the recipe in Art/Pipeline/{script}.\n")
    note.write("The markings are the colour attribute Coat on the three coats, and multiply the light.\n")
    note.write("Each paw has four little toes and a pad, fitted by Art/Pipeline/beans.py.\n")
    actions.index(note, bpy.context.scene)
    bpy.data.orphans_purge(do_recursive=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(path), compress=True, relative_remap=False)


def main(source, folder, *names):
    studio.isolated()
    unknown = set(names) - set(CATS)
    assert not unknown, ("Choose from", list(CATS), "not", sorted(unknown))
    folder = Path(folder).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    for name in names or CATS:
        bpy.ops.wm.open_mainfile(filepath=str(Path(source).resolve()), load_ui=False)
        for a in list(bpy.data.actions):
            bpy.data.actions.remove(a)
        cat = CATS[name]()
        for s in cat.coats:
            s.finish()
        beans.fit(name, bpy.data.objects[armature.RIG])
        save(name, folder / f"{name}.blend")
        print("MADE", name, *(f"{len(s.p)} points in the {s.word.lower()}," for s in cat.coats), "saved")


if __name__ == "__main__":
    main(*sys.argv[sys.argv.index("--") + 1 :])
