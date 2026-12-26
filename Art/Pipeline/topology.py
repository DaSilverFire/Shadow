"""Small topology toolkit for bounded quad lofts and parallel-transport sweeps."""

import bpy
import bmesh
from math import cos, sin, tau, floor, sqrt, pi
from anatomy import V, M, Q, RIGHT, FWD, UP, curve, clamp, mix


class Mesh:
    def __init__(self):
        self.vertices = []
        self.faces = []
        self.weights = []
        self.materials = []
        self.slots = []
        self.uvs = []
        self.colors = []

    def vertex(self, p, weights, uv=(0, 0), color=(1, 1, 1, 1)):
        self.vertices.append(tuple(p))
        self.weights.append({weights: 1.0} if isinstance(weights, str) else weights)
        self.uvs.append(uv)
        self.colors.append(color)
        return len(self.vertices) - 1

    def face(self, idx, mat):
        if mat not in self.materials:
            self.materials.append(mat)
        self.slots.append(self.materials.index(mat))
        self.faces.append(tuple(idx))

    def seam(self, row, last, mat):
        n = max(len(row), len(last))
        assert len(last) in (1, n) and len(row) in (1, n)
        for j in range(n):
            k = (j + 1) % n
            poly = ([last[j], last[k]] if len(last) > 1 else last) + (
                [row[k], row[j]] if len(row) > 1 else row
            )
            self.face(poly, mat(j) if callable(mat) else mat)

    def create(self, name, bank, collection, subd=0):
        data = bpy.data.meshes.new(name)
        data.from_pydata(self.vertices, [], self.faces)
        data.update()
        for key in self.materials:
            data.materials.append(bank[key])
        for polygon, i in zip(data.polygons, self.slots):
            polygon.material_index = i
            polygon.use_smooth = True
        if any(uv != (0, 0) for uv in self.uvs):
            uv = data.uv_layers.new(name="Artwork")
            for loop in data.loops:
                uv.data[loop.index].uv = self.uvs[loop.vertex_index]
        if any(c != (1, 1, 1, 1) for c in self.colors):
            colors = data.color_attributes.new(name="Dye", type="FLOAT_COLOR", domain="POINT")
            for v, c in zip(colors.data, self.colors):
                v.color = c
        bm = bmesh.new()
        bm.from_mesh(data)
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        bm.normal_update()
        bm.to_mesh(data)
        bm.free()
        data.update()
        obj = bpy.data.objects.new(name, data)
        collection.objects.link(obj)
        groups = {}
        for i, ws in enumerate(self.weights):
            total = sum(ws.values())
            if abs(total - 1) > 0.003:
                raise ValueError((name, i, ws))
            for bone, wt in ws.items():
                if wt < 0.00001:
                    continue
                if bone not in groups:
                    groups[bone] = obj.vertex_groups.new(name=bone)
                groups[bone].add([i], wt / total, "REPLACE")
        if subd:
            mod = obj.modifiers.new("Soft contours", "SUBSURF")
            mod.levels = mod.render_levels = subd
            mod.show_only_control_edges = True
        return obj

    def loft(self, profile, func, material, n=32, steps=2):
        """Rows with two zero-width end poles. All intermediate rings are closed."""
        rows = list(zip(*profile))
        count = (len(profile) - 1) * steps
        for i in range(count + 1):
            u = i / steps
            params = [curve(col, u) for col in rows]
            row = [self.vertex(*func(params, k * tau / n, u)) for k in range(1 if i in (0, count) else n)]
            if i:
                self.seam(row, prev, material(u) if callable(material) else material)
            prev = row

    def tube(self, path, radii, weights, material, n=12, steps=2, ref=RIGHT):
        """Variable width sweep. Parallel transport keeps the poles from flipping."""
        count = (len(path) - 1) * steps
        prevx = None
        for i in range(count + 1):
            u = i / steps
            p = curve(path, u)
            vec = (curve(path, u + 0.005) - curve(path, u - 0.005)).normalized()
            if prevx is None:
                prevx = ref if abs(vec.dot(ref)) < 0.98 else UP
            x = (prevx - vec * vec.dot(prevx)).normalized()
            y = vec.cross(x)
            prevx = x
            r = curve(radii, u)
            wt = weights(u) if callable(weights) else weights
            row = [
                self.vertex(p + (x * cos(k * tau / n) + y * sin(k * tau / n)) * r, wt)
                for k in range(1 if i in (0, count) else n)
            ]
            if i:
                self.seam(row, last, material(u) if callable(material) else material)
            last = row

    def lens(self, origin, radii, weights, material, rotation=None, n=20, h=12, shape=None):
        """Rounded closed detail with optional local sculpt."""
        for i in range(h + 1):
            a = (i / h - 0.5) * pi
            row = []
            for j in range(1 if i in (0, h) else n):
                t = j * tau / n
                pt = V((radii[0] * cos(a) * cos(t), radii[1] * cos(a) * sin(t), radii[2] * sin(a)))
                if shape:
                    pt = shape(pt)
                if rotation is not None:
                    pt = rotation @ pt
                row.append(self.vertex(origin + pt, weights))
            if i:
                self.seam(row, last, material)
            last = row
