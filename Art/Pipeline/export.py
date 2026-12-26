"""Re-render from the EDITED .blend, without calling the authoring generator.
Use a new empty destination per revision. Interrupted batches resume by default.
"""

import bpy, sys, argparse, json, math, os, time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import studio, armature
from actions import activate
from mathutils import Vector as V

from angles import NAMES, plates

ORDER = "idle walk run sit loading lie sleep wake left right both spin purr stretch meow roll wobble yarn listen groom lower rise tiptoe trot canter quick grip carry curl uncurl".split()
# Only the live cat does these. They come after the others in his file, and have no sheets.
LIVE = "yawn scratch tail knead dream belly resettle stalk pounce type groove perk eat yum leap peek trip teeter coin copter timber puff tiny rear duck huddle star boop wonder".split()


def select(s, rig, a):
    activate(rig, a)
    s.frame_start = 1
    s.frame_end = int(a.frame_end)


def sample(s, a, i):
    cells = int(a["cells"])
    q = i / (cells if a.use_cyclic else cells - 1)
    f = a.frame_start + (a.frame_end - a.frame_start) * q
    s.frame_set(math.floor(f), subframe=f - math.floor(f))
    return f


def shadow_sources(rig, key):
    # Each is an anchor for a diffuse pool of contact shade, in rig coordinates.
    parts = [
        ("Pelvis", 0.03, 0.554, 0.102),
        ("Chest", 0.037, 0.536, 0.122),
        ("Head", 0, 0.697, 0.127),
    ]
    for s in "LR":
        parts += [(b + "." + s, 0.062, 0.217, 0.242) for b in ("Hand", "Foot")]
    parts += [(f"Tail.{i:02}", 0, 0.164, 0.089) for i in (4, 7, 9, 11, 12)]
    if key == "yarn":
        parts.append(("Yarn", 0, 0.218, 0.261))
    out = []
    for name, forward, radius, alpha in parts:
        bone = rig.pose.bones[name]
        v = bone.head + bone.vector * forward
        out.append([round(float(a), 5) for a in (*v, radius, alpha)])
    return out


def metadata(s, rig, by_key):
    clips = []
    for key in ORDER:
        a = by_key[key]
        n = int(a["cells"])
        select(s, rig, a)
        shadows = []
        for i in range(n):
            sample(s, a, i)
            shadows.append(shadow_sources(rig, key))
        clips.append(
            dict(
                key=key,
                title=a.name,
                category=a["category"],
                frames=n,
                loop=bool(a.use_cyclic),
                start=a["start_pose"],
                end=a["end_pose"],
                seconds=round(
                    float(
                        a.get(
                            "playback_seconds",
                            (a.frame_end - a.frame_start) / s.render.fps,
                        )
                    ),
                    8,
                ),
                headings=list(range(0, 32, 32 // int(a["headings"]))),
                shadows=shadows,
            )
        )
    return dict(
        version=1,
        names=NAMES,
        worldWidth=studio.WIDTH,
        elevation=studio.ELEVATION,
        lift=studio.LIFT,
        pivot=[
            0.5,
            0.5 + studio.LIFT * math.cos(math.radians(studio.ELEVATION)) / studio.WIDTH,
        ],
        clips=clips,
    )


def instance_stage(scene):
    """Share a single evaluated puppet across the orthographic view grid."""
    studio.orbit(0)
    puppet = bpy.data.collections.new("Turntable source")
    for sub in list(scene.collection.children):
        if sub.name.startswith("Shadow  "):
            puppet.children.link(sub)
            scene.collection.children.unlink(sub)
    mounts = []
    for index in range(16):
        obj = bpy.data.objects.new(f"Heading {index:02d}", None)
        obj.instance_type = "COLLECTION"
        obj.instance_collection = puppet
        scene.collection.objects.link(obj)
        mounts.append(obj)
    return mounts


def arrange_grid(scene, mounts, headings, side):
    cols = 4
    rows = len(headings) // cols
    scene.render.resolution_x = side * cols
    scene.render.resolution_y = side * rows
    scene.camera.data.ortho_scale = studio.WIDTH * cols
    pitch = math.radians(studio.ELEVATION)
    for i, o in enumerate(mounts):
        o.hide_render = i >= len(headings)
        if o.hide_render:
            continue
        h = headings[i]
        o.rotation_euler.z = -math.pi * h / 16
        dx = (i % cols - (cols - 1) / 2) * studio.WIDTH
        dy = ((rows - 1) / 2 - i // cols) * studio.WIDTH
        o.location = (dx, dy * math.sin(pitch), dy * math.cos(pitch))


def main(argv):
    p = argparse.ArgumentParser()
    p.add_argument("blend", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--resolution", type=int, default=512)
    p.add_argument("--samples", type=int, default=8)
    p.add_argument(
        "--device", choices=["CPU", "METAL", "OPTIX", "CUDA", "HIP"], default="CPU"
    )
    p.add_argument("--threads", type=int, default=4)
    p.add_argument("--only", nargs="+", choices=ORDER)
    p.add_argument("--angles", nargs="+", choices=NAMES)
    p.add_argument("--frames", nargs="+", type=int)
    p.add_argument(
        "--proof", action="store_true", help="One signature frame of each selected clip"
    )
    p.add_argument("--metadata-only", action="store_true")
    p.add_argument("--force", action="store_true")
    p.add_argument(
        "--grid",
        action="store_true",
        help="Render each pose as a 4-column multi-view plate",
    )
    args = p.parse_args(argv)
    if args.grid and args.angles:
        p.error("Grid mode includes every heading.")
    dst = args.out.resolve()
    dst.mkdir(parents=True, exist_ok=True)
    studio.isolated()
    bpy.ops.wm.open_mainfile(filepath=str(args.blend.resolve()), load_ui=False)
    s = bpy.context.scene
    s.render.resolution_x = s.render.resolution_y = args.resolution
    s.render.resolution_percentage = 100
    s.render.threads_mode = "FIXED"
    s.render.threads = max(1, args.threads)
    s.render.use_persistent_data = True
    if args.device != "CPU":
        prefs = bpy.context.preferences.addons["cycles"].preferences
        prefs.compute_device_type = args.device
        prefs.refresh_devices()
        for d in prefs.devices:
            d.use = d.type == args.device
        assert any(d.use for d in prefs.devices), "Requested device unavailable"
        s.cycles.device = "GPU"
    else:
        s.cycles.device = "CPU"
    s.cycles.samples = args.samples
    s.render.film_transparent = True
    s.render.image_settings.file_format = "PNG"
    s.render.image_settings.color_mode = "RGBA"
    s.render.image_settings.compression = 15
    rig = bpy.data.objects[armature.RIG]
    by_key = {a["key"]: a for a in bpy.data.actions if "key" in a}
    assert set(ORDER) <= set(by_key)
    descriptor = metadata(s, rig, by_key)
    descriptor.update(
        grid=args.grid,
        renderSide=args.resolution,
        samples=args.samples,
        modified=args.blend.stat().st_mtime_ns,
    )
    target = dst / "render.json"
    if target.exists() and json.loads(target.read_text()) != descriptor:
        raise SystemExit(
            "Use a fresh render directory after changing the Blender file or render settings."
        )
    target.write_text(json.dumps(descriptor, separators=(",", ":")))
    if args.metadata_only:
        return
    signatures = {
        "idle": 0.16,
        "left": 0.32,
        "right": 0.33,
        "both": 0.32,
        "spin": 0.64,
        "stretch": 0.55,
        "roll": 0.47,
        "meow": 0.421,
        "listen": 0.41,
        "run": 0.422,
        "walk": 0.321,
        "purr": 0.22,
        "yarn": 0.075,
        "wake": 0.31,
        "groom": 0.367,
    }
    progress = dst / "progress.log"
    mounts = instance_stage(s) if args.grid else None
    begin = time.monotonic()
    count = 0
    for key in args.only or ORDER:
        c = next(c for c in descriptor["clips"] if c["key"] == key)
        a = by_key[key]
        select(s, rig, a)
        # Only the props needed for this clip participate in Cycles acceleration.
        for obj in bpy.data.collections["Shadow  ·  toys and light"].objects:
            obj.hide_render = key not in (
                () if obj.name.startswith("Firefly") else ("yarn",)
            )
        frames = args.frames or list(range(c["frames"]))
        if args.proof:
            frames = [round(signatures.get(key, 0.45) * (c["frames"] - 1))]
        if args.grid:
            folder = dst / key
            folder.mkdir(exist_ok=True, parents=True)
            for suffix, headings in plates(c):
                arrange_grid(s, mounts, headings, args.resolution)
                for i in frames:
                    if i >= c["frames"] or i < 0:
                        continue
                    file = folder / f"{i:03d}{suffix}.png"
                    if not args.force and file.is_file() and file.stat().st_size > 128:
                        continue
                    sample(s, a, i)
                    tmp = folder / f".partial-{os.getpid()}.png"
                    studio.render(tmp)
                    tmp.replace(file)
                    count += len(headings)
                    with progress.open("a") as fp:
                        fp.write(
                            f"{count:5d}   {time.monotonic() - begin:8.2f}s   {key} {i} grid{suffix}\n"
                        )
            continue
        for i in frames:
            if i >= c["frames"] or i < 0:
                continue
            sample(s, a, i)
            for h in c["headings"]:
                if args.angles and NAMES[h] not in args.angles:
                    continue
                folder = dst / key / NAMES[h]
                folder.mkdir(exist_ok=True, parents=True)
                file = folder / f"{i:03d}.png"
                if not args.force and file.is_file() and file.stat().st_size > 128:
                    continue
                studio.orbit(h / 4.0)
                tmp = folder / f".partial-{os.getpid()}.png"
                studio.render(tmp)
                tmp.replace(file)
                count += 1
                if count % 16 == 0 or args.proof:
                    with progress.open("a") as fp:
                        fp.write(
                            f"{count:5d}   {time.monotonic() - begin:8.2f}s   {key} {i} {NAMES[h]}\n"
                        )
    print("Rendered", count, "cells in", time.monotonic() - begin, "seconds")


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else sys.argv[1:])
