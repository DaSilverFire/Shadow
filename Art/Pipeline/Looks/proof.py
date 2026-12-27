"""Render three views of the saved actions with the puppet's own orthographic studio."""
from pathlib import Path
from math import radians
import sys
import bpy


def render(source, dest, original, name):
    file = source / (name + ".blend")
    bpy.ops.wm.open_mainfile(filepath=str(file),load_ui=False,use_scripts=False)
    scene = bpy.data.scenes[0]
    pivot = bpy.data.objects["Studio pivot"]
    rig = bpy.data.objects["Shadow • puppet"]
    scene.render.resolution_x = scene.render.resolution_y = 320
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    anim = rig.animation_data
    for i, (heading, phase, index) in enumerate(views(original)):
        act = bpy.data.actions["Bright Eyes | "+original[index].split(" ",2)[2]]
        anim.action = act
        anim.action_slot = act.slots[0]
        scene.frame_set(1+round((act.frame_end-1)*phase))
        pivot.rotation_euler[2] = radians(heading)
        scene.render.filepath = str(dest / (name+str(i)+".png"))
        bpy.ops.render.render(write_still=True)
    print("RENDERED",name,flush=True)


def views(takes):
    by_code = {int(row.split(" ")[0]):i for i,row in enumerate(takes)}
    angles = [(8,.195,by_code[112]),(67,.687,by_code[112]),(156,.48,by_code[11])]
    if 101 in by_code:
        angles.extend([(-56,.28,by_code[114]),(48,.51,by_code[102]),(0,.085,by_code[100])])
    elif takes[by_code[112]].endswith("Play bow"):
        angles.extend([(-55,.474,by_code[12]),(52,.50,by_code[13]),(0,.13,by_code[100])])
    return angles


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--")+1:]
    folder, source, dest = [Path(a).resolve() for a in argv[:3]]
    dest.mkdir(parents=True, exist_ok=True)
    for key in argv[3:]:
        lines=(folder/key/"model.txt").read_text().splitlines()
        render(source,dest,lines[3:],lines[1])
