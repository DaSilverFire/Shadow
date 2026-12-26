"""Reopen the actual saved puppet, verify links, projection, skins and Actions."""

import bpy, sys, json
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import armature, studio, actions, motions, pose, contact


def check(file, folder):
    studio.isolated()
    bpy.ops.wm.open_mainfile(filepath=str(file), load_ui=False)
    scene = bpy.context.scene
    rig = bpy.data.objects[armature.RIG]
    armature.inspect(rig)
    assert scene.camera.data.type == "ORTHO" and abs(scene.camera.data.ortho_scale - studio.WIDTH) < 0.0001
    assert scene.render.film_transparent
    for img in bpy.data.images:
        if img.source == "FILE":
            print("TEXTURE", img.name, img.filepath, len(img.packed_files))
            assert img.packed_file
    assert len(rig.pose.bones) == 48
    print("PUPPET", len(rig.pose.bones), len(bpy.data.actions))
    folder.mkdir(parents=True, exist_ok=True)
    report = {}
    env = contact.Envelope(rig)
    # Action labels can change between releases. Every baked action stores its stable clip key.
    actions_by_key = {a["key"]: a for a in bpy.data.actions if "key" in a}
    for c in motions.CLIPS.values():
        c = actions.for_pet(scene, c)
        action = actions_by_key.get(c.key) or bpy.data.actions[c.title]
        actions.activate(rig, action)
        assert len(action.layers[0].strips[0].channelbags[0].fcurves) == 480
        frames = []
        first = None
        end = 0
        for j in range(c.samples + int(c.loop)):
            t = c.sample(j)
            frame = c.frame(j)
            scene.frame_set(int(frame), subframe=frame - int(frame))
            expected = pose.transforms(env.prepare(c.pose(t)), rig)
            delta = max(
                (max(abs(v) for row in b.matrix - expected[b.name] for v in row), b.name)
                for b in rig.pose.bones
            )
            assert delta[0] < 0.0015, (c.key, j, delta)
            if not j:
                first = {pb.name: pb.matrix.copy() for pb in rig.pose.bones}
            if c.loop and j == c.samples:
                end = max(
                    max(abs(v) for row in b.matrix - first[b.name] for v in row) for b in rig.pose.bones
                )
                assert end < 0.001, (c.key, "loop mismatch", end)
            frames.append(delta[0])
        print("PASS", c.key, "max matrix error", max(frames), "loop", end)
        report[c.key] = {
            "sampleCount": len(frames),
            "matrix_error": max(frames),
            "loop_error": end if c.loop else None,
        }
    (folder / "action-check.json").write_text(json.dumps(report, indent=2))
    print("ALL CHECKED", len(report))


if __name__ == "__main__":
    check(Path(sys.argv[-2]).resolve(), Path(sys.argv[-1]).resolve())
