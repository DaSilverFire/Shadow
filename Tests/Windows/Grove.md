# Testing Shadow 0.4.3.1 on Windows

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

## Offscreen checks

Use Windows paths for program arguments. Under Wine, convert absolute paths with `winepath -w`.
Pass each run a fresh output path. The act sheets need a directory that already exists.

| Command | Coverage |
| --- | --- |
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

After authorized signing, use `Updates.exe --inspect-pair <extracted portable folder> <folder with JSON and ZIP>` for a read-only check. The current reader checks the pinned signature, correctly refuses a self-update, then compares all 16 extracted files with the signed ZIP ranges, the literal 0.4.3.1 label and the separate build counter. The same test driver compiled against the 59 application sources verifies that 59 skips this tag and refuses the file update. No public connection, installation or desktop session is needed.
