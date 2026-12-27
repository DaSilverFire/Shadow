# Building Shadow, and making another cat

Run everything from the folder with `Package.swift`. For ready-to-run builds, see [Releases](https://github.com/DaSilverFire/Shadow/releases/latest). The Mac download uses 3.7, build 30. For the Windows 3.6.1 source use the [windows-3.6.1 tag](https://github.com/DaSilverFire/Shadow/tree/windows-3.6.1).

## The Mac app

For the signed distribution with in-app installation, follow [Mac updates](../Art/Pipeline/Updates/README.md). The development build below includes manual version checks. Your own distribution should use your own identifier, repository, signing identity and update key.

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

## Tests

```sh
./script/test_core.sh                  # behaviour, a few seconds. Add names to run only some groups
swift test                             # the Mac side. Needs Xcode, not only its command line tools
./script/test_pointer.sh               # hiding and returning the arrow, on this Mac. Quit Shadow first
./Art/Checks/check.sh                  # live animation checks for all 30 pets
./Art/Checks/check-mac.sh              # native input, pointer, renderer and profile fixtures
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

**Mac 3.7** includes 13 additional models. Their editable scenes live in [Art/Blender/Animals](../Art/Blender/Animals). Follow the [family export guide](../Art/Pipeline/Animals/README.md) for their geometry, motion and packed runtime files. The older recipes below cover the original 17 pets.

`Assets/Cats/Shadow.cat` holds everything that is particular to Shadow, and there is one such file for each of the others. The app comes with every cat in that folder, and offers them in its settings and its menu. `Shadow.png` next to it is his face for the menu.

- **Shape, bones and colours** are in `Art/Blender/Shadow.blend`, and in a Blender file for each other cat.
- **The other cats** are made out of Shadow by `Art/Pipeline/cats.py`, with one short function for each: his shape, his markings, his eyes and the light on him.
- **Performances** start from shared recipes. The [animation guide](../Art/README.md) explains how the cat and dog takes differ. Repack each model after editing a recipe. The current Mac adapter also uses runtime skeletal overlays for greetings, edge play and sprints.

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

**Mac.** With a membership in Apple's developer program, this signs the finished app, has Apple check it and makes the disk image. Then it opens anywhere without a warning. The Mac App Store isn't an option, as he uses functions of the system that Apple doesn't allow there.

```sh
./script/notarize.sh dist/Shadow.app ~/Desktop/signed
```

The notarization command sends the compiled app to Apple. Signing credentials stay outside the repository.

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

Build the Windows 3.6.1 release from the [matching tag](https://github.com/DaSilverFire/Shadow/tree/windows-3.6.1). Its picker and rendering code target 17 base pets. Mac 3.7 adds new species to the shared engine.

The app is made on a Mac with MinGW-w64, and is a single file with all the pets in it. `script/pack.py` makes less than a third of them on the way, in a form that needs nothing but the engine to open it. `script/pack.py check` unpacks every one and compares him with `Assets/Cats`, for both apps.

```sh
brew install mingw-w64 && brew install --cask wine-stable    # Wine only to try it
./script/windows.sh                    # dist/Shadow for Windows, after running the engine tests as a Windows program
./script/windows_art.sh                # his icons, signs and toys, only after they have changed
make -C Windows OUT=/tmp/few PETS=/a/folder    # with only the pets in that folder, for a small one to try
```

What is in `Windows/App`:

| File | |
| --- | --- |
| `Main` | One copy of the program, his head next to the clock, and its menu |
| `Front` | The app's window and the panel next to the clock |
| `Pages`, `Customize`, `Look` | The three pages and the one where he gets a name, colours, an outfit and a pace of his own, with the measurements and colours of the Mac's |
| `Ui` | What they are made of: buttons, sliders, fields, words and icons, drawn with Direct2D |
| `Pets`, `Finish`, `Prefs` | Who there is, how he is dressed, and what is kept of it in the registry |
| `Racks`, `Gear`, `Cloth` | What there is to put on. `script/wardrobe.py` makes these three from the Mac's sources, see below |
| `Show`, `Toys` | Him on the pages with a hand on him, and his room with what is in it |
| `Voice`, `Foley` | What he says, and what he can be heard doing |
| `Desktop` | The one on the desktop, on a thread of his own. The same rules as `Desktop.swift` |
| `Studio`, `Marks`, `Stage` | Drawing him with Direct3D 11, the rings, keyboard and bubble with Direct2D, and the window he is in |
| `Pointer` | The dot instead of every pointer of Windows, and the second process that brings them back |
| `Senses` | Mouse, number of keys and fingers on a touchpad, by Raw Input |
| `Writing` | Where the box is that somebody writes in, so that he can walk out of it. The rules of `TypingSpace.swift` |
| `World` | Displays, games, menus, music, volume and battery |

**What there is to wear is drawn once, for the Mac.** `script/wardrobe.py` reads `CatRenderer.swift`, `PetWardrobe.swift`, `PetGear.swift` and `PetChristmas.swift` and makes C++ and HLSL of the names, the colours, the shapes and the cloth. `script/windows.sh` calls it first. So a new hat on the Mac is there on Windows with the next build, with nothing to do but look at it. The script understands no more of Swift than those files make use of, and stops with a word about it when something is new to it. `script/wardrobe.py check` says whether the three files are up to date.

There are several ways to try it, all in `Tests/Windows`:

```sh
make -C Windows OUT=/tmp/shadow-windows tools
Draw.exe Shadow.cat out.png 8 220 walk:0-1 spin@30:0-1    # moments of any performance
Pages.exe folder 1.5 window:cats:Mochi:dark panel:play:Mango:light:help     # any page, off screen
Draw.exe Shadow.cat out.png 1 300 set=santa hat=crown idle@-45:0.1-0.1        # with something on
Pages.exe folder 1.5 window:cats:Koda:light:coat=8c533e:wear=2:hats          # dressed, on the page for it. More words are in the file
Pages.exe folder 1.5 window:play:Biscuit:light:down=655,321:glide=400,190,.2:up=400,190:then=5    # with a pretend hand: he fetches
Rehearse.exe folder                                       # the whole desktop part with a pretend hand, nothing on screen
Hum.exe                                                   # does he hear music, and only that? With a tone nobody hears
Hum.exe noises                                            # and does Windows hear what he does?
Closes.exe                                                # does he notice when a window is closed, and only then?
Drive.exe "run:Shadow.exe --log" wait:3000 windows cover:500 quit    # the real program, from the outside
Shadow.exe --balloon                                                 # asks the one that is running for his rarest trick
```

In Wine on a Mac, Direct3D 11 needs the DLLs of [DXVK for macOS](https://github.com/Gcenx/DXVK-macOS) next to the program, and Microsoft's own `d3dcompiler_47.dll`. Neither goes into the package, as every Windows has them. Wine only pretends to change the pointer, plays nothing, has no touchpad and doesn't keep the Start menu above others.

#### On a real PC

So every change should be tried on a real one as well. Wine never showed the worst mistake so far. The tools need nothing but themselves, `Shadow.cat` and the two scripts:

```powershell
powershell -ExecutionPolicy Bypass -File quiet.ps1 <folder with the tools> <folder for the results>    # shows nothing, 45 seconds
powershell -ExecutionPolicy Bypass -File trial.ps1 <tools> <results> <Shadow.exe> "rest:60 window panel run"
```

The program has 58 MB of pets in it that seldom change. `delta.py <old> <new> <patch.gz>` finds what is different, half a megabyte, and `patch.ps1 <old> <patch.gz> <new>` puts the new one together on the PC.

`quiet.ps1` runs the engine tests, the rehearsal, some pages and `Hum`. `Trial.exe` uses the real program with a mouse and a keyboard of its own: the window and its buttons, the panel, running on every display, clicks, dragging, menus and his own one, writing in a box he stands on and in one for a password, a name, a coat and a bandana by hand, a stroke and a pat, a Christmas set with another hat, a cat that is made and removed again, a dot in other colours, a game of fetch, the balloon, every pet as the pointer, a pretend game, the Start menu, how much he costs, and whether the arrow comes back however he ends. It waits until nobody has touched the PC for a while, covers everything with a cloth, and stops as soon as a real mouse moves. Pictures are only taken where nothing of anybody else can be seen, and his settings are put back afterwards.

`Shadow.exe --log` writes down what he found on a computer, what he does, and how evenly he is drawn.

### Optional sprite rendering

Both native apps draw the live rig. You can generate sheets for animation research from the scripts in `Art/Pipeline`. Pre-rendered version 1.5 sheets and the generated `Assets/Shadow.spr` archive are omitted from the public source. The proof and full renders require Blender and the packages in `Art/Pipeline/requirements.txt`.

```
python3 Art/Pipeline/pipeline.py /tmp/shadow-proof --proof --only spin sleep
python3 Art/Pipeline/pipeline.py /tmp/shadow-sheets --threads 4
```

Keep full renders outside the project unless you plan to run the legacy sheet tests. The live apps only need `Assets/Cats`.
