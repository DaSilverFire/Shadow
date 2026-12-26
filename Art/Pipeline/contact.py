"""Foot and tumble contact pass. Operates on bone-space skin weights, offline."""

import bpy, numpy as np, math
import pose, studio


class Envelope:
    def __init__(self, rig):
        self.rig = rig
        # Precompute bind-local, weighted homogeneous coordinates. The weighted
        # transform sum is the linear armature skin, before contour subdivision.
        batches = {}
        index = 0
        for obj in bpy.context.scene.objects:
            # The thin sole inlays follow an existing foot and never change its contact solve.
            if obj.type != "MESH" or obj.get("shadow_toe_beans"):
                continue
            names = [g.name for g in obj.vertex_groups]
            for v in obj.data.vertices:
                for g in v.groups:
                    if g.weight < 1e-6:
                        continue
                    name = names[g.group]
                    idx, pt = batches.setdefault(name, ([], []))
                    idx.append(index)
                    pt.append([v.co.x * g.weight, v.co.y * g.weight, v.co.z * g.weight, g.weight])
                index += 1
        self.total = index
        self.rest = {
            name: (
                np.array(idx),
                np.asarray(pt, dtype=np.float32)
                @ np.asarray(rig.data.bones[name].matrix_local.inverted(), dtype=np.float32).T,
            )
            for name, (idx, pt) in batches.items()
        }
        self.angles = np.arange(16) * math.pi / 8

    def points(self, p, includeProps=True):
        mats = pose.transforms(p, self.rig)
        dst = np.zeros((self.total, 3), dtype=np.float32)
        for name, (idx, points) in self.rest.items():
            if name in ("Yarn", "Thread") and (not includeProps or not hasattr(p, "toy")):
                continue
            if name.startswith("Mote.") and (not includeProps or not hasattr(p, "fireflies")):
                continue
            dst[idx] += points @ np.asarray(mats[name], dtype=np.float32)[:3].T
        # Origin-valued rows from omitted props are excluded from floor evaluation.
        return dst[np.any(dst != 0.0, axis=1)]

    def prepare(self, p):
        if getattr(p, "ground", False):
            floor = float(self.points(p, False)[:, 2].min())
            p.offset.z += float(p.ground) - floor
        return p

    def probe(self, p):
        pts = self.points(p)
        # Project the XY convex support, and height with the orthographic tilt.
        pitch = math.radians(studio.ELEVATION)
        # XY radius is a strict bound on every intermediate yaw, not just the
        # eight exported angles. Top and bottom include depth at this pitch.
        radius = np.hypot(pts[:, 0], pts[:, 1])
        vertical = np.abs(pts[:, 2] - studio.LIFT) * math.cos(pitch) + radius * math.sin(pitch)
        return [float(pts[:, 2].min()), float(radius.max()), float(vertical.max())]
