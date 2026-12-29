# Shadow’s 3D rooms

[![The five miniature sets in daylight and at night](../../Preview/Rooms050.png)](../../Preview/Rooms050.mp4)

[Watch the film](../../Preview/Rooms050.mp4) · [Look through the window](../../Preview/Bay050.png) · [Open the scenes](../../Blender/Rooms) · [Review the renders](../../Rooms)

The sets are made from editable meshes, curves, lights and materials in Blender 5.2.2 LTS. Open a project with automatic scripts disabled. Frame 1 is the production camera. Frames 2 and 3 turn the camera eight degrees either way and look down a little farther for inspection. The room itself stays still.

| Set | Day scene | Night scene | Where it appears |
| --- | --- | --- | --- |
| Sunroom | [Warm oak](../../Blender/Rooms/sunroom-day.blend) | [Fairy lights](../../Blender/Rooms/sunroom-night.blend) | Play and Cabin |
| Orchard | [Apple trees](../../Blender/Rooms/orchard-day.blend) | [Fireflies](../../Blender/Rooms/orchard-night.blend) | Play and Meadow |
| Seaside | [Sunset](../../Blender/Rooms/coast-day.blend) | [Lighthouse](../../Blender/Rooms/coast-night.blend) | Play and Sundown |
| Alpine | [Snowfield](../../Blender/Rooms/alpine-day.blend) | [Cottage lights](../../Blender/Rooms/alpine-night.blend) | Play |
| Pond | [Blossoms](../../Blender/Rooms/pond-day.blend) | [Moonlit garden](../../Blender/Rooms/pond-night.blend) | Play and Moonrise |
| Window seat | [Cotton curtains](../../Blender/Rooms/alcove-day.blend) | [Lamplight](../../Blender/Rooms/alcove-night.blend) | Pets, Studio, creator and settings |
| Decorations | [Oak shelf](../../Blender/Rooms/accents-day.blend) | [Evening shelf](../../Blender/Rooms/accents-night.blend) | Library and settings |

## Camera and performance

The pet, its reactions and the toys run live. The app displays the room from a fixed camera. Blender stays out of the app bundle. The two lighting setups include their own materials, light sources and shadows. Changing the lighting swaps a still background underneath the active play surface.

The orthographic camera looks down 20°. At frame 1 the origin projects to 50% of the width and 76% of the height. The 3840 × 1200 landscape spans 32 × 10 world units. Center-crop it to fill the available area. The 1920 × 1200 room is 16 units wide. Place the original pet anchor at the same normalized point. The transparent window opens onto the selected landscape. Sunroom looks out on the orchard. The 832 × 520 sheet contains the framed miniature at left and the book shelf at right.

The Mac loader in [PlayScenery.swift](../../../Sources/ShadowMac/PlayScenery.swift) decodes at a few sizes, with a 32 MiB cache cost limit. Tiny menus use small views of the same art. Full-size postcard exports bypass that cache. Missing resources retain an illustrated fallback so the renderer can still be used from source. The packaged preview requires all fourteen images in its verification run.

## Rebuild

Run from the repository root on a Mac with Blender 5.2, Python 3 and zstd. The two commands use different fresh output paths. Set `BLENDER` to use another installation or `ROOM_METAL=0` for CPU rendering.

```sh
scratch="$(mktemp -d)"
REVIEW_ONLY=1 bash Art/Pipeline/Rooms/build.sh "$scratch/angles"
bash Art/Pipeline/Rooms/build.sh "$scratch/production"
```

[render.py](render.py) builds each set, saves it, opens it again and renders frame 1. [metadata.py](metadata.py) removes Blender’s text comments without re-encoding pixels. [portable.py](portable.py) removes absolute workstation paths from the editable projects. [verify.py](verify.py) reopens the portable scenes, checks the camera, materials and output settings, then visits all three camera positions.

Review the three camera views, small crops, shadows, edge coverage, prop intersections and text legibility in each theme. Keep reviewed JPEG and PNG files in `Art/Rooms` and the corresponding portable projects in `Art/Blender/Rooms`. Record reviewed renders in [files.json](files.json). Render bytes may differ with Blender, device or denoiser changes. The catalog is deliberately never updated automatically.

[stage.py](stage.py) verifies every image against the approved inventory and copies it into a fresh app resource directory. Both the [Mac preview builder](../../Checks/room_preview.py) and the [distribution pipeline](../Updates/build.sh) call it before final signing. Use the [Studio build instructions](../../Handoff/Hearth050.md) to build a local copy with the 0.5.0 collection. The native checks run with `Art/Checks/check-studio.sh`. Its optional `--showcase` mode regenerates the film with the current sets.
