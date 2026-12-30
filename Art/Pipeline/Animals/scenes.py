"""Build editable rigged Blender companions and verify saved copies.

Use a fresh staging directory, with scripts disabled. See the adjacent guide.
The 48 bind bones and the paw-pad inlays come from the original art.
"""
import sys
from pathlib import Path
import struct
import tempfile
import zlib

import bpy
import numpy as np

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parent
sys.path[:0] = [str(ROOT), str(ROOT.parent / "Looks")]
import bake
import canine
from coats import BASES, BOOK
import pond
import playroom
from ink import SHAPES, mouth
from sculpt import VERTEX, CENTRE, sculpt
from surface import bridge_head, shell, surface_y

MOUTH = "Whisker pads | lip and button nose"


def model(path):
    data = path.read_bytes()
    assert data[:8] == b"SHDWCAT1" and zlib.crc32(data[128:]) == struct.unpack_from("<I",data,12)[0]
    bones, clips, _, _, vc, ic, pc, _, pics, side, *offset = struct.unpack_from("<20I", data, 48)
    assert (bones, clips, side) == (48, 59, 256)
    def array(slot, dt, size):
        return np.frombuffer(data, dt, size, 128+offset[slot])
    verts = array(5,VERTEX,vc)
    idx = array(6,"<u4",ic)
    parts = array(7,"<u4",pc*4).reshape(-1,4)
    tex = array(9,"u1",pics*side*side*4).reshape(-1,side,side,4)
    return verts, idx, parts, tex


def coat(mesh, rgb):
    attr = mesh.color_attributes.new("Coat","FLOAT_COLOR","POINT")
    rgba = np.column_stack((rgb,np.ones(len(rgb)))).astype("f4")
    attr.data.foreach_set("color",rgba.ravel())
    mesh.update()
    assert not mesh.validate(verbose=True,clean_customdata=False)


def refit(ob,rig,verts,tri,readback):
    assert len(verts) > 0 and np.min(tri) == 0 and np.max(tri) == len(verts)-1
    v = verts["co"]
    rg = verts["dye"][:,0].astype("u4")
    color = np.column_stack([rg>>8, rg&255, verts["dye"][:,1]])/255.
    if readback:
        mesh = ob.data
        assert not mesh.validate(verbose=True,clean_customdata=False)
        xyz = np.empty((len(mesh.vertices),3),np.float32)
        mesh.vertices.foreach_get("co",xyz.ravel())
        assert np.allclose(xyz,v,atol=1.e-6), ob.name
        attr = mesh.color_attributes.get("Coat")
        rgba = np.empty((len(xyz),4),np.float32)
        attr.data.foreach_get("color",rgba.ravel())
        assert np.max(np.abs(rgba[:,:3]-color)) < 1.e-6
        indices = [rig.pose.bones[g.name].name for g in ob.vertex_groups]
        for j,pt in enumerate(mesh.vertices):
            w = {indices[g.group]:round(255*g.weight) for g in pt.groups}
            row = verts[j]
            expected = {rig.pose.bones[int(n)].name:int(k) for n,k in zip(row["bone"],row["w"]) if k}
            assert w == expected, (ob.name,j,w,expected)
        return
    data=bpy.data.meshes.new(ob.name + " | shaped")
    data.from_pydata(v.tolist(),[],tri.tolist(),shade_flat=False)
    data.materials.append(ob.data.materials[0])
    ob.data=data
    assert any(mod.type=="ARMATURE" for mod in ob.modifiers)
    ob.vertex_groups.clear()
    for bone in np.unique(verts["bone"][verts["w"]>0]):
        group=ob.vertex_groups.new(name=rig.pose.bones[int(bone)].name)
        share=(verts["w"]*(verts["bone"]==bone)).sum(axis=1)
        for k in np.unique(share):
            if k: group.add(np.flatnonzero(share==k).tolist(),int(k)/255.,"REPLACE")
    coat(data,color)


def place_inlays(design):
    # Keep the source UVs, editing the iris and its rim together. Match
    # the depth shift used when writing the live file, in rest space.
    old=lambda x,y,z: shell(x,y,z,BASES[design.base])
    new=lambda x,y,z: bridge_head(x,y,z,**design.params())
    for ob in bpy.data.objects:
        if not ob.name.startswith(("Honey eye","Whirlpool","Closed eyelid")): continue
        data=ob.data
        points=np.empty((len(data.vertices),3),np.float32)
        data.vertices.foreach_get("co",points.ravel())
        root=np.asarray(ob.matrix_world)
        xyz=(np.column_stack((points,np.ones(len(points))))@root.T)[:,:3]-CENTRE
        x,_,z=xyz.T.copy()
        if design.base=="Frankie":z=(z+.019)/.927
        if design.species=="rabbit": xyz[:,0]=.963*(x-np.sign(x)*.262)+np.sign(x)*.323
        if design.silhouette in playroom.STYLES:
            playroom.eyes(xyz,np.zeros(3),new,old,design)
        elif design.silhouette in pond.STYLES:
            pond.eyes(xyz,np.zeros(3),new,old,design)
        else:
            xyz[:,1]+=surface_y(xyz[:,0],z,new)-surface_y(x,z,old)
        back=np.column_stack((xyz+CENTRE,np.ones(len(points))))@np.linalg.inv(root).T
        data.vertices.foreach_set("co",back[:,:3].ravel().astype("f4"))
        data.update()
        assert not data.validate(verbose=True,clean_customdata=False)


def artwork(name, textures, readback):
    if name in ("Button","Bean","Ranger","Cinder","Pip","Freckles","Truffle","Bandit","Nutmeg","Ash","Rowan","Sage","Radar","Saffron",
                "Brook","Kelp","Noodle","Pretzel","Schnitzel","Onyx","Kodiak"):
        # A light crescent stays readable over a dark eye mask, including
        # when the face turns away from the key light.
        lid=bpy.data.materials["Lid"]
        emission=next(node for node in lid.node_tree.nodes if node.type=="EMISSION")
        pale=(*np.power((np.array([249,213,146])/255.+.055)/1.055,2.4),1.)
        if readback: assert np.allclose(emission.inputs["Color"].default_value,pale)
        else: emission.inputs["Color"].default_value=pale
    for slot,word in enumerate(("velvet","iris")):
        mat=next(m for m in bpy.data.materials if word in m.name)
        n=next(n for n in mat.node_tree.nodes if n.bl_idname=="ShaderNodeTexImage")
        image=n.image
        width,height=image.size
        # Preserve the 512 px source slot and map the live 256 px art to it.
        assert width==height and width%256==0
        k=width//256
        pixels=np.repeat(np.repeat(textures[slot,::-1],k,0),k,1).astype("f4")/255.
        title=name+ (" | fur" if not slot else " | eyes")
        if readback:
            assert image.packed_file and image.name==title, image.name
            data=np.empty_like(pixels)
            image.pixels.foreach_get(data.ravel())
            assert np.max(np.abs(data-pixels))<.006,(name,word,np.max(np.abs(data-pixels)))
        else:
            image.name=title
            image.pixels.foreach_set(pixels.ravel())
            image.update()
            image.pack()


def bunny(scene,rig,name,takes,folder,readback):
    shapes,faces,rgb=mouth(name)
    if readback:
        ob=bpy.data.objects[MOUTH]
        keys=ob.data.shape_keys.key_blocks
        assert len(keys)==len(shapes)
        for code,ticks,title in takes:
            bake.set_action(rig,scene,bpy.data.actions["Bright Eyes | "+title])
            track=np.fromfile(folder/(code+".voice"),"<f4")
            for t in (.1,.26,.509,.715,.831):
                index=round(t*int(ticks))
                scene.frame_set(1+index)
                values=np.array([k.value for k in list(keys)[1:]])
                a=np.clip(track[index],0.,1.)
                assert abs(values@SHAPES[1:]-a)<.0001,(code,index,values,a)
        return
    source=next(o for o in bpy.data.objects if o.name.startswith("04 ") and o.type=="MESH")
    ob=source.copy()
    ob.name=MOUTH
    data=bpy.data.meshes.new(MOUTH)
    data.from_pydata(shapes[0].tolist(),[],faces,shade_flat=False)
    data.materials.append(source.data.materials[0])
    ob.data=data
    scene.collection.objects.link(ob)
    ob.vertex_groups.clear()
    group=ob.vertex_groups.new(name=rig.pose.bones[5].name)
    group.add(list(range(len(rgb))),1.,"REPLACE")
    coat(data,rgb)
    bpy.data.objects["Mew"].hide_render=bpy.data.objects["Mew"].hide_viewport=True
    rig.pose.bones["Jaw"]["Articulation"]=0.
    ob.shape_key_add(name="Basis",from_mix=False)
    ob.data.shape_keys.use_relative=True
    for i,positions in enumerate(shapes[1:],1):
        key=ob.shape_key_add(name=f"Sniff and nibble | {i:02}",from_mix=False)
        key.points.foreach_set("co",positions.ravel())
        driver=key.driver_add("value").driver
        driver.type="SCRIPTED"
        var=driver.variables.new()
        var.name="v"
        var.type="SINGLE_PROP"
        var.targets[0].id_type="OBJECT"
        var.targets[0].id=rig
        var.targets[0].data_path=canine.VOICE
        a,b=SHAPES[i-1:i+1]
        c=SHAPES[i+1] if i+1<len(SHAPES) else 1.1
        driver.expression=f"max(0,min((v-{a})/({b}-{a}),({c}-v)/({c}-{b})))"
        assert driver.is_simple_expression
    canine.controls(folder,takes)


def one(source, live, tracks, dest, name, readback):
    folder=tracks/name
    design=BOOK[name]
    base,_,dog,_,_,takes=bake.read_model(folder)
    roaming = [label for code, _, label in takes if 201 <= int(code) < 300]
    pawed = design.species in ("cat","dog")
    lake = design.species in ("otter","ferret")
    woods = design.species in ("fox","rabbit","redPanda","raccoon")
    assert len(roaming)==(8 if pawed else 4 if lake else 5 if woods else 2)
    assert len(set(roaming))==len(roaming) and all(x.startswith("Free Roam | ") for x in roaming)
    slots=[int(code) for code,_,_ in takes]
    assert len(set(slots))==len(takes)
    assert len({title for _,_,title in takes})==len(takes), (name,"duplicate action titles")
    assert sorted(c for c in slots if 100<=c<200)==list(range(100,159))
    assert len([c for c in slots if 14<=c<100])==(8 if pawed else 3 if lake else 5 if woods else 2)
    assert (301 in slots)==(design.base=="Frankie") and 302 in slots
    assert len([c for c in slots if c<14])==10 and base==name
    target=dest/(name+".blend")
    if target.exists() and not readback: raise FileExistsError(target)
    if readback:
        record=model(live/(name+".cat"))
    else:
        # Generate the new volumes inside Blender as well. Compare the
        # topology, coordinates, weights and paint with the staged player.
        with tempfile.TemporaryDirectory() as build:
            sculpt(live,name,Path(build))
            record=model(Path(build)/(name+".cat"))
            reference=model(live/(name+".cat"))
            for index in (1,2,3): assert np.array_equal(record[index],reference[index])
            for field in ("co","n","w","bone","dye"):
                assert np.allclose(record[0][field],reference[0][field],atol=2e-5), (name,field)
    verts,idx,parts,pictures=record
    file=target if readback else source/(design.base+".blend")
    assert "FINISHED" in bpy.ops.wm.open_mainfile(filepath=str(file),load_ui=False,use_scripts=False)
    scene=bpy.data.scenes[0]
    rig=bpy.data.objects["Shadow • puppet"]
    assert len(rig.pose.bones)==48
    fur=sorted((o for o in bpy.data.objects if o.type=="MESH" and o.name.startswith(("01 ","03 ","04 ","05 "))),key=lambda o:o.name)
    assert len(fur)==(3 if not dog else 4 if design.base=="Koda" else 6)
    for ob,(start,count,_,_) in zip(fur,parts):
        tri=idx[start:start+count].reshape(-1,3)
        refit(ob,rig,verts[tri.min():tri.max()+1],tri-tri.min(),readback)
    artwork(name,pictures,readback)
    if not readback:
        place_inlays(design)
        scene.name=name+" | "+design.breed
        scene.render.filepath="//Frames/"
        scene.render.fps=60
        for act in list(bpy.data.actions):
            bpy.data.actions.remove(act)
        for ob in bpy.data.objects:
            if ob.name.startswith(("Tangerine","Firefly")):
                ob.hide_render=ob.hide_viewport=True
        for code,ticks,title in takes:
            bake.make_action(rig,folder,code,int(ticks),title)
    assert len(bpy.data.actions)==len(takes)
    if dog:
        v,tri,poses=canine.surface(folder)
        if not readback:
            head=canine.attach(scene,rig,v,tri,poses[0])
            canine.bind(head,rig,poses)
            canine.controls(folder,takes)
        worst=canine.check(scene,rig,bpy.data.objects[canine.HEAD],folder,takes,poses)
    else:
        bunny(scene,rig,name,takes,folder,readback)
        worst=bake.compare(scene,rig,folder,takes)
    if not readback:
        note=bpy.data.texts.new("00 | "+name)
        note.write(name+" · "+design.breed+"\n\n")
        note.write("Choose an action in the Action Editor. The first 59 are the native movement slots. ")
        note.write("The rest are greetings and costume performances. Prop scenes are separate. ")
        note.write("Select Jaw to edit its Articulation channel. ")
        note.write("For a canine use Jaw Y scale to open the mouth. Automatic scripts can stay off.\n\n")
        for _,n,label in takes: note.write(label+"    1–"+str(int(n)+1)+"\n")
        bake.set_action(rig,scene,bpy.data.actions["Bright Eyes | "+takes[0][2]])
        scene.frame_set(24)
        assert "FINISHED" in bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True,relative_remap=False)
    print("VERIFIED" if readback else "MADE",name,len(takes),"actions, max error",worst,flush=True)


if __name__=="__main__":
    source,live,stage,destination,*names=sys.argv[sys.argv.index("--")+1:]
    readback="--verify" in names
    if readback: names.remove("--verify")
    dest=Path(destination)
    dest.mkdir(parents=True,exist_ok=True)
    for name in names or BOOK:
        one(Path(source),Path(live),Path(stage),dest,name,readback)
