"""Rebake a pet after editing motion recipes. Keep its mesh, rig and any other Actions.

    blender -b --factory-startup --python-exit-code 1 --python Art/Pipeline/rebake.py -- \
        Art/Blender/Frankie.blend staging/Frankie.blend walk run spin

Use --all instead of clip keys for the whole performance library.
"""

import sys
from pathlib import Path

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
import actions, armature, build, contact, motions, palette, studio


def main(argv):
    source, target = Path(argv[0]).resolve(), Path(argv[1]).resolve()
    if target.exists():
        raise FileExistsError("Use a fresh output path. Review the result before replacing a puppet.")
    chosen = argv[2:]
    full = chosen == ["--all"]
    unknown = set(chosen) - set(motions.CLIPS)
    if not full and (not chosen or unknown):
        raise ValueError("Name the clips to bake or use --all", sorted(unknown))

    studio.isolated()
    bpy.ops.wm.open_mainfile(filepath=str(source), load_ui=False)
    scene = bpy.context.scene
    # Older models predate the variant property. Keep the pet's identity
    # through the next save even if its new filename is different.
    name = scene["variant"] = scene.get("variant", source.stem)
    rig = bpy.data.objects[armature.RIG]
    before = armature.inspect(rig)
    if rig.animation_data:
        rig.animation_data.action = None
    for bone in rig.pose.bones:
        bone.matrix_basis.identity()

    for action in list(bpy.data.actions):
        if action.get("key") in (motions.CLIPS if full else chosen):
            bpy.data.actions.remove(action)
    if full:
        actions.add_pet(scene, rig)
    else:
        envelope = contact.Envelope(rig)
        for key in dict.fromkeys(chosen):
            actions.bake(rig, actions.for_pet(scene, motions.CLIPS[key]), envelope)
    baked = {a["key"]: a for a in bpy.data.actions if a.get("key") in motions.CLIPS}
    missing = set(motions.CLIPS) - set(baked)
    if missing:
        raise ValueError("This source has an incomplete library. Use --all.", sorted(missing))
    assert armature.inspect(rig) == before, "The model changed"

    title = f"Read me · {name}"
    note = bpy.data.texts.get(title) or bpy.data.texts.new(title)
    introduction = note.as_string().partition("Select the puppet and open the Action Editor")[0]
    if name == "Shadow" and "Select the puppet and open the Action Editor" not in note.as_string():
        # Migrate the older notes that included a fixed index of frame numbers.
        introduction = actions.shadow_notes()
    note.clear()
    note.write(introduction or f"{name}\n\n")
    actions.index(note, scene)
    if "page" not in scene:
        scene["page"] = palette.PAGE
    idle = baked["idle"]
    actions.activate(rig, idle)
    scene.frame_start, scene.frame_end = int(idle.frame_start), int(idle.frame_end) - int(idle.use_cyclic)
    scene.frame_set(scene.frame_start)
    build.configure(rig)
    bpy.context.preferences.filepaths.save_version = 0
    target.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(target), compress=True, relative_remap=False)
    print("Rebaked", name, len(baked) if full else len(set(chosen)), "of", len(baked), "Actions")


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1 :])
