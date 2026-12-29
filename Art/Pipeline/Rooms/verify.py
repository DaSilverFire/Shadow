"""Blender readback for all editable sets, after workstation paths are removed."""
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.dont_write_bytecode=True
import bpy
from stage import expected

directory=Path(sys.argv[sys.argv.index("--")+1])
for name, dimensions in expected().items():
    project = directory / Path(name).with_suffix(".blend")
    bpy.ops.wm.open_mainfile(filepath=str(project),load_ui=False,use_scripts=False)
    scene=bpy.context.scene
    assert scene.camera.data.type=="ORTHO" and scene.frame_current==1
    assert (scene.render.resolution_x,scene.render.resolution_y)==dimensions
    assert scene.render.resolution_percentage==100
    assert scene.render.film_transparent == name.endswith(".png")
    assert scene.render.filepath.startswith("//Frames/")
    assert not bpy.data.libraries and not any(image.source=="FILE" and not image.packed_file for image in bpy.data.images)
    assert len(scene.objects)>35
    assert all(obj.data.vertices for obj in scene.objects if obj.type=="MESH")
    for view in (1,2,3):
        scene.frame_set(view)
        assert scene.camera and scene.camera.data.ortho_scale>0
    print("VERIFIED",name,len(scene.objects),"objects",dimensions,flush=True)
