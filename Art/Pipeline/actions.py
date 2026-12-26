"""Bake rig-space transforms into named, editable Blender 5.2 Actions."""

import bpy, math
from dataclasses import replace
import numpy as np
from motions import CLIPS
from contact import Envelope
import pose, timing


def for_pet(scene, clip):
    """One source of poses for baking, reopening the Blender file and packing the live file."""
    if breed := scene.get("breed"):
        import dog_motion

        return dog_motion.action(clip, breed)
    if name := scene.get("variant"):
        import cat_motion

        def sample(t):
            return cat_motion.play(clip.pose(t), name, clip.key, t)

        return replace(clip, pose=sample, ticks=round(timing.LENGTHS.get(clip.key, clip.duration) * 60))
    return clip


def add_pet(scene, rig):
    scene.render.fps = 60
    bounds = Envelope(rig)
    clips = {key: for_pet(scene, c) for key, c in CLIPS.items()}
    performances = {key: bake(rig, clip, bounds) for key, clip in clips.items()}
    # Check the actual animation before saving, including timings different
    # from the older sprite take. check_file.py tests every sample on reopen.
    for key, clip in clips.items():
        activate(rig, performances[key])
        t = 0.5 if clip.samples % 2 == 0 and clip.loop else 0.0
        frame = 1 + clip.ticks * t
        scene.frame_set(int(frame), subframe=frame - int(frame))
        expected = pose.transforms(bounds.prepare(clip.pose(t)), rig)
        error = max(
            (max(abs(v) for row in b.matrix - expected[b.name] for v in row), b.name)
            for b in rig.pose.bones
        )
        assert error[0] < 0.0015, (key, error)
    activate(rig, performances["idle"])
    scene.frame_start = 1
    scene.frame_end = int(performances["idle"].frame_end - 1)
    scene.frame_set(1)


def activate(rig, action):
    ad = rig.animation_data_create()
    ad.action = action
    ad.action_slot = action.slots[0]


def bake(rig, c, env):
    act = bpy.data.actions.new(c.title)
    act.use_fake_user = True
    act.use_frame_range = True
    act.frame_start = 1
    act.frame_end = 1 + c.ticks
    act.use_cyclic = c.loop
    act["key"] = c.key
    act["category"] = c.family
    act["headings"] = c.headings
    act["cells"] = c.samples
    act["playback_seconds"] = timing.LENGTHS.get(c.key, c.duration)
    act["start_pose"] = c.start
    act["end_pose"] = c.end
    slot = act.slots.new(id_type="OBJECT", name=rig.name)
    layer = act.layers.new("Performance")
    strip = layer.strips.new(type="KEYFRAME")
    bag = strip.channelbags.new(slot)
    # Keep a key on every exported sample, plus enough intermediate keys for
    # retiming, interpolation and clocked contact in the 60 fps Blender scene.
    count = c.samples if c.loop else c.samples - 1
    substeps = max(1, math.ceil(c.ticks / (count * 2)))
    nt = count * substeps
    times = np.linspace(1, 1 + c.ticks, nt + 1, dtype=np.float32)
    continuity = None
    bones = list(rig.pose.bones)
    samples = np.zeros((len(bones), 10, nt + 1), dtype=np.float32)
    for i in range(nt + 1):
        p = env.prepare(c.pose(i / nt))
        continuity = pose.apply(rig, p, continuity, verify=(i == nt // 2))
        for j, b in enumerate(bones):
            samples[j, :, i] = (*b.location, *b.rotation_quaternion, *b.scale)
    assert np.isfinite(samples).all(), c.key
    interp = (
        bpy.types.Keyframe.bl_rna.properties["interpolation"].enum_items["LINEAR"].value
    )
    for j, b in enumerate(bones):
        for prop, base, dim in [
            ("location", 0, 3),
            ("rotation_quaternion", 3, 4),
            ("scale", 7, 3),
        ]:
            for axis in range(dim):
                values = samples[j, base + axis]
                f = bag.fcurves.new(b.path_from_id(prop), index=axis, group_name=b.name)
                # Explicit constant components are important when switching
                # Actions, as Blender can retain an unkeyed component.
                num = 1 if np.ptp(values) < 0.000002 else nt + 1
                f.keyframe_points.add(num)
                f.keyframe_points.foreach_set(
                    "co", np.column_stack((times[:num], values[:num])).ravel()
                )
                f.keyframe_points.foreach_set(
                    "interpolation", np.full(num, interp, dtype=np.int32)
                )
                f.update()
    act.deselect_keys()
    print("Baked", act.name, len(bag.fcurves), "channels", nt + 1, "samples")
    return act


def index(note, scene):
    acting = "dog_motion.py" if scene.get("breed") else "cat_motion.py"
    note.write("Select the puppet and open the Action Editor. Each performance has its own Action at 60 fps.\n")
    note.write(f"Live playback uses {acting} and motions.py. Edit these recipes to change the live poses.\n")
    note.write("Choose the indicated range after switching Actions. Turn on Overlays to edit bones.\n\n")
    for a in sorted(bpy.data.actions, key=lambda a: a.name):
        if a.get("key") not in CLIPS or "playback_seconds" not in a:
            continue
        last = int(a.frame_end) - int(a.use_cyclic)
        note.write(f"{a.name:20s}  1–{last:<3d}   {a['playback_seconds']:.2f}s\n")


def shadow_notes():
    return (
        "Shadow  /  original desktop companion\n\n"
        "Materials use the surface normal in camera space. Use Cycles for export.\n"
        "Paw pads and toe beans follow Hand.L, Hand.R, Foot.L and Foot.R.\n"
    )


def add_all(scene, rig):
    scene["variant"] = "Shadow"
    add_pet(scene, rig)
    name = "Read me · Shadow"
    note = bpy.data.texts.get(name) or bpy.data.texts.new(name)
    note.clear()
    note.write(shadow_notes())
    index(note, scene)
