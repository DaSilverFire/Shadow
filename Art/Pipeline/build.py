"""Build a new isolated Shadow file. Run only in a disposable Blender session."""

import json, sys, bpy
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import studio, sculpt, palette, features, armature, props, beans


def character(textures):
    scene = studio.setup(512, 10)
    scene["variant"] = "Shadow"
    studio.turntable(scene, False)
    mats = palette.inks(textures)
    sculpt.primary(mats, studio.group("Shadow  ·  coat"))
    features.details(mats, studio.group("Shadow  ·  eyes and mouth"))
    props.props(mats, studio.group("Shadow  ·  toys and light"))
    rig = armature.bind()
    beans.fit("Shadow", rig)
    report = armature.inspect(rig)
    print(
        "Verified skin",
        len(report["parts"]),
        "objects",
        report["vertices"],
        "verts",
        report["faces"],
        "faces",
        report["bones"],
        "bones",
    )
    return scene, rig, report


def preview(folder, source=None):
    """Pose the same control cage in dailies and in the bounds check."""
    if not source:
        scene, rig, _ = character(folder / "textures")
        return scene, rig
    studio.isolated()
    bpy.ops.wm.open_mainfile(filepath=str(Path(source).resolve()), load_ui=False)
    rig = bpy.data.objects[armature.RIG]
    rig.animation_data_clear()
    for bone in rig.pose.bones:
        bone.matrix_basis.identity()
    return bpy.context.scene, rig


def configure(rig):
    bpy.context.view_layer.objects.active = rig
    rig.select_set(True)
    for area in bpy.context.screen.areas:
        if area.type == "VIEW_3D":
            space = area.spaces.active
            space.overlay.show_overlays = False
            space.region_3d.view_perspective = "CAMERA"
            space.region_3d.view_camera_zoom = 22
            space.shading.type = "MATERIAL"


def save(path):
    # Embed the maps, retain editable copies, save paths relative to the scene.
    bpy.ops.wm.save_as_mainfile(filepath=str(path.resolve()), compress=True, relative_remap=True)


def main(args):
    if not args:
        raise SystemExit("Pass an empty authoring folder after --")
    stage = Path(args[-1]).resolve()
    if (stage / "Blender" / "Shadow.blend").exists():
        raise FileExistsError("Choose a new folder to preserve the existing editable file.")
    (stage / "Blender").mkdir(parents=True, exist_ok=True)
    scene, rig, report = character(stage / "Textures")
    (stage / "Blender" / "geometry.json").write_text(json.dumps(report, indent=2))
    if "--bind" not in args:
        import actions

        actions.add_all(scene, rig)
    studio.orbit(1)
    scene["page"] = palette.PAGE
    configure(rig)
    save(stage / "Blender" / "Shadow.blend")


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else sys.argv[1:]
    main(args)
