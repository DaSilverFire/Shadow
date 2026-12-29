"""A small set of editable, rounded shapes for Shadow's tabletop sets."""
from math import sin, cos, pi, radians
import random
import bpy
import bmesh

mats = {}
meshes = {}


def linear(n):
    def channel(x):
        v = (x & 255) / 255
        return v / 12.92 if v <= .04045 else ((v + .055) / 1.055)**2.4
    return tuple(channel(n >> b) for b in (16, 8, 0)) + (1.,)


def glow(n, strength=2):
    return ("Light", n, strength)


def water(n):
    return ("Glaze", n, .21)


def paint(color):
    if isinstance(color, bpy.types.Material):
        return color
    if color in mats:
        return mats[color]
    kind, n, value = color if isinstance(color, tuple) else ("Porcelain", color, .68)
    m = bpy.data.materials.new(f"{kind} · {n:06X}")
    m.diffuse_color = linear(n)
    m.use_nodes = True
    shader = m.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = linear(n)
    shader.inputs["Roughness"].default_value = .36 if kind == "Light" else value
    if kind == "Light":
        shader.inputs["Emission Color"].default_value = linear(n)
        shader.inputs["Emission Strength"].default_value = value
    if kind == "Glaze":
        shader.inputs["Coat Weight"].default_value = .25
        shader.inputs["Coat Roughness"].default_value = .11
    mats[color] = m
    return m


def piece(name, data, color, xyz=(0, 0, 0), rot=(0, 0, 0), bevel=0):
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    obj.location = xyz
    obj.rotation_euler = rot
    if not len(data.materials):
        data.materials.append(paint(color))
    if bevel > 0:
        edge = obj.modifiers.new("Rounded edges", "BEVEL")
        edge.width = bevel
        edge.segments = 4 if bevel >= .06 else 3
        edge.harden_normals = True
        edge.limit_method = 'ANGLE'
        edge.angle_limit = radians(32)
    return obj


def face(name, verticesXYZ, facesOfIndices, color, bevel=0, smooth=False):
    m = bpy.data.meshes.new(name)
    m.from_pydata(list(verticesXYZ), [], list(facesOfIndices))
    assert not m.validate(verbose=True), name
    if smooth:
        for f in m.polygons:
            f.use_smooth = True
    return piece(name, m, color, bevel=bevel)


def box(name, xyz, sizeXYZ, color, bevel=0, rot=(0, 0, 0)):
    x, y, z = [v / 2 for v in sizeXYZ]
    assert min(x, y, z) > 0, name
    k = ("box", x, y, z, color)
    if k not in meshes:
        m = bpy.data.meshes.new(name)
        m.from_pydata([(i*x, j*y, h*z) for h in (-1, 1) for i, j in ((-1,-1),(1,-1),(1,1),(-1,1))],
            [], [(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)])
        meshes[k] = m
    return piece(name, meshes[k], color, xyz, rot, min(bevel,min(x,y,z)*.97))


def ball(name, xyz, radiiXYZ, color, rot=(0, 0, 0)):
    radii = tuple(radiiXYZ)
    assert min(radii) > 0, name
    detail = 48 if max(radii) > 1.2 else 28 if max(radii) > .24 else 16
    k = ("round", detail, color)
    if k not in meshes:
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=detail, v_segments=detail//2, radius=1)
        m = bpy.data.meshes.new(name)
        bm.to_mesh(m)
        bm.free()
        for f in m.polygons:
            f.use_smooth = True
        meshes[k] = m
    obj = piece(name, meshes[k], color, xyz, rot)
    obj.scale = radii
    return obj


def cone(name, xyz, bottomRadius, topRadius, height, color, bevel=0, rot=(0, 0, 0), sides=40):
    k = ("cone", bottomRadius, topRadius, height, color, sides)
    if k not in meshes:
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=sides,
            radius1=bottomRadius, radius2=topRadius, depth=height)
        m = bpy.data.meshes.new(name)
        bm.to_mesh(m)
        bm.free()
        if sides >= 20:
            for f in m.polygons:
                f.use_smooth = abs(f.normal.z) < .999
        meshes[k] = m
    return piece(name, meshes[k], color, xyz, rot, min(bevel,height*.48))


def rope(name, listXYZ, radius, color, cyclic=False):
    curve = bpy.data.curves.new(name, 'CURVE')
    curve.dimensions = '3D'
    curve.bevel_depth = radius
    curve.bevel_resolution = 3 if radius >= .08 else 2
    curve.use_fill_caps = True
    spline = curve.splines.new("POLY")
    points = list(listXYZ)
    spline.points.add(len(points)-1)
    for p, xyz in zip(spline.points, points):
        p.co = (*xyz, 1)
    spline.use_cyclic_u = cyclic
    return piece(name, curve, color)


def lamp(name, pos, rgb, power, radius=1, aim=None):
    light = bpy.data.lights.new(name, type="AREA" if aim else "POINT")
    obj = bpy.data.objects.new(name, light)
    bpy.context.scene.collection.objects.link(obj)
    obj.location = pos
    light.energy = power
    light.color = linear(rgb)[:3]
    if aim:
        from mathutils import Vector
        light.shape = 'DISK'
        light.size = radius
        obj.rotation_euler = (Vector(aim)-Vector(pos)).to_track_quat('-Z','Y').to_euler()
    else:
        light.shadow_soft_size = radius
    return obj
