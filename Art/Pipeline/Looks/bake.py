"""Bake live overlays into independent, editable copies of existing Shadow puppets.

Compile Export.cpp and run it first. See README.md. Pass a source blend folder,
export folder, fresh destination and one or more recipe keys after Blender's --.
The master rigs, pet rail and application resources are never written here.
"""
from pathlib import Path
import math
import sys

import bpy
import numpy as np
from mathutils import Matrix


def read_model(folder):
    base, title, fields, *actions = (folder / "model.txt").read_text().splitlines()
    dog, variant, left, right = map(int, fields.split())
    takes = [row.split(" ", 2) for row in actions]
    return base, title, bool(dog), variant, (left, right), takes


def fur(folder, verify):
    # The project's coat meshes have explicit control points, each bound to
    # the original rig. Check vertex identity before changing any coordinates.
    table = np.fromfile(folder / "fur.f32", "<f4").reshape(-1, 9)
    assert np.isfinite(table).all()
    offset = 0
    for ob in sorted(bpy.data.objects, key=lambda obj: obj.name):
        if ob.type != "MESH" or not ob.name.startswith(("01 ", "03 ", "04 ", "05 ")):
            continue
        mesh = ob.data
        attr = mesh.color_attributes.get("Coat")
        assert attr and attr.domain == "POINT" and attr.data_type == "FLOAT_COLOR", ob.name
        n = len(mesh.vertices)
        row = table[offset : offset + n]
        offset += n
        old = np.empty(3 * n, np.float32)
        mesh.vertices.foreach_get("co", old)
        start = 3 if verify else 0
        delta = np.max(np.abs(row[:, start : start + 3] - old.reshape(-1, 3)))
        assert delta < 1.0e-5, (ob.name, n, delta)
        rgba = np.column_stack([row[:, 6:9], np.ones(n, np.float32)]).ravel()
        if verify:
            copy = np.empty_like(rgba)
            attr.data.foreach_get("color", copy)
            assert np.max(np.abs(rgba-copy)) < 1.0e-6, ob.name
        else:
            mesh.vertices.foreach_set("co", row[:, 3:6].copy().ravel())
            attr.data.foreach_set("color", rgba)
            mesh.update()
            assert not mesh.validate(verbose=True, clean_customdata=False), ob.name
    assert offset == len(table), (offset, len(table))


def eyes(pair, dog, verify):
    for ob in bpy.data.objects:
        if not ob.name.startswith("Honey eye"):
            continue
        # The app blends the custom colour over the lens, never the limbal edge.
        # Each eye needs its own packed copy for the split-colour recipes.
        slot = ob.material_slots[0]
        if not verify:
            slot.material = slot.material.copy()
            slot.material.name = "Creator iris " + ob.name[-1]
        mat = slot.material
        node = next(n for n in mat.node_tree.nodes if n.bl_idname == "ShaderNodeTexImage")
        if verify:
            assert node.image.packed_file and node.image.name.startswith("Iris "), ob.name
            continue
        image = node.image.copy()
        node.image = image
        image.name = "Iris " + ob.name[-1]
        w, h = image.size
        pix = np.empty(w*h*4,np.float32)
        image.pixels.foreach_get(pix)
        rgba = pix.reshape(h,w,4)
        v,u = np.mgrid[0:h,0:w]
        u, v = (u+0.5)/w, (v+0.5)/h
        value = pair[int(ob.name.endswith("R"))]
        rgb = np.array([(value>>16)&255,(value>>8)&255,value&255])/255.
        mix = np.clip((np.hypot(u-.5,v-.5)*2-(.718 if dog else .66)+.03)/.047,0,1)
        mix = (mix*mix*(3-2*mix))[...,None]
        ring = rgb*.86*v[...,None] + np.minimum(1,rgb*1.18+.055)*(1-v[...,None])
        rgba[:,:,:3] += (ring-rgba[:,:,:3])*mix
        image.pixels.foreach_set(pix)
        image.update()
        image.pack()


def pose_data(rig, folder, key, ticks):
    # Scene order and rest transforms also define the .cat binding. Props on
    # the last five joints keep their original placement outside these takes.
    bones = list(rig.pose.bones)
    assert len(bones) == 48 and bones[5].name == "Head" and bones[42].name == "Tail.12"
    raw = np.fromfile(folder / (key+".f32"),"<f4").reshape(ticks+1,48,3,4)
    assert np.isfinite(raw).all()
    rest = np.array([np.array(pb.bone.matrix_local) for pb in bones[:43]])
    return raw[:,:43] @ rest, bones[:43]


def make_action(rig, folder, key, ticks, label):
    targets, bones = pose_data(rig, folder, key, ticks)
    name = "Bright Eyes | " + label
    act = bpy.data.actions.new(name)
    act.use_fake_user = True
    act.use_frame_range = True
    act.frame_start = 1
    act.frame_end = ticks+1
    slot = act.slots.new(id_type="OBJECT", name=rig.name)
    layer = act.layers.new("Skeletal performance")
    strip = layer.strips.new(type="KEYFRAME")
    bag = strip.channelbags.new(slot)
    samples = np.empty((len(bones),10,ticks+1),np.float32)
    previous = {}
    for frame in range(ticks+1):
        world = {pb.name: Matrix((*targets[frame,j],(0,0,0,1))) for j,pb in enumerate(bones)}
        for j,pb in enumerate(bones):
            b = pb.bone
            opts = {} if not b.parent else dict(parent_matrix=world[b.parent.name],
                                                parent_matrix_local=b.parent.matrix_local)
            local = b.convert_local_to_pose(world[pb.name], b.matrix_local, invert=True, **opts)
            pos, q, scale = local.decompose()
            if frame and q.dot(previous[pb.name])<0:
                q.negate()
            previous[pb.name] = q
            samples[j,:,frame] = (*pos,*q,*scale)
    times = np.arange(1,ticks+2,dtype=np.float32)
    for j,pb in enumerate(bones):
        assert pb.rotation_mode == "QUATERNION"
        for prop,first,count in (("location",0,3),("rotation_quaternion",3,4),("scale",7,3)):
            for axis in range(count):
                values = samples[j,first+axis]
                curve = bag.fcurves.new(pb.path_from_id(prop), index=axis, group_name=pb.name)
                rows = 1 if np.ptp(values)<1.e-7 else ticks+1
                points = curve.keyframe_points
                points.add(rows)
                points.foreach_set("co",np.column_stack([times[:rows],values[:rows]]).ravel())
                for pt in points:
                    pt.interpolation = "LINEAR"
                curve.update()
    act.deselect_keys()
    return act


def set_action(rig, scene, act):
    anim = rig.animation_data_create()
    anim.action = act
    anim.action_slot = act.slots[0]
    scene.frame_start = 1
    scene.frame_end = round(act.frame_end)
    scene.frame_set(1)


def compare(scene, rig, folder, takes):
    worst = 0.
    for key, ticks, label in takes:
        ticks = int(ticks)
        act = bpy.data.actions["Bright Eyes | "+label]
        set_action(rig, scene, act)
        targets, bones = pose_data(rig,folder,key,ticks)
        for phase in (0,.15,.26,.44,.53,.64,.73,.82,1):
            i = round(ticks*phase)
            scene.frame_set(i+1)
            current = np.array([np.array(pb.matrix)[:3] for pb in bones])
            error = np.max(np.abs(current-targets[i]))
            assert error < .0015, (label,i,error)
            worst = max(worst,error)
    return worst


def one(source, exported, destination, key, verify):
    folder = exported / key
    base, title, dog, variant, pair, takes = read_model(folder)
    target = destination / (title+".blend")
    original = source / (base+".blend")
    assert target.resolve() != original.resolve()
    if not verify and target.exists():
        raise FileExistsError(target)
    path = target if verify else original
    bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False,use_scripts=False)
    scene = bpy.data.scenes[0]
    rig = bpy.data.objects["Shadow • puppet"]
    assert len(rig.pose.bones)==48
    if variant:
        fur(folder,verify)
        eyes(pair,dog,verify)
    if verify:
        assert len(bpy.data.actions)>=63
        worst = compare(scene,rig,folder,takes)
        print("REOPENED", title, len(bpy.data.actions), "actions, maximum matrix error", worst,flush=True)
        return
    scene.name = title+" | Shadow Studio"
    scene.render.fps = 60
    actions = [make_action(rig,folder,code,int(n),label) for code,n,label in takes]
    worst = compare(scene,rig,folder,takes)
    set_action(rig,scene,actions[1])
    scene.frame_set(round(actions[1].frame_end*.34))
    note = bpy.data.texts.new("00 | Creator looks and new performances")
    note.write(title+" on the "+base+" skeleton.\n\n")
    note.write("The Bright Eyes actions are keyed at 60 fps. Use the Action Editor to switch.\n")
    for item in actions:
        note.write(item.name+"\n")
    note.write("\nThis is the underlying puppet. The desktop renderer adds fitted costumes, articulated canine mouth parts, face shading and sound. See Art/Pipeline/Looks for the export recipe.\n")
    print("BAKED", title, len(bpy.data.actions), "actions, maximum matrix error", worst,flush=True)
    assert "FINISHED" in bpy.ops.wm.save_as_mainfile(filepath=str(target), check_existing=True,
                                                     compress=True, relative_remap=False)


def main(argv):
    source, exported, destination = [Path(p).resolve() for p in argv[:3]]
    verify = argv[3] == "--verify"
    keys = argv[4:] if verify else argv[3:]
    assert exported.is_dir() and source.is_dir() and source!=destination and keys
    destination.mkdir(parents=True,exist_ok=True)
    for key in keys:
        one(source,exported,destination,key,verify)


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--")+1:])
