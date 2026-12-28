"""Optional, compact Blender performance studies.

Each detachable object carries a 60 fps transform track sampled from the live
costume on the same rig. No simulation, handlers or external files at playback.
"""
from pathlib import Path
from math import radians
import sys
import bpy
import numpy as np
from mathutils import Matrix

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from bake import eyes, read_model, set_action
from textiles import space_coat, costume
import encore

# Use vertex-painted carriers so the props can reuse the same light rig.
SHOW = {
    "Pebble": (14,"Gnarp Gnarp",.39,.615),
    "Mango": (15,"Keyboard Cat",.352,.762),
    "Mochi": (16,"Banana Cat",.403,.687),
    "Dumpling": (17,"Bread Cat",.506,.70),
    "Sunny": (18,"Geeble",.47,.616),
    "shiba": (19,"Doge",.48,.716),
    "Biscuit": (20,"No Take Only Throw",.456,.618),
    "Koda": (21,"Long Nose",.538,.794)
}


# Use the names of the pieces in the Outliner. The rows here are the
# head, a back attachment and the unweighted accessory rows in MemeKit.cpp.
PIECES = {
    14: {5:"Comet tiara", 43:"Antenna.L", 44:"Antenna.R"},
    15: {5:"Headphones", 43:"Keyboard", 44:"Bass keys", 45:"Treble keys"},
    16: {5:"Banana stem", 43:"Peel.L", 44:"Peel.R", 45:"Tear.L", 46:"Tear.R"},
    17: {5:"Toast", 43:"Butter"},
    18: {2:"Flying saucer", 5:"Antenna mounts", 43:"Saturn.L", 44:"Saturn.R"},
    19: {43:"WOW badge"},
    20: {5:"Headband", 43:"Tennis ball"},
    21: {2:"Snack tin", 5:"Cap", 43:"Potato chip"}
}


def gear(folder,number):
    file = folder/str(number)
    data = np.fromfile(file.with_suffix(".vtx"),dtype=[("co","<f4",3),("normal","<f4",3),
                       ("dye","<f4",2),("bones","B",4),("weights","B",4)])
    faces = np.fromfile(file.with_suffix(".tri"),"<u4").reshape(-1,3)
    assert len(faces) and faces.max()<len(data) and np.all(data["weights"][:,0]==255)
    grouping = data["bones"][:,0]
    assert np.all(grouping[faces]==grouping[faces[:,0],None])
    for joint in np.unique(grouping):
        selected = faces[grouping[faces[:,0]]==joint]
        ids,local = np.unique(selected.ravel(),return_inverse=True)
        parts = data[ids]
        # Weld the coincident pole vertices of each tiny dome. Preserve
        # pigment boundaries and orient both ribbons and caps outwards.
        _,keep,weld = np.unique(np.column_stack([parts["co"].round(6),parts["dye"]]),
                                axis=0,return_index=True,return_inverse=True)
        tri = weld.ravel()[local].reshape(-1,3)
        coord = parts["co"][keep]
        points = coord[tri]
        normal = np.cross(points[:,1]-points[:,0],points[:,2]-points[:,0])
        flip = (normal*parts["normal"][keep][tri].mean(axis=1)).sum(axis=1)<0
        tri[flip] = tri[flip][:,[0,2,1]]
        tri = tri[np.linalg.norm(normal,axis=1)>1.e-10]
        # Neighbouring strokes share a round terminal on the WOW badge.
        # After welding, keep a single shell at each shared endpoint.
        _,unique = np.unique(np.sort(tri,axis=1),axis=0,return_index=True)
        tri = tri[np.sort(unique)]
        rg,blue = parts["dye"][keep].astype(np.uint32).T
        color = np.column_stack([rg>>8,rg&255,blue,np.full(len(coord),255)]).astype(np.float32)/255.
        yield int(joint),coord,tri,color


def centre(vertices):
    origin = np.eye(4)
    origin[:3,3] = (vertices.min(axis=0)+vertices.max(axis=0))*.5
    return origin


def accessory(scene,rig,code,joint,name,mat,vertices,faces,rgba,poses):
    # A bone carries any non-uniform body stretch. Only the small movement
    # relative to that bone goes into the object's own transform channels.
    anchor = joint if joint < 43 else (0 if code in encore.FLOOR else 5)
    bone = list(rig.pose.bones)[anchor]
    origin = centre(vertices)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata((vertices-origin[:3,3]).tolist(),[],faces.tolist(),shade_flat=False)
    mesh.materials.append(mat)
    color = mesh.color_attributes.new("Coat","FLOAT_COLOR","POINT")
    color.data.foreach_set("color",rgba.ravel())
    mesh.update()
    assert not mesh.validate(verbose=True,clean_customdata=False)
    part = bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(part)
    part.rotation_mode = "QUATERNION"
    part.parent = rig
    part.parent_type = "BONE"
    part.parent_bone = bone.name
    part.parent_bone_head_tail_factor = 0.
    inverse = np.linalg.inv(np.asarray(bone.bone.matrix_local))
    prev = None
    for frame,pose in enumerate(poses if joint>=43 else poses[:1],1):
        parent = np.vstack((pose[anchor],(0,0,0,1)))
        piece = np.vstack((pose[joint],(0,0,0,1)))
        local = inverse @ np.linalg.solve(parent,piece) @ origin
        loc,rot,scale = Matrix(local).decompose()
        if prev is not None and prev.dot(rot)<0:
            rot.negate()
        prev=rot
        part.location,part.rotation_quaternion,part.scale = loc,rot,scale
        for path in ("location","rotation_quaternion","scale"):
            assert part.keyframe_insert(data_path=path,frame=frame)


def ink_costume(body,code):
    """Shadow's texture contains his black fur and the lighting together.

    Give only the dressed surface a new shader, keeping the original texture
    and ambient occlusion under a coverage mask. The same material reads the
    opaque vertex paint on the bow. Never recolor the head, tail or eyes.
    """
    mesh=body.data
    original=mesh.materials[0]
    if mesh.color_attributes.get("Coat") is not None:
        return
    assert code==42 and "velvet" in original.name
    points=np.empty((len(mesh.vertices),3),np.float32)
    mesh.vertices.foreach_get("co",points.ravel())
    over_black=costume(code,points,np.zeros_like(points))
    over_white=costume(code,points,np.ones_like(points))
    # C(fur) = coverage * dyed fabric + (1 - coverage) * fur
    opacity=np.clip(1-(over_white-over_black).mean(axis=1),0.,1.)
    assert opacity.max()>.99 and opacity[points[:,2]<.22].max()<1.e-5
    dye=np.clip(over_black/np.maximum(.00001,opacity[:,None]),0.,1.)
    a=mesh.color_attributes.new("Coat","FLOAT_COLOR","POINT")
    a.data.foreach_set("color",np.column_stack((dye,opacity)).astype(np.float32).ravel())
    mesh.update()
    mat=original.copy()
    mat.name="Clap Club • varsity jacket and ribbons"
    mesh.materials[0]=mat
    tree=mat.node_tree
    mix=next(n for n in tree.nodes if n.type=="MIX_RGB")
    silk=mix.inputs[1].links[0].from_socket
    normal=next(n for n in tree.nodes if n.type=="VECT_TRANSFORM").outputs[0]
    def node(kind,label,x,y):
        n=tree.nodes.new("ShaderNode"+kind)
        n.label,n.location=label,(x,y)
        return n
    paint=node("Attribute","Ribbon dye and coverage",-1240,-530)
    paint.attribute_name="Coat"
    pigment=node("Gamma","Dye to linear",-974,-530)
    pigment.inputs["Gamma"].default_value=2.2
    dot=node("VectorMath","Soft light from top left",-980,-304)
    dot.operation="DOT_PRODUCT"
    dot.inputs[1].default_value=(-.42,.68,.60)
    light=node("Math","Felt",-733,-315)
    light.operation="MULTIPLY_ADD"
    light.inputs[1].default_value=.35
    light.inputs[2].default_value=.72
    cloth=node("MixRGB","Fabric shading",-523,-357)
    cloth.blend_type="MULTIPLY"
    cloth.inputs[0].default_value=1.
    mask=node("MixRGB","Fur under fabric",-222,158)
    link=tree.links.new
    link(paint.outputs["Color"],pigment.inputs[0])
    link(normal,dot.inputs[0])
    link(dot.outputs["Value"],light.inputs[0])
    link(pigment.outputs[0],cloth.inputs[1])
    link(light.outputs[0],cloth.inputs[2])
    link(paint.outputs["Alpha"],mask.inputs[0])
    link(silk,mask.inputs[1])
    link(cloth.outputs[0],mask.inputs[2])
    link(mask.outputs[0],mix.inputs[1])


def check_dye(ob):
    attr=ob.data.color_attributes["Coat"]
    pigment=np.empty((len(attr.data),4),np.float32)
    attr.data.foreach_get("color",pigment.ravel())
    assert pigment[:,:3].max()>.1 and pigment[:,3].max()>.99,ob.name
    tree=ob.data.materials[0].node_tree
    assert any(n.type=="ATTRIBUTE" and n.attribute_name=="Coat" and
               n.outputs["Color"].is_linked for n in tree.nodes),ob.name


def dress(code,dog,folder):
    # The coat attribute lives on the unposed surface. Clothes stay with
    # the body during a turn and the existing paw weights remain untouched.
    visitor = code in (14,18)
    if visitor:
        iris = 0xffc544 if dog else 0x7deeff
        eyes((iris,iris),dog,False)
    for ob in bpy.data.objects:
        if ob.type != "MESH" or ob.hide_render:
            continue
        body = ob.name.startswith("01 ")
        face = ob.name == "Live muzzle and crown"
        ear = ob.name.startswith("05 ") and "ear" in ob.name.lower()
        if not body and not (visitor and (ob.name.startswith(("03 ","04 ")) or face or ear)):
            continue
        a = ob.data.color_attributes.get("Coat")
        if a is None:
            if body: ink_costume(ob,code)
            continue
        colors = np.empty((len(a.data),4),np.float32)
        a.data.foreach_get("color",colors.ravel())
        fur = colors[:,:3]
        adjusted = space_coat(dog,fur) if visitor else fur
        if face:
            raw = np.fromfile(folder/"head.vtx",np.uint8).reshape(-1,40)
            preserve = (raw[:,32]>=51) | (colors[:,1]<.19)
            adjusted[preserve] = fur[preserve]
        if body:
            points = np.empty((len(ob.data.vertices),3),np.float32)
            ob.data.vertices.foreach_get("co",points.ravel())
            adjusted = costume(code,points,adjusted)
            assert np.array_equal(adjusted[points[:,2]<.22],
                                  space_coat(dog,fur)[points[:,2]<.22] if visitor else fur[points[:,2]<.22])
        assert np.isfinite(adjusted).all() and adjusted.min()>=0 and adjusted.max()<=1
        colors[:,:3] = adjusted
        a.data.foreach_set("color",colors.ravel())
        ob.data.update()


def snout(folder):
    distance = np.fromfile(folder/"bridge.f32","<f4")
    tip = -distance[-1]
    def ease(a,b,u):
        x = np.clip((u-a)/(b-a),0.,1.)
        return x*x*(3-2*x)
    for ob in bpy.data.objects:
        if ob.name!="Live muzzle and crown" and not ob.name.startswith("05 "):
            continue
        data = ob.data
        base = np.empty((len(data.vertices),3),np.float32)
        data.vertices.foreach_get("co",base.ravel())
        delta = ease(1.09,tip-.075,-base[:,1])*(1-ease(1.396,1.53,base[:,2]))
        base[:,1] -= .5*delta
        if not data.shape_keys:
            ob.shape_key_add(name="Basis",from_mix=False)
        reach = ob.shape_key_add(name="Follow the scent",from_mix=False)
        reach.points.foreach_set("co",base.ravel())
        for i,extent in enumerate(distance[:-1]):
            reach.value = 2*float(extent)
            assert reach.keyframe_insert(data_path="value",frame=i+1)


def study(root,staging,destination,key,proof):
    code,name,first,second = SHOW[key]
    folder = staging/key.split("@")[0]
    _,title,dog,_,_,actions = read_model(folder)
    _,last,label = next(a for a in actions if int(a[0])==code)
    frames = int(last)+1
    poses = np.fromfile(folder/(str(code)+".f32"),"<f4").reshape(frames,48,3,4)
    source = root/(title+".blend")
    target = destination/(name+".blend")
    assert target.resolve()!=source.resolve()
    if proof is None and target.exists(): raise FileExistsError(target)
    bpy.ops.wm.open_mainfile(filepath=str(target if proof else source),load_ui=False,use_scripts=False)
    scene = bpy.data.scenes[0]
    rig = bpy.data.objects["Shadow • puppet"]
    action = bpy.data.actions["Bright Eyes | "+label]
    set_action(rig,scene,action)
    pivot = bpy.data.objects["Studio pivot"]
    hero = {21:52,15:7,22:7,27:42,31:29}.get(code,16)
    if proof is None:
        # Other actions stay intact in the complete pet file.
        for old in list(bpy.data.actions):
            if old!=action: bpy.data.actions.remove(old)
        for ob in bpy.data.objects:
            if ob.name.startswith(("Tangerine","Firefly")):
                ob.hide_render=ob.hide_viewport=True
        dress(code,dog,folder)
        if code==21: snout(folder)
        body = next(o for o in bpy.data.objects if o.name.startswith("01 ") and o.type=="MESH")
        mat = body.data.materials[0]
        for joint,verts,faces,rgba in gear(folder,code):
            accessory(scene,rig,code,joint,f"{name} | {PIECES[code][joint]}",mat,verts,faces,rgba,poses)
        scene.name = name+" | "+label
        scene.timeline_markers.clear()
        for frame,marker in [(1,"Ready"),(round(first*(frames-1))+1,label),
                             (round(second*(frames-1))+1,"Follow through"),(frames,"Settle")]:
            scene.timeline_markers.new(marker,frame=frame)
        note = bpy.data.texts.new("00 | Costume study")
        note.write(name+" on "+title+". Moving props have separate keys relative to the body bones. "
                   "The costume is painted on the body. The app draws finer stitching, glints, signs and sound. "
                   "Use the full pet file for other movements.\n")
        scene.render.filepath = "//Frames/"
        scene.frame_set(1+round(first*(frames-1)))
        pivot.rotation_euler[2] = radians(hero)
        destination.mkdir(parents=True,exist_ok=True)
        assert "FINISHED" in bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True,relative_remap=False)
        print("STAGED",name,frames,"frames",flush=True)
        return
    assert len(rig.pose.bones)==48
    if code in (14,18):
        eyes((0,0),dog,True)
    objects = {}
    check_dye(next(o for o in bpy.data.objects if o.name.startswith("01 ") and o.type=="MESH"))
    for joint,verts,_,_ in gear(folder,code):
        ob = bpy.data.objects[f"{name} | {PIECES[code][joint]}"]
        assert len(ob.data.vertices)==len(verts)
        check_dye(ob)
        objects[joint] = (ob,np.linalg.inv(centre(verts)))
    assert set(objects)==set(PIECES[code])
    worst = 0.
    for frame in range(frames):
        scene.frame_set(frame+1)
        for joint,(ob,offset) in objects.items():
            pose = np.asarray(ob.matrix_world)[:3] @ offset
            delta = np.max(np.abs(pose-poses[frame,joint]))
            assert delta < .0015,(name,frame,joint,delta)
            worst = max(worst,delta)
    scene.render.resolution_x=scene.render.resolution_y=320
    scene.render.resolution_percentage=100
    scene.render.image_settings.file_format="PNG"
    scene.render.image_settings.color_mode="RGBA"
    scene.render.film_transparent=True
    proof.mkdir(parents=True,exist_ok=True)
    for i,(angle,phase) in enumerate(((hero,first),(-64,second),(149,first),(-15,.63))):
        pivot.rotation_euler[2]=radians(angle)
        scene.frame_set(1+round((frames-1)*phase))
        scene.render.filepath=str(proof/f"{code}-{i}.png")
        bpy.ops.render.render(write_still=True)
    print("REVIEWED",name,frames,"frames",len(objects),"objects, maximum error",worst,flush=True)


if __name__=="__main__":
    args=sys.argv[sys.argv.index("--")+1:]
    if "--families" in args:
        args.remove("--families")
        SHOW.update(encore.SHOW)
        PIECES.update(encore.PIECES)
    folders=[Path(v).resolve() for v in args[:3]]
    verify=args[3]=="--verify"
    proof=Path(args[4]).resolve() if verify else None
    for key in args[5 if verify else 3:]:
        for casting in SHOW:
            if casting.split("@")[0]==key: study(*folders,casting,proof)
