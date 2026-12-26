"""Fit the desktop dog's curved lip line, lower jaw and tongue to a Studio copy.

Run after the ordinary rig bake. Keep the old inlays and original crown hidden
and intact in the copy. The artist still animates the same 48 bones.
"""
from pathlib import Path
import sys
import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from bake import read_model, compare, set_action

OPENING = 'pose.bones["Jaw"].scale[1]'
VOICE = 'pose.bones["Jaw"]["Articulation"]'
HEAD = "Live muzzle and crown"
LABELS = ("Pant", "Call", "Lick")
STEPS = 8


def surface(folder):
    vertices = np.fromfile(folder/"head.vtx",dtype=[
        ("point","<f4",3), ("normal","<f4",3), ("dye","<f4",2), ("bone","B",4), ("weight","B",4)])
    triangles = np.fromfile(folder/"head.tri","<u4").reshape(-1,3)
    keys = np.fromfile(folder/"head.f32","<f4").reshape(1+3*STEPS,len(vertices),3)
    assert len(vertices) and triangles.max()<len(vertices) and np.isfinite(keys).all()
    assert np.all(vertices["weight"].sum(axis=1)==255)
    assert not np.any(np.diff(np.sort(triangles),axis=1)==0)
    return vertices,triangles,keys


def attach(scene,rig,verts,tris,rest):
    old = next(o for o in bpy.data.objects if o.name.startswith("04 ") and o.type=="MESH")
    data = bpy.data.meshes.new(HEAD)
    data.from_pydata(rest.tolist(),[],tris.tolist(),shade_flat=False)
    data.materials.append(old.data.materials[0])
    # Copy the existing carrier with its armature modifier and transform.
    ob = old.copy()
    ob.name = HEAD
    ob.data = data
    scene.collection.objects.link(ob)
    assert any(m.type=="ARMATURE" for m in ob.modifiers)
    for source in (old,bpy.data.objects["Mew"]):
        source.hide_render = source.hide_viewport = True
    # Return the engine's temporary facial-point weights to Head. Their
    # relative deformations are stored in the keys below. Preserve ear skin.
    bones = verts["bone"].copy()
    bones[bones>=48] = 5
    weights = verts["weight"]
    ob.vertex_groups.clear()
    for number in np.unique(bones[weights>0]):
        assert number in (5,7,12)
        name = rig.pose.bones[int(number)].name
        group = ob.vertex_groups.new(name=name)
        share = (weights*(bones==number)).sum(axis=1)
        for value in np.unique(share):
            if value:
                group.add(np.flatnonzero(share==value).tolist(),int(value)/255,"REPLACE")
    # The tongue vertices carry their own warm pigment in the very same
    # dyed format. Keep the slight crease under the black nose.
    rg = verts["dye"][:,0].astype(np.uint32)
    colors = np.column_stack([rg>>8,rg&255,verts["dye"][:,1]])/255.
    x,y,z = verts["point"].T
    line = (np.abs(x)<.015) & (y<-1.28) & (z>1.19) & (z<1.267)
    colors[line] *= .32
    attr = data.color_attributes.new("Coat","FLOAT_COLOR","POINT")
    rgba = np.column_stack([colors,np.ones(len(verts))])
    attr.data.foreach_set("color",rgba.ravel().astype(np.float32))
    data.update()
    assert not data.validate(verbose=True,clean_customdata=False)
    return ob


def bind(ob,rig,shapes):
    jaw = rig.pose.bones["Jaw"]
    jaw["Articulation"] = 0.
    for path in (OPENING,VOICE):
        assert np.isfinite(rig.path_resolve(path))
    ob.shape_key_add(name="Basis",from_mix=False)
    ob.data.shape_keys.use_relative = True
    # Triangular weights interpolate adjacent sculpts. Use simple arithmetic
    # so the rig also works with automatic script execution turned off.
    weights = ("1-max(0,min(1,v/0.47))-max(0,-v)", "max(0,min(1,v/0.47))", "max(0,-v)")
    for lane,mode in enumerate(LABELS):
        for i in range(1,STEPS+1):
            key = ob.shape_key_add(name=f"{mode} {i:02}",from_mix=False)
            key.points.foreach_set("co",shapes[lane*STEPS+i].ravel())
            curve = key.driver_add("value")
            driver = curve.driver
            driver.type = "SCRIPTED"
            for symbol,path in (("j",OPENING),("v",VOICE)):
                var = driver.variables.new()
                var.name = symbol
                var.type = "SINGLE_PROP"
                target = var.targets[0]
                target.id_type = "OBJECT"
                target.id = rig
                target.data_path = path
            driver.expression = (f"max(0,1-abs(min(8,max(0,(j-0.04)*8/0.93))-{i}))"
                                 f"*({weights[lane]})")
            assert driver.is_simple_expression


def controls(folder,takes):
    # Give older actions a neutral articulation. Switching away from a kiss
    # halfway through should not leave a tongue curled against the nose.
    tracks = {"Bright Eyes | "+label: folder/(code+".voice") for code,_,label in takes}
    for act in bpy.data.actions:
        if not act.layers or not act.layers[0].strips:
            continue
        bags = act.layers[0].strips[0].channelbags
        if not bags:
            continue
        values = np.fromfile(tracks[act.name],"<f4") if act.name in tracks else np.zeros(1,np.float32)
        if "bark" in act.name.lower() or "howl" in act.name.lower():
            values = np.ones(1,np.float32)
        curve = bags[0].fcurves.new(VOICE,index=0,group_name="Jaw")
        points = curve.keyframe_points
        points.add(len(values))
        samples = np.column_stack([np.arange(1,len(values)+1),values]).ravel().astype(np.float32)
        points.foreach_set("co",samples)
        for point in points:
            point.interpolation = "LINEAR"
        curve.update()


def check(scene,rig,ob,folder,takes,shapes):
    data = ob.data
    keys = data.shape_keys.key_blocks
    assert len(keys)==len(shapes) and len(rig.pose.bones)==48
    copy = np.empty(shapes.shape[1]*3,np.float32)
    for i,key in enumerate(keys):
        key.points.foreach_get("co",copy)
        assert np.max(np.abs(copy-shapes[i].ravel())) < .000002
    bounds = [0.,0.,0.]
    for code,ticks,title in takes:
        set_action(rig,scene,bpy.data.actions["Bright Eyes | "+title])
        for fraction in (.05,.19,.32,.41,.474,.5,.61,.704,.75,.89):
            scene.frame_set(1+round(int(ticks)*fraction))
            opening = rig.path_resolve(OPENING)
            voice = rig.path_resolve(VOICE)
            degree = max(0.,min(8.,(opening-.04)*8/.93))
            mix = max(0.,min(1.,voice/.47))
            amounts = (1-mix-max(0.,-voice),mix,max(0.,-voice))
            for lane,weight in enumerate(amounts):
                for i in range(1,9):
                    expected = max(0.,1-abs(degree-i))*weight
                    value = keys[lane*8+i].value
                    assert abs(value-expected)<.0001,(title,fraction,lane,i,value,expected,opening,voice)
                    bounds[lane]=max(bounds[lane],value)
    assert min(bounds)>.25,bounds
    return compare(scene,rig,folder,takes)


def fit(src,stage,destination,key,verify):
    folder = stage/key
    _,title,dog,_,_,takes = read_model(folder)
    if not dog:
        return
    dest = destination/(title+".blend")
    source = src/(title+".blend")
    assert dest.resolve()!=source.resolve()
    if not verify and dest.exists(): raise FileExistsError(dest)
    bpy.ops.wm.open_mainfile(filepath=str(dest if verify else source),load_ui=False,use_scripts=False)
    scene = bpy.data.scenes[0]
    rig = bpy.data.objects["Shadow • puppet"]
    verts,tris,shapes=surface(folder)
    if not verify:
        ob = attach(scene,rig,verts,tris,shapes[0])
        bind(ob,rig,shapes)
        controls(folder,takes)
        note = bpy.data.texts.new("00 | Canine mouth")
        note.write("Choose Jaw in Pose Mode. Its Y scale opens the mouth. The Articulation "
                   "property blends pant at 0, call at 1 and lick at -1. The original crown "
                   "and flat insert remain hidden. The visible surface has 24 editable shapes.\n")
    result = check(scene,rig,bpy.data.objects[HEAD],folder,takes,shapes)
    if not verify:
        set_action(rig,scene,bpy.data.actions["Bright Eyes | Puppy kisses"])
        scene.frame_set(30)
        destination.mkdir(parents=True,exist_ok=True)
        assert "FINISHED" in bpy.ops.wm.save_as_mainfile(filepath=str(dest),compress=True,relative_remap=False)
    print("FITTED" if not verify else "VERIFIED",title,len(verts),"vertices, 24 keys, max rig error",result,flush=True)


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--")+1:]
    roots = [Path(v).resolve() for v in args[:3]]
    verify = args[3]=="--verify"
    for name in args[4 if verify else 3:]:
        fit(*roots,name,verify)
