"""An editable, 60 fps rehearsal from real sc_pop frames.

The loaded master is never overwritten. The body is an ordinary rig action.
The pool, six swept crests and eight droplets are separate keyed meshes.
"""
import math
from pathlib import Path
import sys
import tempfile

import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Looks"))
from bake import make_action, set_action, pose_data

TITLE = "Balloon pop"
MARKS = [(19, "Smile"), (32, "Surprise"), (45, "Full"), (48, "Splash"),
         (52, "Crests"), (61, "Hold"), (65, "Return"), (75, "Spring"),
         (83, "Land"), (94, "Ear flick")]


def read(path):
    data, impact = [], {}
    with path.open() as f:
        rgb = int(next(f))
        for line in f:
            frame, bones, yaw, age, amount = map(float, line.split())
            assert frame == len(data)+1 and bones == 48
            if amount > 0:
                impact[int(frame)] = (age, amount)
            data.append([list(map(float, next(f).split())) for _ in range(48)])
    assert len(data) == 121 and min(impact) == 48
    return np.asarray(data).reshape(-1,48,3,4), impact, rgb, yaw


def write_track(rig, source, folder):
    # The drawing copy can apply one nonuniform stretch in world space to
    # all face parts. Ordinary pose channels can store rotation and scale
    # but no shear. Keep every animated pivot and project only the linear
    # component onto orthogonal axes using the nearest proper rotation.
    rest = np.array([np.array(pb.bone.matrix_local) for pb in rig.pose.bones])
    targets = source @ rest
    linear = targets[:,:,:,:3]
    left, _, right = np.linalg.svd(linear)
    rot = left @ right
    assert np.min(np.linalg.det(rot)) > 0
    scale = np.sum(rot * linear, axis=2, keepdims=True)
    corrected = rot * scale
    delta = np.max(np.abs(linear-corrected),axis=(1,2,3))
    # Only the pressure, snap and recoil can require this conversion.
    assert all(31 <= i+1 <= 78 for i in np.flatnonzero(delta > .0001))
    targets[:,:,:,:3] = corrected
    clean = targets @ np.linalg.inv(rest)
    array = clean.astype("<f4")
    assert np.isfinite(array).all()
    array.tofile(folder/"pop.f32")
    return array.astype(np.float64)


def surfaces(rig):
    """The rest cage and normalized weights for each puppet part."""
    lookup = {b.name:i for i,b in enumerate(rig.pose.bones)}
    for ob in bpy.data.objects:
        if ob.type != "MESH" or ob.name.startswith(("Tangerine","Firefly")):
            continue
        if not any(mod.type=="ARMATURE" for mod in ob.modifiers):
            continue
        indices = {g.index:lookup[g.name] for g in ob.vertex_groups}
        vertices = ob.data.vertices
        rest = np.empty((len(vertices),3),np.float32)
        vertices.foreach_get("co",rest.ravel())
        weights = np.zeros((len(vertices),len(lookup)))
        for i,vertex in enumerate(vertices):
            for link in vertex.groups:
                weights[i,indices[link.group]] = link.weight
        keep = np.flatnonzero(np.any(weights,axis=0))
        assert len(keep) and keep[-1]<43,ob.name
        total = weights.sum(axis=1,keepdims=True)
        assert np.max(np.abs(total-1))<.001,ob.name
        yield ob, rest, weights[:,keep]/total, keep


def weighted(frame, blend, keep):
    return (blend @ frame[keep].reshape(len(keep),12)).reshape(-1,3,4)


def transformed(field, points):
    return np.einsum("nij,nj->ni",field[:,:,:3],points)+field[:,:,3]


def shape_corrections(rig, track, projected):
    # Give each joint an ordinary editable rotation and scale. Only on frames
    # where the engine also shears the skin, precompensate in bind space.
    # For each rest vertex v solve the local affine equation B(v') = A(v).
    # A uses the original live pose and B the channels that Blender can key.
    changed = np.flatnonzero(np.max(np.abs(projected-track),axis=(1,2,3))>1.e-6)
    keyed = set()
    count = 0
    for ob, rest, weights, keep in surfaces(rig):
        assert not ob.data.shape_keys,ob.name
        for i in changed:
            src = weighted(track[i],weights,keep)
            dest = weighted(projected[i],weights,keep)
            offset = transformed(src-dest,rest)
            if np.max(np.abs(offset)) < .000006:
                continue
            delta = np.linalg.solve(dest[:,:,:3],offset[:,:,None])[:,:,0]
            assert np.isfinite(delta).all() and np.max(np.abs(delta))<1.,(ob.name,i)
            if not ob.data.shape_keys:
                ob.shape_key_add(name="Basis",from_mix=False)
                ob.data.shape_keys.use_relative = True
            key = ob.shape_key_add(name=f"Pressure {i+1:03}",from_mix=False)
            key.points.foreach_set("co",(rest+delta).astype(np.float32).ravel())
            for frame,value in ((i,0.),(i+1,1.),(i+2,0.)):
                key.value = value
                assert key.keyframe_insert(data_path="value",frame=int(frame))
            keyed.add(i)
            count += 1
    print("Restored stretch on",len(keyed),"frames using",count,"corrective keys",flush=True)


def verify_surface(scene,rig,track):
    # Compare the evaluated skin to the source on every sample, before
    # smoothing. Restore all viewport settings before rendering the proofs.
    pieces = list(surfaces(rig))
    assert len(pieces)>=3
    hidden = [m for ob,_,_,_ in pieces for m in ob.modifiers if m.type=="SUBSURF" and m.show_viewport]
    worst = 0.
    try:
        for mod in hidden: mod.show_viewport = False
        for i,pose in enumerate(track):
            scene.frame_set(i+1)
            graph = bpy.context.evaluated_depsgraph_get()
            for ob,rest,weights,keep in pieces:
                live = transformed(weighted(pose,weights,keep),rest)
                actual = np.empty_like(rest)
                verts = ob.evaluated_get(graph).data.vertices
                assert len(verts)==len(actual),(ob.name,len(verts),len(actual))
                verts.foreach_get("co",actual.ravel())
                error = np.max(np.abs(live-actual))
                assert error<.00015,(ob.name,i+1,error)
                worst=max(worst,error)
    finally:
        for mod in hidden: mod.show_viewport=True
    print("Verified",sum(len(v) for _,v,_,_ in pieces),"vertices per frame on",len(pieces),
          "surfaces, maximum position error",worst,flush=True)


def axis_mesh(name, material, rgb, point, rows=14, sides=32):
    # Each cross section of the rounded surfaces shares its seam. One
    # vertex per end cap avoids degenerate pole rings.
    verts = [point(0.,0.)]
    for j in range(1, rows):
        verts.extend(point(j/rows,math.tau*k/sides) for k in range(sides))
    verts.append(point(1.,0.))
    faces = []
    for k in range(sides):
        a, b = 1+k, 1+(k+1)%sides
        faces.append((0,b,a))
        for j in range(rows-2):
            faces.append((a,b,b+sides,a+sides))
            a += sides
            b += sides
        faces.append((a,b,len(verts)-1))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces, shade_flat=False)
    mesh.materials.append(material)
    colors = mesh.color_attributes.new("Coat", "FLOAT_COLOR", "POINT")
    color = [(rgb >> shift & 255)/255 for shift in (16,8,0)] + [1.]
    colors.data.foreach_set("color",np.tile(color,len(verts)).astype(np.float32))
    mesh.update()
    assert not mesh.validate(verbose=True, clean_customdata=False)
    return mesh


def pool(t,a):
    ring = math.sin(math.pi*t)
    r = ring*(1+.052*math.sin(9*a+.2)+.066*math.sin(5*a))
    return r*math.cos(a),r*math.sin(a),-math.cos(math.pi*t)+ring*.093*math.sin(8*a)


def crest(t,a):
    w = math.sin(t*math.pi) ** .38 * (1-t)**1.37
    return t*(.37+.63*t)+w*.73*math.cos(a), w*math.sin(a), t*(1.24-.24*t)-.13*w*math.cos(a)


def drop(t,a):
    w = math.sin(math.pi*t)
    return math.cos(a)*w,math.sin(a)*w,-math.cos(math.pi*t)


def ease(a,b,t):
    u = max(0.,min(1.,(t-a)/(b-a)))
    return u*u*(3-2*u)


def parts(scene, material, rgb, impact, heading):
    # Positive x points along the local floor plane. Two independently
    # timed banks of jets leave a low pool in the shape of his coat.
    meshes = [axis_mesh("Ink pool",material,rgb,pool,18,84),
              axis_mesh("Ink wing",material,rgb,crest,24,16),
              axis_mesh("Drop",material,rgb,drop,10,16)]
    c, s = math.cos(heading), math.sin(heading)
    def act(label,mesh,path):
        ob = bpy.data.objects.new(label,mesh)
        scene.collection.objects.link(ob)
        for f in range(min(impact)-1,max(impact)+2):
            t, alpha = impact.get(f,(0.,0.))
            x,y,z,width,deep,tall,tip,tilt = path(t)
            ob.location = (c*x-s*y,s*x+c*y,z)
            ob.rotation_euler = (0,tip,heading+tilt)
            ob.scale = tuple(max(1.e-5,b*alpha) for b in (width,deep,tall))
            for field in ("location","rotation_euler","scale"):
                assert ob.keyframe_insert(data_path=field,frame=f)

    def base(t):
        wide = 1-(1-min(1,t/.104))**3
        back = ease(.263,.398,t)
        peak = .105+.25*(1-ease(.004,.082,t))+.23*back
        return (0,0,peak*.60,(.99+.86*wide-.21*ease(.093,.222,t))*(1-.85*back),
                .45+.14*wide-.43*back,peak,0,0)

    act("Ink  ·  ripple",meshes[0],base)
    for side in (-1,1):
        for k in range(3):
            def jet(t):
                a = ease(.002,.049,t)*(1-ease(.052,.197,t))
                foot = (.39+.43*k)*a
                return (side*foot,.052*k,.059,(.87+.086*(2-k))*a,.45*a,
                        (.71,1.11,.477)[k]*a*(1 if side>0 else .83),0,math.pi if side<0 else 0)
            act(f"Spray {side:+}  ·  {k+1}",meshes[1],jet)
        for k in range(4):
            def particle(t):
                u = max(0.,min(1.,(t-.017-.007*k)/(.165+.022*k+.033*(side<0))))
                arc = 4*u*(1-u)
                x = (.233-.047*k+(.201+.013*k)*u)*side
                r = (.069-.006*k)*math.sqrt(arc)
                return (x*4.76,.055*(k-1),.077+(.56+.254*k)*arc,r,r,r*1.64,
                        (1-2*u)*side*.81,0)
            act(f"Drop {side:+}  ·  {k+1}",meshes[2],particle)

def run(master, recording, target, review):
    verify = review is not None
    if target.resolve() == master.resolve() or target.suffix != ".blend":
        raise ValueError("Choose a separate .blend for the camera take")
    if not verify and target.exists():
        raise FileExistsError(target)
    track,impact,rgb,yaw = read(recording)
    yaw *= .25  # Bring the smile and both eyes into the studio's three-quarter shot.
    bpy.ops.wm.open_mainfile(filepath=str(target if verify else master),load_ui=False,use_scripts=False)
    scene = bpy.data.scenes[0]
    rig = bpy.data.objects["Shadow • puppet"]
    assert len(rig.pose.bones)==48
    with tempfile.TemporaryDirectory() as scratch:
        folder = Path(scratch)
        projected = write_track(rig,track,folder)
        if verify:
            action = bpy.data.actions["Bright Eyes | "+TITLE]
        else:
            rig.animation_data_clear()
            for old in list(bpy.data.actions):
                bpy.data.actions.remove(old)
            action = make_action(rig,folder,"pop",len(track)-1,TITLE)
            shape_corrections(rig,track,projected)
        set_action(rig,scene,action)
        expected,bones = pose_data(rig,folder,"pop",len(track)-1)
        maximum = 0.
        for i in range(len(track)):
            scene.frame_set(i+1)
            ready = np.asarray([np.asarray(pb.matrix)[:3] for pb in bones])
            delta = np.max(np.abs(ready-expected[i]))
            assert delta < .0015, (i+1,delta)
            maximum = max(maximum,delta)
        print("Checked all pose keys, maximum TRS error",maximum,flush=True)
    pivot = bpy.data.objects["Studio pivot"]
    if verify:
        verify_surface(scene,rig,track)
        scene.render.resolution_x = scene.render.resolution_y = 376
        scene.render.resolution_percentage = 100
        scene.render.image_settings.file_format = "PNG"
        scene.render.image_settings.color_mode = "RGBA"
        scene.render.film_transparent = True
        review.mkdir(parents=True,exist_ok=True)
        for heading in (0,57,138):
            pivot.rotation_euler[2] = -yaw+math.radians(heading)
            for frame in (26,33,45,48,51,54,61,68,75,83):
                scene.frame_set(frame)
                scene.render.filepath = str(review / f"Pop-{heading:03}-{frame}.png")
                bpy.ops.render.render(write_still=True)
        print("REOPENED",target.name,len(track),"frames and three headings",flush=True)
        return
    # Only the independent take loses the original loose game props.
    for ob in bpy.data.objects:
        if ob.name.startswith(("Tangerine","Firefly")):
            ob.hide_render = ob.hide_viewport = True
    fur = next(x for x in bpy.data.objects if x.name.startswith("01 ") and x.type=="MESH")
    parts(scene,fur.data.materials[0],rgb,impact,-yaw)
    scene.name = master.stem + " | Balloon pop"
    scene.render.fps = 60
    scene.render.filepath = "//Frames/"
    pivot.rotation_euler[2] = -yaw
    scene.timeline_markers.clear()
    for frame,name in MARKS:
        scene.timeline_markers.new(name,frame=frame)
    note = bpy.data.texts.new("00 | Balloon pop")
    note.write("The rig holds the pose keys. Ink, Spray and Drop objects carry the effect. "
               "Retiming the pressure also requires moving the Pressure shape keys. The desktop uses the same pose "
               "clock with a procedural splash and a common face stretch.\n")
    scene.frame_set(45)
    target.parent.mkdir(parents=True,exist_ok=True)
    assert "FINISHED" in bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True,relative_remap=False)


if __name__ == "__main__":
    args = [Path(x).resolve() for x in sys.argv[sys.argv.index("--")+1:]]
    run(*args[:3],args[3] if len(args)>3 else None)
