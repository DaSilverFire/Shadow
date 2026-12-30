# Building Shadow, and making another cat

Run everything from the folder with `Package.swift`. For a ready-to-run copy, use the [release downloads](https://github.com/DaSilverFire/Shadow/releases/latest).

## The 0.6.0 desktop apps

[Studio and preview](../Art/Handoff/Hearth050.md) · [Mac builds and updates](../Art/Pipeline/Updates/README.md) · [Windows builds and updates](../Windows/Updates/README.md)

Distribution builds use the shared pet collection below. Mac build 119 and Windows build 118 use separate increasing counters. A Room Preview build is for testing the interface in a separate profile. Use the normal desktop build for the cursor and updater.

## Check the Workshop

The [paint and accessory guide](../Art/Creator/Workshop/README.md) covers version 2. The [face guide](../Art/Creator/Faces/README.md) covers version 3. The [details guide](../Art/Creator/Details/README.md) covers version 4. Try the [Living Desktop room](../Art/Creator/LivingDesktop.md) and the interactive drag and scroll panel under **Settings → Cursor → Try moves**. Build all native objects together because the shared portrait includes expression timing. With the complete source collection, use `script/test_core.sh` followed by `Art/Checks/check-workshop.sh`. Use an empty `SHADOW_WINDOW_PROOF` output folder if you need offscreen editor images.

## Build the 0.6.0 collection

Both desktop apps share the same pet catalog, body data and pose channels. A source build can use the full set. Distribution builds include twelve bodies, all fourteen families of movement and a catalog of optional models. The starter Mac app is checked against a 100 MB limit.

```sh
python3 -B Art/Pipeline/Library/bundle.py make Assets/Cats staging/pets 0.6.0
python3 -B Art/Pipeline/Library/bundle.py check Assets/Cats staging/pets 0.6.0
Art/Checks/check-studio.sh staging/pets staging/studio
Art/Checks/check-studio.sh staging/pets staging/wild --wild
Art/Checks/check-wild-core.sh
```

The studio check runs offline on macOS. [FamilyBatch](../Art/Checks/FamilyBatch.swift) covers mixed selections, cancellation, damaged entries, recovery and the full library. [FamilyInterface](../Art/Checks/FamilyInterface.swift) uses local events to exercise both native layouts, keyboard navigation, in-place downloads and a mixed outfit. It renders only the hidden test window. The suite also checks import, poses, cursor effects and audio. For distribution, follow [Mac updates](../Art/Pipeline/Updates/README.md) and the [Windows guide](../Windows/Readme.txt). Distribute `Shadow-Pets-0.6.0.shadowpack` as its own asset. Read each model from its declared byte range and verify the digest in the bundled catalog before opening it.

## Sets and file exchange in 0.4.3

The desktop apps draw 90 pets. Mac build 61 and Windows build 60 use the [same set definitions](../Art/Creator/SetCatalog.json). The [creator guide](../Art/Creator/README.md) explains the five slots. A selection is saved in `finish.setPieces`. Original whole outfits can still use `finish.memeKey`. A file cannot provide both. The engine derives the reaction from the items on the pet. Free Roam performs its own actions independently.

Use a full test collection with all 90 bodies available and a fresh output path. Set `APP` to the Mac application bundle or to the Windows executable on its own platform.

```sh
python3 -B Art/Checks/PortableSets042.py "$APP" --out staging/sets
python3 -B Art/Checks/PortablePets041.py "$APP" --out staging/legacy
```

The first command checks 130 individual items, 54 assembled outfits, eight mixed designs and 65 invalid selections. The second checks 1,260 pairings of a body and movement, 12 names and six earlier outfits. Use `--compare` with the other platform's `Sets.json` or `Checks.json` to check the results.

On Mac, `bash Art/Checks/check-mac.sh --set-frames` measures the fit of complete sets and mixed pieces across all fourteen families. Run it in a graphical session. To record the offline reaction videos, follow the [export guide](../Art/Pipeline/Looks/README.md). Use [the Mac update guide](../Art/Pipeline/Updates/README.md) and [the Windows update guide](../Windows/Updates/README.md) when preparing signed update feeds.

## Shared Free Roam

Run `Art/Checks/check.sh` for both sides of every trick, pose bounds, collision and continuity checks. The renderers use `sc_roam_advance` and `sc_roam_pose`. Ask `sc_roam_prop` for the position of a toy relative to the anchor, with indices 0 through 2 for the three bubbles. Use `sc_roam_resting` before slowing the refresh rate. The live film uses the same entry points. [Rebuild the film and wardrobe](../Art/Pipeline/Looks/README.md).

## Play and Free Roam on Mac

Run `Art/Checks/check-mac.sh` for the AppKit and Metal checks. [PlayChecks](../Art/Checks/PlayChecks.swift) tests each pet family, direct input, the accessible controls, solo play and all three games. [FreeRoamChecks](../Art/Checks/FreeRoamChecks.swift) exercises wide and portrait displays, ledges, missing windows, the wallpaper edges and the toy bag. [VideoChecks](../Art/Checks/VideoChecks.swift) covers protecting another monitor and losing playback state. These tests create their own local fixtures.

[Games & Apps](../Art/README.md#games--apps) stores per-app choices by bundle ID. Keep the game identification list separate. [FullscreenVideo](../Sources/ShadowMac/FullscreenVideo.swift) uses a read-only, optional system playback interface. That interface is private and may be unavailable. If the player cannot report a reliable pause, Shadow keeps the display clear. No media description, page title, audio, screen image or keystroke is used for this decision.

## The Mac app

You need a current Xcode. The app runs on macOS 14 or later.

```sh
./script/build_and_run.sh              # debug build, and open it
./script/build_and_run.sh --package    # release build in dist/Shadow.app
SHADOW_UNIVERSAL=1 ./script/build_and_run.sh --package    # for Apple silicon and Intel
```

The script stops the copy it built before, puts the app together in a temporary folder, signs it for this computer and checks the signature. The cats are packed on the way by `script/pack.py`, which more than halves the app, and the engine opens them again in a few milliseconds. A release with a path of this computer in it is refused, as pictures made by Blender like to bring one along.

If the project is in a synced folder such as iCloud Drive, keep the build elsewhere: `SHADOW_SCRATCH` is for the compiler's files, and `SHADOW_BUILD_AREA` for signing.

```sh
./script/dmg.sh dist/Shadow.dmg        # disk image. Needs dmgbuild 2.0.0, and never overwrites one
```

### Mac Setup

With a signed release bundle in a local build directory, run the following to create and validate a package without installing anything.

```sh
bash Art/Pipeline/Living/macos_setup.sh dist/Shadow.app dist/Shadow-Setup.pkg
bash Art/Pipeline/Living/macos_setup.sh --verify-only dist/Shadow.app dist/Shadow-Setup.pkg
```

Opening the package in Installer targets the current user's `~/Applications/Shadow.app`. Quit any earlier copy first. Use Spotlight to open Shadow, then choose **Settings → Apps → Open at login** to opt in. If macOS asks for approval, use **Review** to open Login Items. The switch is disabled on a disk image or in Downloads. The pet library and sound files stay in Application Support. To remove the app, turn off Open at login, quit and move the installed copy to the Trash.

The regular `script/notarize.sh` path creates setup in addition to the disk image. Set `SHADOW_INSTALLER_SIGN` to the Developer ID Installer identity and `SHADOW_NOTARY` to a notarytool profile before an authorized public build. The script separately signs, submits, staples and checks the installer. Without the installer identity it labels the local package `.unsigned.pkg`. Never publish that file. Keep the signed updater feed pointed at its established update archive. [Packaging details](../Art/Pipeline/Living/macos_setup.md).

## Tests

```sh
./script/test_core.sh                  # behaviour, a few seconds. Add names to run only some groups
swift test                             # the Mac side. Needs Xcode, not only its command line tools
./script/test_pointer.sh               # hiding and returning the arrow, on this Mac. Quit Shadow first
./script/test.sh                       # behaviour, sheets and the Mac side
```

`test_pointer.sh` makes the arrow come and go for about 12 seconds. With `--overview` it opens and closes Mission Control too. Run it on a new version of macOS before anything else. If one of its checks fails, `CursorLease.swift` says which rule of the window server that was.

Set `SHADOW_LOOK_DIR` to a folder when running `swift test` to keep the pictures that the overlay test makes.

```sh
./script/build_and_run.sh --review     # opens each page of the window in light and dark, then quits
./script/build_and_run.sh --audit      # counts what happens on the desktop into .build/desktop-audit.json
./Tests/Desktop/probes.sh              # an ordinary app and a pretend game to try him on
```

The review saves pictures too, but only a look at the window itself shows him, as he is drawn by the graphics chip.

```sh
./script/pages.sh /tmp/pages window:cats:Mochi:dark panel:settings:Mango:light    # any page, without opening anything
```

## Measuring

`Tests/Desktop/Meter.c` reads the processor time of a running copy. Compare cycles rather than the share of a core, which also depends on how fast the processor happens to run. Measure moving and asleep, a few times each, with nobody at the Mac.

## A cat is a file

`Assets/Cats/Shadow.cat` holds everything that is particular to Shadow, and there is one such file for each of the others. The app comes with every cat in that folder, and offers them in its settings and its menu. `Shadow.png` next to it is his face for the menu.

- **Shape, bones and colours** are in `Art/Blender/Shadow.blend`, and in a Blender file for each other cat.
- **The other cats** are made out of Shadow by `Art/Pipeline/cats.py`, with one short function for each: his shape, his markings, his eyes and the light on him.
- **Performances** are the same for all of them. They are in `Art/Pipeline/motions.py`, `extras.py`, `falls.py` and `hands.py`, with key poses in `keyposes.py`, and are packed from there. The actions in `Shadow.blend` are baked from them, for looking at and for rendering sheets. Editing an action in Blender by hand changes the sheets, not the live cat.

```sh
./script/cats.sh                       # packs every cat in Art/Blender, with a picture of his face
./script/cats.sh Shadow Mango          # or only these
```

That takes a few seconds for each, with Blender 5.2.2. If Blender isn't found, set `BLENDER` to its executable. Do it for all of them after changing a performance, and bake that performance into `Shadow.blend` as well, so that the two agree. The result is a new file, never the one you started from.

```sh
blender -b --python Art/Pipeline/rebake.py -- Art/Blender/Shadow.blend New.blend walk run
```

### Changing a cat, or making another

1. Change his function in `cats.py`, or add one with a name of his own. The numbers for the ears, the trunk and the tail are explained at the top of the file.
2. Make his Blender file: `blender -b --factory-startup --python Art/Pipeline/cats.py -- Art/Blender/Shadow.blend Art/Blender Mango`
3. Pack him: `./script/cats.sh Mango`
4. Build the app. He is in the settings right away.

It also works by hand. Copy a Blender file, and change the shape and the colours in Blender:

- Keep the names of the bones, and paws about where they are. All cats share the same way of walking. How far they reach is a constant in `Follow.hpp`, so a cat with very different proportions would need its own.
- Materials with *velvet* in their name are coloured by the angle of the surface, from the picture in the material. *Iris* is a picture on a flat eye. `Lid`, `Line`, `Mouth` and `Tongue` have one flat colour each.
- Markings are a colour attribute called `Coat`, on the points of every mesh with fur. It multiplies the velvet, so make the velvet light for it.
- The scene's custom property `outline` is the line around him: red, green, blue and strength, from 0 to 1. Without it he gets Shadow's.

## Signed, for other people's computers

What the scripts above make is only signed for the computer they ran on. Elsewhere macOS and Windows warn about it.

**Mac.** For a starter edition with updates, follow the [Mac release guide](../Art/Pipeline/Updates/README.md). Use a Developer ID certificate, submit the signed application to Apple and validate the stapled ticket in the finished disk image. Verify both the appcast and the exact disk image with the public key that the previous version trusts. A local development build uses its own signing configuration.

**Windows.** Only a signature from a company that Windows trusts helps. One made at home doesn't, and Smart App Control ignores it. There are two ways:

- **The Microsoft Store** signs a package itself, for free. The Partner Center shows four values once a name is reserved, and they go into `who.json`. `Tests/Windows/Package.cpp` lets Windows read the result, and `makeappx unpack` from Microsoft's SDK checks it more strictly.
- **A certificate**, such as Azure Artifact Signing, for `Shadow.exe` itself. Windows may go on warning until enough people have used it.

```sh
python Windows/Store/pack.py Shadow.exe who.json Shadow.msix
```

In a package some things are different: Windows keeps his settings in a private place, and his notes go to the temporary folder. It has been read by Microsoft's tools, but not been installed yet.

## Films

```sh
./script/film.sh                       # Docs/Turns.mp4, Falls.mp4, Gestures.mp4 and Sleep.mp4. Needs ffmpeg
```

They are drawn by the app's own engine and renderer.

## Windows

The Windows build uses MinGW-w64. [PetResources.py](../Windows/PetResources.py) embeds twelve starter pets, movement tracks for all fourteen families and a catalog in `Shadow.exe`. The portable folder also contains two command files, a readme, eight licenses and four creator files. Set `SHADOW_PETS_BUNDLE` to the directory containing `Cats` and the matching optional pack to reuse a collection. The pack stays outside the portable folder.

Follow the [Windows test guide](../Tests/Windows/Grove.md) to check profiles from 0.4.2, the editor, the whole collection, offline installs, interruptions and movement on a second monitor. Run the [shared core tests](../script/test_core.sh) on the same sources.

```sh
brew install mingw-w64 && brew install --cask wine-stable    # Wine only to try it
./script/windows.sh                    # dist/Shadow for Windows, after running the engine tests as a Windows program
./script/windows_art.sh                # his icons, signs and toys, only after they have changed
make -C Windows OUT="$SHADOW_WINDOWS_AREA" tools   # after setting the path as in the Windows test guide
```

### Windows app source

| File | |
| --- | --- |
| `Main` | One copy of the program, his head next to the clock, and its menu |
| `Front` | The app's window and the panel next to the clock |
| `Updates`, `UpdatePage` | Daily checks by default, saved opt-out, manual checks and approval before installing |
| `UpdateCatalog`, `UpdateTransport`, `UpdatePackage`, `UpdateInstall` | Windows release discovery, HTTPS, package verification, backup and rollback |
| `PetDialog`, `PetFiles`, `PetCheck` | Import, export, portable recipes and the command-line checker |
| `PetMesh`, `PetGLB`, `PetStorage` | Geometry, textures, fitting, movement actors and private model files |
| `Loading`, `LoadingLiquid` | Wait detection, chase timing, cached poses, split and merge |
| `Pages`, `Customize`, `Look` | The three pages and the one where he gets a name, colours, an outfit and a pace of his own, with the measurements and colours of the Mac's |
| `Ui` | What they are made of: buttons, sliders, fields, words and icons, drawn with Direct2D |
| `Pets`, `Finish`, `Prefs` | Who there is, how he is dressed, and what is kept of it in the registry |
| `Racks`, `Gear`, `Cloth` | What there is to put on. `script/wardrobe.py` makes these three from the Mac's sources, see below |
| Show, PlayPage, PlayRounds, Toys | Room rendering, game input, the eight toys and their physics |
| GameSettings, ScreenSurvey, NowPlaying | Per-app following, full-screen geometry and playback state |
| Wander, WanderArt, PaperLight | Shared ShadowCore motion, toy compositing and the lit wallpaper fold |
| `Sight`, `SightEditor` | One still image for the preview and for the game window. Placement and opacity reuse it. |
| `EdgePlay`, `EdgeEditor`, `Greeting` | The outer-edge visit, selection of return tricks and continuous vertical sprint. Settings has its own preview engine. |
| `Dreams` | Sleep timing, species rotation, jaw tracking and the Direct2D thought bubble in Play and on the desktop. |
| `Voice`, `Foley` | What he says, and what he can be heard doing |
| `Desktop` | The one on the desktop, on a thread of his own. The same rules as `Desktop.swift` |
| `Studio`, `Marks`, `Stage` | Drawing him with Direct3D 11, the rings, keyboard and bubble with Direct2D, and the window he is in |
| `Pointer` | Themed standard cursor roles, client tool accents and the process that restores the cursor |
| `Senses` | Mouse, number of keys and fingers on a touchpad, by Raw Input |
| `Writing` | Where the box is that somebody writes in, so that he can walk out of it. The rules of `TypingSpace.swift` |
| `World` | Displays, games, menus, music, volume and battery |

**Watching from a spare screen since Windows 3.6.1.** A game, an excluded program and a program with its own cursor all use `Desktop::makeWay`. Keep the position where the pet started the trip while the same window occupies the same display. `Retreat::plan` measures the shortest distance from there to each spare screen in desktop pixels. A longer shared edge breaks a tie. A moved window or a changed display layout prompts another choice. The destination work area and its scale determine where the pet sits.

**What there is to wear is drawn once, for the Mac.** `script/wardrobe.py` reads `CatRenderer.swift`, `PetWardrobe.swift`, `PetGear.swift` and `PetChristmas.swift` and makes C++ and HLSL of the names, the colours, the shapes and the cloth. `script/windows.sh` calls it first. So a new hat on the Mac is there on Windows with the next build, with nothing to do but look at it. The script understands no more of Swift than those files make use of, and stops with a word about it when something is new to it. `script/wardrobe.py check` says whether the three files are up to date.

**Creator and faces in 3.5.** Build the entire app and the engine together after the shared `SCPortrait` layout changes. The 16 portraits in `Assets/Cats/Looks.png` travel in a single FACE resource. Only CAT resources appear in the original pet list. Run `Creator.exe` with the full set of pets. It renders to memory and feeds events only to its own controls.

**Reactions in 3.6.** Compile the shared core, including `Muzzle.cpp` and `MemeKit.cpp`, and every adapter that reads `SCPortrait`. The Direct3D renderer uploads the fitted dog head and costume geometry when the shape changes. The draw call extends the skin palette on a copy of the pose. The original 48 joints remain available to the engine. A timed splash replaces the fallback puffs.

**Play and app routing in 3.8.4.** The regular build embeds the room compositions and sprites under Windows/Art. On a Mac, script/windows_play_art.sh regenerates them from the same drawing functions used by the Mac app. Run Creator.exe --play and Creator.exe --games for in-memory control checks. Features.exe --routes covers video and per-app decisions. Media.exe feeds synthetic WinRT sessions to the production state reader. Media.exe --broker additionally requests the Windows session manager without enumerating any personal sessions. Features.exe --settings adds isolated registry round trips. The survey only enumerates visible window geometry and program identity. It requests playback state on a worker when a recognised player covers a display. Ambiguous, stale or unavailable information keeps that display clear.

**Cursor tools.** Arrows.exe tests the standard roles and synthetic client cursors. Its optional --viewers argument takes a local fixture directory. Use ref for the Windows cursor resources listed in Chromium’s ui/resources/ui_unscaled_resources.grd and other for Mozilla’s widget/windows/res cursor files. Test inputs stay outside the app and its package. The client cursor keeps its native hot spot. The click-through overlay follows the actual mask. Programs that paint their pointer directly into their own surface cannot be identified this way.

**Directional cursors in 3.8.3.** Keep the five Windows move and sizing roles in `Pointer::forRole`, including the restore and Start-menu composition paths. They share the dot palette. A text-selection change must leave their hit points and arrows intact. `ArrowSensor` uses a bounded frame hit test for title bars and inspects the cursor bitmap for app-owned row and column grips. The mouse stays with the app. Only the backing is drawn on the transparent layer. Check split controls in both directions, the normal window buttons and dragging across a client area. A custom cursor that does not resemble a divider stays with its app.

The offline cursor tool constructs its own handles. For additional compatibility testing, pass local copies of Chromium’s [column and row cursor fixtures](https://chromium.googlesource.com/chromium/src/+/main/ui/resources/cursors/) as the two optional arguments in that order. Keep those external samples out of the shipping folder. The two cursor families are listed in [Chromium’s Windows cursor factory](https://chromium.googlesource.com/chromium/src/+/main/ui/base/win/win_cursor_factory.cc). For the standard Windows roles see [SetSystemCursor](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setsystemcursor).

**Spare screens in 3.8.2.** Step aside chooses a destination at departure. A pointer move during a game leaves that choice alone. After arrival, `Wander` uses the whole work area, with margins for paws, ears, and the toy. Test landscape, portrait, high DPI, taskbars, and an unplugged display. Confirm the pet returns when the app releases the pointer. Check **Roam the whole screen** off and Windows reduced motion separately. **Little tricks** controls solo play and the wallpaper effect.

`Surface.cpp` works from visible frame geometry in stacking order. Overlapping windows remove covered sections of a ledge. As of 3.8.3, the pet walks to an exposed side of the work area, lifts the edge and leaves a small travelling bump. A covered edge limits the width of the fold. When both sides are fully covered, exploration continues without that effect. The Windows renderer draws both the pet and the fold in the existing overlay. It does not capture the desktop. To rehearse movement without touching a player's desktop, use the offscreen tools below with fresh output directories. The normal Wander run queries display bounds and supplies invented windows. Its isolated `--journey` variant drives the desktop loop with simulated input, windows and screens. Run that variant only in the private Wine test prefix.

**Updates in 3.8.1.** Follow [the Windows release guide](../Windows/Updates/README.md) to build the ZIP, generate the separate signed Windows record when authorized and rehearse the restart in a test directory. Plain ZIP handoffs can be created with `--package-only`. Keep update tests and validation artifacts out of the release folder.

**Counting paw taps.** Raw Input starts a press and a poll may clear a missed release. The shared engine already counts a rising held bit. `Tests/Windows/TapChecks.hpp` replays the two input sources at 30, 60 and 120 Hz, including an early or late poll, a duplicate down, two real clicks between frames and a drag. Keep the fallback for a simulated hand or an unavailable raw device.

**Six families in 3.8.** See the [art guide](../Art/README.md). `script/pack.py` reads the idle clip’s family word for all 44 originals. Prefixes separate 11 cats, 11 dogs, eight foxes, eight rabbits, three red pandas and three raccoons. Use `sc_model_species` on the loaded model. The canine flag selects geometry and also applies to foxes, red pandas and raccoons. `script/windows_art.sh` rebuilds the light and dark tray icons, app icon, signs and toys on a Mac.

**Making a pet.** Keep the visible template and movement actor separate. The actor drives the walk, voice, treats and dreams. A custom model stores its mesh separately in `%LOCALAPPDATA%\Shadow\Models`. Each saved copy has its own ID. The import and export dialogs work on a draft. File commands are processed before the app singleton, profile and pointer guard. Use a new path with `--out`. See the [creator guide and sample files](../Art/Creator/README.md) for examples, limits and model options. The Windows build copies `Windows/Creator.md` to `Creator/README.md` alongside [Fig](../Art/Creator/Fig.shadowpet), [Acorn](../Art/Creator/Acorn.shadowpet) and [the GLB model](../Art/Creator/Acorn.glb). The three relative links in the template resolve in that extracted folder. The single-header JSON library is pinned in `Windows/ThirdParty`, with its license in `Windows/Licenses`.

Run `PetFiles.exe` with the extracted `Creator` folder and an empty output directory. It compares the supplied GLB with the Mac recipe, fits OBJ data, rehearses cancel, export, create, reopen and removal, and checks the 36 combinations of template family and movement. It writes to a private library under the test output. Use a fresh directory for each run. Open the exported recipes with the Mac checker as a compatibility test.

`PetFiles.exe` requires exact equality of the serialized mesh, fitted vertices, 48 joint transforms and shadows across library and export round trips. Compare seven unchanged hardware draws per state using the same controls as the coat test below. Log variation on the same input separately from differences between the two medians. `PetFiles.exe --warp Creator empty-folder` requires identical bytes in every software draw and both comparisons.

**Games and size.** Check all four choices on both surfaces with `Creator.exe`. Keep the exact slider values when assigning the nearest preset label. `Features.exe` exercises legacy game preferences, exclusions, custom pointers, the fixed crosshair, pointer restoration and display selection. Only **Step aside** sends the pet to a spare screen for a game. Excluded applications retain priority.

**Waiting.** A busy cursor and a launch detected as a window reaches the foreground can overlap. `LoadWatch` in `Loading.hpp` waits 80 ms before starting a reaction. Rapid completion, input, writing, a game, an excluded app and reduced motion are separate test cases. The chase uses 16 cached poses for five runners. `LoadingLiquid.hpp` handles the split and merge. The dot stays at the OS click location. Inspect the offscreen `loading.png` and check the return to one pet after an interruption.

**Coat restoration.** Use `Features.exe folder` to draw every original, Look, custom dye and restored state. The hardware test compares the median of seven identical draws per state. Every draw must keep the same coverage and avoid widespread colour changes. The restored image still has to meet the original peak and total limits. Use `Features.exe --warp other-folder` on Windows to repeat the test with software rendering and require exact restoration of every byte. Keep the settings check separate.

**Visible pages during a game in 3.7.2.** Foreground detection controls the desktop pointer. A visible Shadow window keeps the delay requested by its page, even if a game, a crosshair, an excluded app or a custom pointer owns the cursor. Windows can omit the occlusion status with flip presentation, so the app checks full coverage by the foreground client. A partial overlap or a window on another display must stay live. Locked, cloaked and covered pages keep their half-second minimum delay. Minimized windows skip drawing. The check in `Creator.exe` draws the real Pets page offscreen with a simulated display clock and no OS input. Test both a moving and a stationary game pointer.

**Eye turns in 3.7.1.** Run `Mouths.exe` and `Mouths.exe --warp` on Windows. They draw Shadow turning in both directions while idle, sitting and running. They then replay the Pets and desktop pointer paths with the shared engine, without moving the real pointer. Every open-eye frame through a 58° turn must show gold at both projected sockets. The separate fixed poses cover 60° and rear views. Run `Art/Checks/check-mac.sh` for the Metal counterpart. Keep the turn and pitch adjustments in `Studio.cpp` and `CatRenderer.swift` aligned. The canine rig, used by dogs, foxes, red pandas and raccoons, has different eyelids.

**Mouth checks.** Run `Mouths.exe` with all 90 pets available. The two optional PNG paths save close-ups and poses on private render targets. Check the cat smile and the rabbit's split lip separately from the lighting on the fur. The dog check measures the tongue beyond the lip in profile, its retraction during a bark and its disappearance in rear views. `--warp` repeats the checks with Windows software rendering and also measures full-colour connectivity for cats and rabbits. The interruption test checks the squeeze, burst, puddle and return against a control at 30, 60 and 120 Hz. A click starts immediately and the remaining splash fades over 85 milliseconds.

**Costumes.** `Reactions.exe` renders all 316 valid pairs of designs and costumes. There are 60 designs including the 16 extra Looks. Each cat or dog can wear six costumes and each fox, rabbit, red panda or raccoon can wear four. It checks clipping at a simulated screen edge, custom colours, animation progress, the shared rig and the splash tints. The first optional PNG shows the costumes from five angles. The second shows a cat and dog before, during and after the splash. `Creator.exe` exercises both Pets surfaces, draft isolation, pointer and keyboard selection, saved outfits, taking a costume off and the regular greeting switch. `Features.exe --settings` tests the stable keys and older profiles in a private registry. Run the separate `costume` chapter of `Trial.exe` on an idle PC to check the named Play action in the native tray menu.

**Dreams.** The normal Windows build extracts 21 miniatures from `DreamTiles.swift` with `script/windows_dreams.py`. The resource compiler combines them with five small decorations in `Windows/Art`. If you change `DreamInk.swift`, run `python3 script/windows_dreams.py --ink` on a Mac and check in those five PNGs. The build needs no Swift compiler on Windows.

There are several ways to try it, all in `Tests/Windows`:

```sh
make -C Windows OUT=/tmp/shadow-windows tools
Draw.exe Shadow.cat out.png 8 220 walk:0-1 spin@30:0-1    # moments of any performance
Pages.exe folder 1.5 window:cats:Mochi:dark panel:play:Mango:light:help     # any page, off screen
Draw.exe Shadow.cat out.png 1 300 set=santa hat=crown idle@-45:0.1-0.1        # with something on
Pages.exe folder 1.5 window:cats:Koda:light:coat=8c533e:wear=2:hats          # dressed, on the page for it. More words are in the file
Pages.exe folder 1.5 window:play:Biscuit:light:down=655,321:glide=400,190,.2:up=400,190:then=5    # with a pretend hand: he fetches
Features.exe folder                                       # loading, 16 Looks, 11 dreams, 264 edge visits and 440 sights
PetFiles.exe Creator empty-folder                          # models, private library, movement, costumes and round trips
PetFiles.exe --warp Creator other-empty-folder             # exact model data and pixel equality on WARP
Shadow.exe --pet-guide                                    # portable model requirements
Shadow.exe --check-pet Creator/Fig.shadowpet               # validate the family, mesh and all 59 clips
Shadow.exe --check-pet Creator/Acorn.glb --movement "red panda" --out NewReview
Pages.exe folder 1 window:cats:Jun:light window:settings:Bandit:dark:game=2:736x480
Features.exe --warp other-folder                          # identical coat pixels after removing a dye on Windows
Arrows.exe                                                # named Windows roles, custom dividers, text transitions and hot spots
Creator.exe --divider                                     # drag the practice divider in both offscreen editors
Creator.exe --arrows                                      # above plus spare display, update and timing checks
Wander.exe roaming Shadow Jun Bandit Biscuit Frost Maple    # synthetic journeys and a pose sheet per activity and actor
Wander.exe --warp software Shadow                           # same journeys and four sheets on the software renderer
Creator.exe --spare                                       # both settings layouts and every spare-screen control
Creator.exe --updates                                      # exercise both update layouts without contacting GitHub
Creator.exe --timing                                       # compare 60 virtual refreshes with and without a game
Creator.exe --warp --timing                                # repeat with the software renderer
Creator.exe                                                # offscreen creation, cancellation, nose taps and every greeting
Mouths.exe mouths.png poses.png                           # isolated mouth tests, interrupted pops and actual performances
Mouths.exe --warp                                         # Windows software renderer, full-colour connectivity
Reactions.exe outfits.png splashes.png                    # fitted costumes, edge clips and both splash colours
Reactions.exe --warp                                      # repeat with the Windows software renderer
Pages.exe folder 1 window:cats:Shadow:dark:memes:meme=gnarp window:cats:Koda:light:memes:meme=geeble:own=1
Pages.exe folder 1 window:cats:Ember:light:memes:meme=dive window:cats:Button:dark:memes:meme=magic panel:play:Clover:light
Draw.exe Koda.cat dog.png 5 200 skip-speed design=shiba meme=geeble meme@-35:0-1
Pages.exe folder 1 window:cats:Koda:dark:create:design=shiba window:cats:Domino:light:made=Fig:design=tortie:details
Features.exe --settings                                   # 480 saved designs in an isolated process registry
Pages.exe folder 1 window:settings:Shadow:dark:sight=0 panel:settings:Koda:light:edges=1
Pages.exe folder 1 window:cats:Biscuit:dark:details:glint=3:tip=2 panel:settings:Shadow:dark:text=3
Rehearse.exe folder                                       # the whole desktop part with a pretend hand, nothing on screen
Hum.exe                                                   # does he hear music, and only that? With a tone nobody hears
Hum.exe noises                                            # and does Windows hear what he does?
Closes.exe                                                # does he notice when a window is closed, and only then?
Drive.exe "run:Shadow.exe --log" wait:3000 windows cover:500 quit    # the real program, from the outside
Shadow.exe --balloon                                                 # asks the one that is running for his rarest trick
```

In Wine on a Mac, Direct3D 11 needs the DLLs of [DXVK for macOS](https://github.com/Gcenx/DXVK-macOS) next to the program, and Microsoft's own `d3dcompiler_47.dll`. Neither goes into the package, as every Windows has them. Wine only pretends to change the pointer, plays nothing, has no touchpad and doesn't keep the Start menu above others.

#### On a real PC

So every change should be tried on a real one as well. Wine never showed the worst mistake so far. Use the test executables with the matching raw `Shadow.cat` and packed fixtures. On a machine configured to run local scripts, the helpers can also drive them.

```powershell
powershell -NoProfile -File quiet.ps1 <folder with the tools> <folder for the results>    # shows nothing, 45 seconds
powershell -NoProfile -File trial.ps1 <tools> <results> <Shadow.exe> "rest:60 no-pictures puppy precision borders sight"
```

Most of the program consists of the pet packs. `delta.py <old> <new> <patch.gz>` locates unchanged blocks even when the resources move and verifies the patch by reading it back. `patch.ps1 <old> <patch.gz> <new>` reconstructs the file on the PC. Compare its SHA-256 against the source build before using it.

Run the tools from a separate test directory. `quiet.ps1` runs engine groups, feature checks, creator interactions, mouth and costume checks, offscreen rehearsal, pages and `Hum`. If PowerShell scripts are disabled, you can run the test executables directly. No Windows settings need changing.

For the live tests, quit Shadow when idle and use the actual built program alongside the trial tool. These four runs exercise the controls and monitor changes without taking pictures of the screen.

```powershell
.\Trial.exe $app $first rest:60 within:900 most:260 no-pictures puppy precision borders sight
.\Trial.exe $app $second rest:60 within:900 most:285 no-pictures petted clothed created looks dot write fetch
.\Trial.exe $app $third rest:60 within:900 most:180 no-pictures game
.\Trial.exe $app $fourth rest:60 within:900 most:200 no-pictures families costume
```

The `families` chapter makes a Frost with Snow Dive and a Maple with Hat Trick. It switches to another family and back, double-clicks the new pets, removes them and selects Dune and Button from the tray. The `costume` chapter checks the Keyboard Cat preview, saved action and tray replay.

The `game` chapter uses a trial window that takes over the main display and another with a custom cursor. With three or more screens it repeats from the opposite side. Check both destinations, whether the pet stays there when the pointer moves, and whether the pet and dot return. In `no-pictures` mode it checks the position of Shadow's own window and skips the display timing capture. `Features.exe` covers the geometry separately, including vertical layouts, mirrors, gaps, reordered screens and mixed scaling.

Use fresh output directories and inspect the last line of each `trial.txt` as well as the exit status. The trial checks that its input monitor started, stops on physical input and limits cleanup to the executable in the test folder. The test temporarily renames the Shadow profile, runs in a clean one and restores the original on exit. If the backup name is already present, the trial refuses to begin. Check for an interrupted trial before proceeding.

`Trial.exe` uses the real program with a mouse and a keyboard of its own: the window and its buttons, the panel, running on every display, clicks, dragging, menus and his own one, writing in a box he stands on and in one for a password, a name, a coat and a bandana by hand, a stroke and a pat, a Christmas set with another hat, a cat that is made and removed again, a dot in other colours, a game of fetch, the balloon, every pet as the pointer, a pretend game, the Start menu, how much he costs, and whether the arrow comes back however he ends. It waits until nobody has touched the PC for a while, covers everything with a cloth, and stops as soon as a real mouse moves. Use `no-pictures` to disable capture. Chapters that require screen pixels cannot be tested in this mode. The cursor tests inspect the Windows cursor resource itself.

`Shadow.exe --log` writes down what he found on a computer, what he does, and how evenly he is drawn.

### The sheets

`Assets/Sprites` has 552 sheets with 17,216 pictures of 384 pixels. A sheet has eight columns and is read row by row. There are up to 32 directions, from S through SW, W and N. They show the performances of version 1.5, from 18° above instead of 22°.

Nothing plays them since the Windows app draws him live, too. They are kept as pictures of him.

`Assets/Shadow.spr` is packed from them and isn't in git. The packages for these scripts are in `Art/Pipeline/requirements.txt`. The last two work in an empty folder outside the project.

```sh
python Art/Pipeline/pack.py store Assets/Sprites Assets/Shadow.spr
python Art/Pipeline/pipeline.py /tmp/shadow-proof --proof --only spin sleep
python Art/Pipeline/pipeline.py /tmp/shadow-sheets --threads 4
```

The last command renders everything anew and takes hours. It can be interrupted and started again. In the newest spin his tail reaches past the edge of a cell, so give the cells more room before rendering it.
