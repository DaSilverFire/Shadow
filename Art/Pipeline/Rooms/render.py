"""Run inside an isolated Blender process. See README for the batch command."""
import argparse, importlib, os, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.dont_write_bytecode = True
import kit
from kit import *
from mathutils import Vector

directions = {
    "coast":   (2.35, .207, .70,  0xFCA99A,0xCD6F92),
    "orchard": (1.35, .168, .76,  0xC6F6F9,0x5CB9EE),
    "pond":    (2.15, .165, .525, 0xFFDBBB,0x70C5DC),
    "alpine":  (-1.6, .15, .57,  0xFDDBBD,0x73BCE7)
}

def sky(key, night):
    x, level, r, low, high = directions[key]
    if night:
        low, high = (0x906597,0x191940) if key != "pond" else (0x7F69B4,0x17203B)
    # Painterly miniature cyclorama. World lighting is independent of the backdrop.
    m = bpy.data.materials.new("Horizon · "+key)
    m.use_nodes = True
    n = m.node_tree.nodes
    link = m.node_tree.links.new
    n.clear()
    tc = n.new('ShaderNodeTexCoord')
    sep = n.new('ShaderNodeSeparateXYZ')
    ramp = n.new('ShaderNodeValToRGB')
    emit = n.new('ShaderNodeEmission')
    out = n.new('ShaderNodeOutputMaterial')
    for t, node in enumerate([tc, sep, ramp, emit, out]):
        node.location = ((t-2)*310,0)
    link(tc.outputs['Generated'],sep.inputs[0])
    link(sep.outputs['Z'],ramp.inputs[0])
    ramp.color_ramp.elements[0].position = .28
    ramp.color_ramp.elements[0].color = linear(low)
    ramp.color_ramp.elements[1].position = .388
    ramp.color_ramp.elements[1].color = linear(high)
    if key == 'coast' and not night:
        ramp.color_ramp.elements.new(.339).color = linear(0xFFAE73)
        ramp.color_ramp.elements[0].color = linear(0xFFDB98)
    link(ramp.outputs[0],emit.inputs[0])
    emit.inputs[1].default_value = 1.45 if not night else .85
    link(emit.outputs[0],out.inputs[0])
    back=face("Distant sky", [(-38,19,-10),(38,19,-10),(38,19,19),(-38,19,19)],[(0,1,2,3)],m)
    back.visible_shadow=False
    back.visible_diffuse=False
    def disc(name,u,f,v,a,col):
        z=(7.6-10*f-v*sin(radians(20)))/cos(radians(20))
        obj = ball(name,(u,v,z),(a,a,a),col)
        obj.visible_shadow=False
        obj.visible_diffuse=False
        return obj
    disc("Pearl moon" if night else "Sun disk",x,level,17.6,r,glow(0xFFF5C6 if night else 0xFFE9A5,2.4))
    rng=random.Random(51)
    if night:
        for i in range(115):
            u, v = rng.uniform(-16,16), rng.uniform(-.05,.33)
            if (u-x)**2+((v-level)*10)**2 < (r+.23)**2:
                continue
            disc("Starlight",u,v,17.4,rng.uniform(.012,.037),glow(0xFFF3D6,3.2))
    elif key in ('alpine','coast'):
        for u,f in [(-11,.118), (-6,.21),(-1,.16),(6.8,.192),(11.1,.076),(14.2,.156)]:
            if abs(x-u)<2: continue
            for dx,radius in [(-.52,.17),(-.2,.28),(.16,.21),(.55,.123)]:
                o=disc('Cotton cloud',u+dx,f+.012-.062*radius,16.8,radius,glow(0xFFDFBE if key=='coast' else 0xFFFAE7,.85))
                o.scale.x *= 1.9

def lighting(key, night):
    scene=bpy.context.scene
    world = bpy.data.worlds.new("Ambient")
    scene.world=world
    world.use_nodes=True
    bg=world.node_tree.nodes.get('Background')
    bg.inputs[0].default_value=linear(0x96A3F6 if night else 0xD4E5FF)
    bg.inputs[1].default_value=.30 if night else .53
    lamp("Key · skylight",(-5,-2,10),0xA5BEFF if night else 0xFFE2AE,620 if night else 1520,7,(0,6,0))
    lamp("Fill · reflected",(7,-4,8),0xFFE3FF if night else 0xFFF1E5,240 if night else 775,8,(0,5,0))
    lamp("Rim · horizon",(3,11,8),0x8BB8FF if night else 0xFFCF91,720 if night else 1700,6,(0,7,0))
    d=bpy.data.lights.new("Sunlight","SUN")
    d.energy=.54 if night else 1.84
    d.color=linear(0xBFAAFF if night else (0xFFD198 if key=='coast' else 0xFFF3D5))[:3]
    d.angle=.18
    o=bpy.data.objects.new("Sunlight",d)
    scene.collection.objects.link(o)
    o.rotation_euler=Vector((6,3,-8)).to_track_quat('-Z','Y').to_euler()

def camera(key, scene, scale):
    data=bpy.data.cameras.new("Stage lens")
    data.type='ORTHO'
    data.ortho_scale=scale
    obj=bpy.data.objects.new("Stage lens",data)
    scene.collection.objects.link(obj)
    scene.camera=obj
    for mark, yaw in [(1,0),(2,-8),(3,8)]:
        angle=radians(20 if mark==1 else 25)
        center=Vector((0,2.6/sin(radians(20)),0))
        direction = Vector((sin(radians(yaw))*cos(angle),-cos(radians(yaw))*cos(angle),sin(angle)))
        obj.location=center+direction*40
        obj.rotation_euler=(-direction).to_track_quat('-Z','Y').to_euler()
        obj.keyframe_insert(data_path='location',frame=mark)
        obj.keyframe_insert(data_path='rotation_euler',frame=mark)
    scene.frame_start=1
    scene.frame_end=3
    scene.frame_set(1)

def build(key,night):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    kit.mats.clear()
    kit.meshes.clear()
    random.seed(45)
    scene=bpy.context.scene
    scene.name='Shadow · '+key.title()+(' · Night' if night else ' · Day')
    lighting(key,night)
    if key in directions:
        sky(key,night)
    importlib.import_module(key).build(night)
    camera(key,scene,{"accents":6.4,"alcove":16}.get(key,32))
    scene.render.film_transparent=key in ('alcove','accents')
    scene.view_settings.view_transform="AgX"
    scene.view_settings.look="AgX - Medium High Contrast"
    scene.view_settings.exposure=.025 if not night else -.12
    scene.render.engine='CYCLES'
    scene.cycles.max_bounces=4
    scene.cycles.diffuse_bounces=2
    scene.cycles.glossy_bounces=2
    scene.cycles.use_denoising=True
    scene.cycles.use_adaptive_sampling=True
    scene.cycles.adaptive_threshold=.035
    scene.render.resolution_percentage=100
    scene.render.image_settings.file_format="PNG" if scene.render.film_transparent else "JPEG"
    scene.render.image_settings.color_mode="RGBA" if scene.render.film_transparent else "RGB"
    scene.render.image_settings.quality=94
    scene.render.image_settings.compression=32
    return scene

def hardware(scene):
    if os.getenv("ROOM_METAL","1")!="0":
        pref=bpy.context.preferences.addons['cycles'].preferences
        if "METAL" in [v[0] for v in pref.get_device_types(bpy.context)]:
            pref.compute_device_type="METAL"
            pref.refresh_devices()
            for device in pref.devices:
                device.use=device.type=="METAL"
            if any(d.use for d in pref.devices):
                scene.cycles.device="GPU"
                print("Using Metal",flush=True)

def render(args, item):
    key, mode = item.split('-')
    name=args.dest/item
    scene=build(key,mode=='night')
    scene.cycles.samples=args.samples
    height = min(args.height,520) if key == "accents" else args.height
    scene.render.resolution_x=round(scene.camera.data.ortho_scale*height/(4 if key == "accents" else 10))
    scene.render.resolution_y=height
    if args.source:
        source=args.source/(item+'.blend')
        source.parent.mkdir(exist_ok=True,parents=True)
        scene.render.filepath="//Frames/"+item
        bpy.ops.wm.save_as_mainfile(filepath=str(source),compress=True)
        bpy.ops.wm.open_mainfile(filepath=str(source),load_ui=False,use_scripts=False)
        scene=bpy.context.scene
        assert scene.camera and len(scene.objects)>35
    hardware(scene)
    for index in range(1,4 if args.review else 2):
        scene.frame_set(index)
        scene.render.filepath=str(name)+('' if index==1 else '-angle'+str(index))
        bpy.ops.render.render(write_still=True)
    print("RENDERED",item,len(scene.objects),scene.render.resolution_x,flush=True)

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("dest",type=Path)
    parser.add_argument("items",nargs="+")
    parser.add_argument("--review",action="store_true")
    parser.add_argument("--source",type=Path)
    parser.add_argument("--height",type=int,default=1200)
    parser.add_argument("--samples",type=int,default=16)
    opts=parser.parse_args(sys.argv[sys.argv.index('--')+1:])
    opts.dest.mkdir(parents=True,exist_ok=True)
    for item in opts.items:
        render(opts,item)
