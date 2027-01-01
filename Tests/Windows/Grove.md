# Testing Shadow 0.7.1 on Windows

## Playroom preview 138

Use a separate build directory and set `PLAYROOM=1` when building the preview and its matching test clients. For a shared collection, append `--playroom` to the asset pipeline. The preview includes 21 starters and 97 offline pets. The desktop configuration uses 12 starters and 106 offline pets. Both catalogs contain the same 118 bodies.

Run the extracted `Shadow Playroom Preview.exe --check-playroom` to verify the nine new bodies, movement guides, favorite spots, ten new acts and learned routines in both surfaces. In the private fixture profile, `Living.exe --scene` exercises all 34 events, moving window sides, peek clipping and spontaneous encounters, and `DeskGroup.exe` checks pointer gestures on a moving follower at 24, 60 and 144 Hz. Set `SHADOW_CAT` for the test process to an absolute path to the fixture `Shadow.cat` before running `Taskbar.exe`. It checks the last pixel, auto-hide and exposed desktop edges. These tests use simulated monitors and input.

Build 138 shares the isolated Playroom profile, window classes, single-instance mutex and Setup upgrade identity of build 134. The executable title, file version and Setup product ID identify the current build. Run `Mouths.exe --pond` and `Mouths.exe --pond-warp` separately in the private test profile with all models available. Each checks the three pond pets and both capybaras against eight standard controls for fitted mouth types, jaw movement, the gecko lick, custom ink and restoration at three camera angles. Keep the original full mouth check for rear-mask, silhouette and pose coverage.

## Desktop checks

Use a clean source copy, MinGW-w64 and an empty output directory. From the project root, run
`script/test_core.sh` and set `SHADOW_WINDOWS_AREA` to an absolute build path. If the shared library has
already been built, point `SHADOW_PETS_BUNDLE` at the folder containing `Cats/PetCatalog.json` and
`Shadow-Pets-0.7.1.shadowpack`. The resource builder checks that folder against all 118 source models.
With the variable unset it builds a fresh library from the same sources.

```bash
./script/windows.sh "$SHADOW_WINDOWS_AREA/portable/Shadow for Windows"
make -C Windows OUT="$SHADOW_WINDOWS_AREA" tools
python3 -B Art/Creator/MakeMotion.py "$SHADOW_WINDOWS_AREA/Clips" --test
```

Keep the offline pack beside the test executables. Keep it separate from the 16 files inside the
portable folder. Use a disposable profile or Wine prefix for packaged app checks. The helpers linked
with `TestLibrary.cpp` use a private directory under `Tests.local`. The regular helpers verify and read
the full pack, while the starter tests begin with six cats and six dogs.

## Living Desktop release checks

Use `make -C Windows OUT="$SHADOW_WINDOWS_AREA" living-tests` for both room drivers.
Run `DeskGroup.exe <new-folder>` with the 0.7.1 pack beside the executable. It exercises the
production controller's shared stage, consent in the main window and panel, pickup, release,
negative monitor coordinates, the cursor hotspot and suspension on a protected display.
It never launches the desktop controller or registers shortcuts. The regular profile stays unchanged.

Run `Living.exe --bench <new-folder>` on its own to measure the moving group with three pets and
twelve items. Keep the measured delays and cache counts. Run `--scene`, `--cursor`, `--room`,
`--boxes`, `--creator` and `--roster` in fresh folders. For `--room` and `--roster`, append the path to
`Art/Creator`. The room driver looks there for `Details/Nova.shadowpet`. If omitted for
`--room`, the working directory must be the repository root. The test waits for background
model loads with its animation clock held still, then checks all three identities and rigs
after the original 20 frames. `Visibility.exe` and `DragRecovery.exe` use synthetic input. See
[`Windows/Setup/README.md`](../../Windows/Setup/README.md) for isolated installer checks.

## Desktop Creator and Faces checks

For the cursor set, run `Arrows.exe` for isolated bitmap, hardware hotspot and private-hand checks.
`Arrows.exe --samples <new-file>` exports the 31 states as 288 × 288 straight BGRA rasters in sheet order.
Use `Custom.exe --rhythm-ui <Creator> <new-folder>` for Music, Games and the Tools tab in both windows.
The synthetic `RhythmDevice.exe` worker checks foreground loss, background playback, an active call,
manual tempo, automatic opt-in, game priority and revocation without opening a real audio endpoint.

Build 150 uses the desktop entry point, existing profile and 16-file updater layout. Run the CreatorTools cases below with `CreatorDesktop.exe` to exercise the regular desktop objects using a private test library and offscreen targets. The harness keeps the production launcher out of the test. Give each invocation its own new output directory. Keep test executables out of the portable ZIP.

Use `CreatorDesktop.exe --citrus "<Orange hat>" <new-output>` to re-export Oat, Clove and Lotus from the Creator Kit through the same CLI with a private library. It also tests the Crown handles on Kiwi and Shelly and the unchanged Ears controls on Lotus and Shadow. The standalone application reads its usual optional models and reports which body to get if one is missing.

Run `CreatorDesktop.exe --faces-rigs-warp <Creator> <new-folder>` on Windows for seven software-rendered controls including Briar and Comet. Every software-rendered repeat and restored face must match byte for byte. Comet also repeats the same drawn face before and after the style switch with diagnostic pixel counts. The full hardware test checks all 118 models, compares three independent seven-draw medians on each side of an edit and requires identical coverage, geometry, material, pose and framing. Run `Creator.exe --home` for the compact Outfit grid, including wheel and keyboard navigation, the last row and the accessory editor in both themes.

## Faces preview

Build 88 is the earlier local preview. It uses separate preferences, model directory and window classes.
Build it in the same workspace as the regular app. Choose a new output folder for each ZIP.

```bash
make -C Windows OUT="$SHADOW_WINDOWS_AREA" preview "$SHADOW_WINDOWS_AREA/PreviewIsolation.exe" "$SHADOW_WINDOWS_AREA/CreatorTools.exe"
python3 -B Windows/Preview/package.py "$SHADOW_WINDOWS_AREA/RoomPreview.exe" "$SHADOW_WINDOWS_AREA/local-preview"
```

Use a different new folder for each run of `Custom.exe`. Pass the path to `Art/Creator`
in the source tree. The four Custom Studio and three Wild Studio examples use starter bodies.

| Check | Coverage |
| --- | --- |
| `CreatorTools.exe --faces-files <Creator> <new-folder>` | V1–3 exchange, boundary values, 240,000 points, invalid files, profile chunks and reset. |
| `CreatorTools.exe --faces-rigs <Creator> <new-folder>` | 118 models, stock, drawings, meshes and mixed features, action priority, inherited colors, rest poses and reset. |
| `CreatorTools.exe --faces-layout <Creator> <new-folder>` | Three pets, both themes, four window sizes, 100–150% scale and enlarged editor. |
| `CreatorTools.exe --faces-ui <Creator> <new-folder>` | Direct editor events, interrupted strokes on both pads, action timing, mirrored drawing, recovery, export and redo. |
| `CreatorTools.exe --faces-pages <Creator> <new-folder>` | All three designs in the tray panel, home, editor, Play, Studio and two photo exports. |
| `"Shadow Playroom Preview.exe" --check-faces` | Reopen the three packaged designs, change each feature, undo and preview actions offscreen. |
| `CreatorTools.exe --files <Creator> <new-folder>` | Version 1 and 2 exchange, conflicting slots, the full limits, precision, malformed files, local preservation after a mesh change, Lookbook and private profile readback. |
| `CreatorTools.exe --layout <Creator> <new-folder>` | All three examples, three sizes, both themes and 150% scaling on offscreen Direct3D pages. |
| `CreatorTools.exe --pages <Creator> <new-folder>` | Open a saved design from the tray panel, follow it to Pets, Play and Studio, render a 2K photo and a transparent sticker. |
| `CreatorTools.exe --ui <Creator> <new-folder>` | Window events, fast painting, erasing, picking, layer order, edited stamps, feature drags, all nine motion samples, part placement, interruption recovery, a copy and cross-pet drawer reuse. |
| `CreatorTools.exe --surfaces <Creator> <new-folder>` | All 118 bodies with extreme face controls. Projected picks and actual pigment under the brush, eight portraits per pet, both drawing tools at every practice-pad angle and clipping checks. |
| `"Shadow Playroom Preview.exe" --check-creator` | Extract the whole archive first. Exercise the adjacent Eclipse and Valentine files, editor pages, layer order, Undo and motion without displaying a window. |
| `Bench.exe` | Build the same test source against both revisions. Compare cache-warm pose draws and readback at 30 Hz with the editor closed. This measure excludes the desktop compositor. |
| `Custom.exe --files <Creator> <new-folder>` | Cross-platform v1 recipes, sparse and legacy files, boundaries, malformed values, imports, set overrides and named looks. |
| `Custom.exe --ui <Creator> <new-folder>` | Real editor controls at four window sizes, both themes, scrolling, keyboard and pointer edits, paw timing, creation, sharing, copy and cancel. |
| `Custom.exe --render <Creator> <new-folder>` | Direct3D material changes, camera clearance, editor and paw poses, 118 templates, 32 looks and four recipes. |
| `Custom.exe --rhythm <Creator> <new-folder>` | Check timing against synthetic beats, the full tempo range, all 118 pets, protected states and exact program matching. |
| `Custom.exe --rhythm-ui <Creator> <new-folder>` | Check the desktop settings controls in both themes and the compact panel, including per-game consent, tap tempo, pause and removal. |
| `RhythmDevice.exe` | Test the audio worker using simulated Windows interfaces and no live output. |
| `Custom.exe --wild <Creator> <new-folder>` | Render 118 groomed pets, the three new cats, eight Brush and fluff combinations and three starter examples with the real editor camera. |
| `"Shadow Playroom Preview.exe" --check-wild` | Open the three adjacent Wild Studio files, check grooming reset and preserved coat color. |
| `Grove.exe --upgrade <prior> <new-folder>` | Use a read-only folder of the 94 packed .cat payloads from 0.5.0, named by pet. Verify the 18 permitted replacements, 76 unchanged pets, interruption, bad data, retry and saved designs. |
| `Creator.exe --refresh-library <prior> <new-folder>` | Use the same inputs to check separate Get and Update controls, mixed selection, current-pet replacement and pointer themes on both surfaces. |
| `Overlay.exe --hardware` or `Overlay.exe --warp` | Exercise private transparent surfaces, resize and alpha guards, missed frames and protected monitors. No system cursor change or controller launch. |
| `Custom.exe --render-warp <Creator> <new-folder>` | Repeat the same cases with the Windows software renderer. All repeated and restored pixels must match exactly. |
| `"Shadow Playroom Preview.exe" --check-custom` | Use the unmodified extracted app. Open all four examples, change the build, show the paw pads and recolor them. |

Both render checks require exact restoration of the material settings, fitted geometry,
pose and camera. For each material control, they compare seven draws of the same
input before and after the edit. Only when identical draws vary on hardware does
the test use the bounded median comparison from the portable pet tests. Coverage
must always match exactly. The head adjustment must visibly change the pose.

Run `ArtRoutes.exe` for the foreground routing rules and simulated toolbar checks.
The drawing tests can run separately to release the graphics device between passes.

| Check | Coverage |
| --- | --- |
| `Drawing.exe --bounds` | Both fitted tools at every practice pad angle, 48 phases, three face widths, all 118 pets, 32 additional looks, 54 outfits and four paper sizes. Includes both tips, the outline and a pixel for rounding. |
| `Drawing.exe --shaped-bounds` | Repeat the camera sweep with both extremes of the body and head sliders. |
| `Drawing.exe --controls <new-folder>` | Sketch, change inks, turn, lock a tool, add and remove an app, undo and clear in twelve window and panel layouts. |
| `Drawing.exe --views <new-folder> <Acorn.glb>` | Real offscreen paintbrush and pencil renders at three angles on every body and look. Also checks outfits, repeatability, keyboard and impact suppression, and the imported-body fallback. |

All checks use private textures or in-memory geometry. They never drive an external app.
Use the paper camera for this comparison. A square tightly cropped to the pet can cut the
tip away even when it is visible in the practice area. In particular, check Flynn at turn
two (yaw +0.67) and idle phase 20/48 in the largest layout.

Extract the ZIP and run `"Shadow Playroom Preview.exe" --check-drawing` for a silent
offscreen check of both tools on the 21 starters, the pad and its controls.
Run `"Shadow Playroom Preview.exe" --check-room` in the disposable profile.
The packaged executable renders four pages, including every Studio tool and Photo, at two sizes with both themes, with no desktop session. The preview ZIP also includes the offline pack. Copy only the test executable to a fresh directory and run `PreviewIsolation.exe --missing-pack` there to check the offline fallback.
Use `PreviewIsolation.exe --windows` for the hidden Win32 window and panel test. It checks input routing
before and after creating the tray panel, each typed letter, both swap chains, accessibility controls,
suspension, draft retention, reopening the main window and release after close.
The data path retains the Playroom 134 name. In a fresh test profile run `PreviewIsolation.exe "%LOCALAPPDATA%\Shadow Playroom Preview 0.7.0 (134)" <Acorn.glb>`
using Windows command prompt syntax and the path to the sample file. The helper refuses a populated
preview folder. It uses its own registry and writes only the sample body and model under the test profile.
Append `--all` to load every optional body through the offline reader for portable file tests.

Run `"Shadow Playroom Preview.exe" --check-sound` to compare all 145 entries in the packaged
resource to the Windows adapter without using an audio device. `Sounds.exe` exercises
the mixer, mute, timing, fallback and actor selection. Give it an optional new directory
to write 153 mono WAV files for comparison, including eight timed trick mixes.
The cat meow plays at its original 32 kHz at every speed. All other files use 24 kHz.
`AudioDevice.exe` routes the two production playback threads into an in-memory WinMM
test sink. It checks streamed PCM, live volume and fades without opening a hardware device.

The build embeds ten Blender panoramas, two transparent alcoves and two sheets of small
decorations from `Art/Rooms`.
The package step checks their bytes against the current artwork. `Windows/PlayRooms.sh` is for the
older illustrated scenery and toy exports only.

## Offscreen checks

Use Windows paths for program arguments. Under Wine, convert absolute paths with `winepath -w`.
Pass each run a fresh output path. The act sheets need a directory that already exists.

| Command | Coverage |
| --- | --- |
| `Creator.exe --rooms [frames]` | Five panoramas by day and night with four aspect ratios, window transparency, photo crops and texture reuse |
| `Creator.exe --home` | Window and panel sizes, both themes, scenery reuse, rename, Shape, Sets and play state, plus the new settings routes |
| `Creator.exe --gestures` and `Creator.exe --outfits` | Nose taps, strokes, greetings, dressing and removing accessories across the 14 families |
| `Daily.exe` | Timed test with a local reply, an offline error, metering, activity and saved daily choices in an isolated registry |
| `PetFiles.exe <Art/Creator> <folder>` | Clothing, framing, imported models, saved copies and all 196 body and movement pairings |
| `PetFiles.exe --imports <Art/Creator> <folder>` | Imported designs and model editor at the minimum size in dark mode and at 125% scale in light mode. Use a fresh folder for each run. |
| `Pages.exe <folder> 2 window:cats:Shadow:dark:starter:preview:orchard` | Room Preview at double resolution, with the Orchard landscape |
| `Grove.exe <Art/Creator> <Clips> <new folder>` | Resources, offline installs, corruption, clip editing, GLB, restoration, cursor rasters, effects levels |
| `Grove.exe --lookbook <Creator/Lookbook> <new folder>` | All 12 starter recipes, native preset comparison and re-opening exported looks |
| `Transfers.exe` | Real request loop with a local WinHTTP substitute for redirects, partial content, cancellation and failures |
| `Creator.exe --grove` | Library, favorites, protected removal, copy, poses, cursor styles and audio controls |
| `Creator.exe --library [frames]` | Family buttons on both surfaces, keyboard focus, New filter, selection across filters, cancellation and retry, all 118 bodies |
| `Creator.exe --look-downloads [frames]` | Starter catalog, search beside a short name, two Shiba options, missing body offer, movement and draft preservation |
| `Creator.exe --wardrobe [frames]` | All 138 looks, 130 mixable pieces, 54 complete outfits and their reactions |
| `remote/LibraryQueue.exe` | Two concurrent requests, cancellation, corrupted response and retry with local fixtures only |
| `Features.exe --routes` | Simulated Snipping Tool selectors, ordinary editor windows, game and video policy and cursor restoration |
| `Creator.exe --play [frames]` | Six games, records, five rooms, all families, both layouts, keyboard controls, queued throws, gentle placement and parcel layering |
| `Creator.exe --studio [frames]` | Tricks on 118 bodies, 60 sit delays, 120 focus lengths, named looks, cursor styles, visits, keyboard and camera |
| `Creator.exe --photo [frames [Acorn.glb]]` | 55 poses, scenes, caption, stickers, full-size PNG, additional orientations for an imported pet and in-memory clipboard formats |
| `Creator.exe --sets` and `Creator.exe --riverside` | Set progress, individual slots, keyboard access, portraits, Unicode and movement choices |
| `Features.exe --settings` | Private settings and outfits across combinations |
| `Wander.exe --acts <folder>` | Family performances and movement |
| `Wander.exe --journey` | Synthetic monitor transitions on offscreen surfaces |
| `Pages.exe <folder> 1 window:cats:Shadow:light:starter:library=13` | Starter catalog page. The starter flag applies to the whole invocation. |

For a rollback trial, compile `GroveBridge.cpp` against the archived 0.4.2 build 56 sources and their
own resources. Name that helper `Reader56.exe` and place it beside the current `GroveBridge.exe`
target. Run the latter once. Both helpers share only a disposable, redirected HKCU test key.

For each optional frame export, supply an existing empty folder. Only the offscreen app canvas is exported. The queue test belongs in its own `remote` subdirectory with the 0.7.1 pack one level above. It links the local test transport in place of WinHTTP.

## Celebration

- Run `Creator.exe --collections <fresh-folder>` for the 12 paired seasonal recipes, costume controls, cape animation and static controls. `Creator.exe --gala-clock <fresh-folder>` covers the Lotus camera and direct Midnight shortcut in the smallest window.
- Run `Creator.exe --photo <fresh-folder>` for all six scenes, the six-second replay, paused PNG and Copy payloads, reduced motion and both layouts. Run `Overlay.exe --hardware` on a private test rig to exercise manual sparkles on a hidden surface.
- For the profile fallback check, compile the current `GroveBridge.cpp` and `GalaCompat.hpp` with `SHADOW_GALA_READER` against the previous 0.7.0 build's original objects and version header. Place that helper as `GalaReader.exe` beside the current `GroveBridge.exe` and run `GroveBridge.exe --gala`. The test redirects HKCU, reopens an edited profile with the older reader, and checks which slots changed.

## Packaged app

Use `Windows/Updates/feed.py` with `--package-only` for a local archive. Extract it into a new directory.
Run its `Shadow.exe --pet-guide` in the disposable profile before adding optional bodies. Expect 106
entries marked for download. Exercise `--check-pet` with Mittens and `--check-clips` with Hello.glb
from `Art/Creator`. With the full library installed in the same test profile, run
`Art/Checks/PortablePets041.py` and `Art/Checks/PortableSets042.py` against the extracted executable.
Both support `--compare` against the matching Mac reports.

The updater rehearsal uses `Tests/Windows/update_fixture.py` with `Future.exe` and a new fixture folder.
It creates its own disposable key. Pass that folder and a new trial path to `Updates.exe`. These checks
leave production signing and release publication separate.

For a local compatibility check, pass the portable folder to the fixture script in place of
`Future.exe`. Compare the resulting ZIP with the private portable ZIP byte for byte. Use
`Updates.exe --next-package <fixture folder> <new trial path>` with the production readers from
earlier builds using the current fixture test and each reader's own version header. The 0.7.0 desktop
reader should accept 0.7.1. Build 150 must reject reinstallation of the same version.
The fixture key stays in the disposable test directory. Keep this record out of releases.

After authorized signing, use `Updates.exe --inspect-pair <extracted portable folder> <folder with JSON and ZIP>`
for a read-only check. The current reader checks the pinned signature, update order, all 16 extracted
files, the version label and the separate build counter. No public connection or installation is needed.
