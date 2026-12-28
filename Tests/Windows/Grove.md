# Testing Shadow 0.4.4 on Windows

Use a clean source copy, MinGW-w64 and an empty output directory. From the project root, run
`script/test_core.sh` and set `SHADOW_WINDOWS_AREA` to an absolute build path. If the shared library has
already been built, point `SHADOW_PETS_BUNDLE` at the folder containing `Cats/PetCatalog.json` and
`Shadow-Pets-0.4.3.shadowpack`. The resource builder checks that folder against all 90 source models.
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

## Room Preview

The preview is a separate app with its own preference path, model directory and window classes.
Build it in the same workspace as the regular app. Choose a new output folder for each ZIP.

```bash
make -C Windows OUT="$SHADOW_WINDOWS_AREA" preview "$SHADOW_WINDOWS_AREA/PreviewIsolation.exe"
python3 -B Windows/Preview/package.py "$SHADOW_WINDOWS_AREA/RoomPreview.exe" "$SHADOW_WINDOWS_AREA/local-preview"
```

Extract the ZIP and run `"Shadow Room Preview.exe" --check-room` in the disposable profile.
The packaged executable renders the three pages at two sizes with both themes, with no desktop session.
Use `PreviewIsolation.exe --windows` for the hidden Win32 window and panel test. It checks both swap
chains, the accessibility controls, typed input, suspension, draft retention and release after close.
In a fresh test profile run `PreviewIsolation.exe "%LOCALAPPDATA%\Shadow Room Preview 0.4.4" <Acorn.glb>`
using Windows command prompt syntax and the path to the sample file. The helper refuses a populated
preview folder. It uses its own registry and writes only the sample body and model under the test profile.

Use `bash Windows/PlayRooms.sh /path/to/new/folder` on macOS to render the room backdrops from the
shared Swift geometry. Compare the output with `Windows/Art` before replacing any assets.

## Offscreen checks

Use Windows paths for program arguments. Under Wine, convert absolute paths with `winepath -w`.
Pass each run a fresh output path. The act sheets need a directory that already exists.

| Command | Coverage |
| --- | --- |
| `Creator.exe --home` | Window and panel sizes, both themes, scenery reuse, rename, Shape, Sets and play state, plus the new settings routes |
| `Creator.exe --gestures` and `Creator.exe --outfits` | Nose taps, strokes, greetings, dressing and removing accessories across the 14 families |
| `Daily.exe` | Timed test with a local reply, an offline error, metering, activity and saved daily choices in an isolated registry |
| `PetFiles.exe <Art/Creator> <folder>` | Clothing, framing, imported models, saved copies and all 196 body and movement pairings |
| `PetFiles.exe --imports <Art/Creator> <folder>` | Imported designs and model editor at the minimum size in dark mode and at 125% scale in light mode. Use a fresh folder for each run. |
| `Pages.exe <folder> 2 window:cats:Shadow:dark:starter:preview:orchard` | Room Preview at double resolution, with the Orchard landscape |
| `Grove.exe <Art/Creator> <Clips> <new folder>` | Resources, offline installs, corruption, clip editing, GLB, restoration, cursor rasters, effects levels |
| `Transfers.exe` | Real request loop with a local WinHTTP substitute for redirects, partial content, cancellation and failures |
| `Creator.exe --grove` | Library, favorites, protected removal, copy, poses, cursor styles and audio controls |
| `Creator.exe --library [frames]` | Family buttons on both surfaces, keyboard focus, selection across filters, cancellation and retry, all 90 bodies |
| `Creator.exe --look-downloads [frames]` | Starter catalog, search beside a short name, two Shiba options, missing body offer, movement and draft preservation |
| `Creator.exe --wardrobe [frames]` | All 122 looks, 130 mixable pieces, 54 complete outfits and their reactions |
| `remote/LibraryQueue.exe` | Two concurrent requests, cancellation, corrupted response and retry with local fixtures only |
| `Features.exe --routes` | Simulated Snipping Tool selectors, ordinary editor windows, game and video policy and cursor restoration |
| `Creator.exe --play` | All families, both layouts, queued throws, ordinary drag, gentle placement, scores and parcel layering |
| `Creator.exe --sets` and `Creator.exe --riverside` | Set progress, individual slots, keyboard access, portraits, Unicode and movement choices |
| `Features.exe --settings` | Private settings and outfits across combinations |
| `Wander.exe --acts <folder>` | Family performances and movement |
| `Wander.exe --journey` | Synthetic monitor transitions on offscreen surfaces |
| `Pages.exe <folder> 1 window:cats:Shadow:light:starter:library=13` | Starter catalog page. The starter flag applies to the whole invocation. |

For a rollback trial, compile `GroveBridge.cpp` against the archived 0.4.2 build 56 sources and their
own resources. Name that helper `Reader56.exe` and place it beside the current `GroveBridge.exe`
target. Run the latter once. Both helpers share only a disposable, redirected HKCU test key.

For the three optional frame exports, supply an existing empty folder. Only the offscreen app canvas is exported. The queue test belongs in its own `remote` subdirectory with the original 0.4.3 pack one level above. It links the local test transport in place of WinHTTP.

## Packaged app

Use `Windows/Updates/feed.py` with `--package-only` for a local archive. Extract it into a new directory.
Run its `Shadow.exe --pet-guide` in the disposable profile before adding optional bodies. Expect 78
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
builds 59, 60 and 63. The older readers should accept 0.4.4 and the matching reader must decline a
self-update. The fixture key stays in the disposable test directory. Keep this record out of releases.

After authorized signing, use `Updates.exe --inspect-pair <extracted portable folder> <folder with JSON and ZIP>`
for a read-only check. The current reader checks the pinned signature, update order, all 16 extracted
files, the version label and the separate build counter. No public connection or installation is needed.
