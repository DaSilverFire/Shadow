# Shadow

Shadow is a little black cat with gold eyes who follows your pointer across desktop apps. Each click gets a paw. Scroll for a roll, toss a toy, or let your pet curl up and dream.

**[Download for Mac](https://github.com/DaSilverFire/Shadow/releases/download/v3.8.4/Shadow-3.8.4-macOS-universal.dmg)** · **[Download for Windows](https://github.com/DaSilverFire/Shadow/releases/download/v3.8.4/Shadow-3.8.4-Windows-x64.zip)** · [Watch the 78-second Mac tour](https://github.com/DaSilverFire/Shadow/releases/download/v3.8.4/Shadow-Tour.mp4) · [Release notes](https://github.com/DaSilverFire/Shadow/releases/tag/v3.8.4)

[![Shadow in the sunroom with a ball of yarn and a shelf of eight toys](Art/Preview/Play.png)](Art/Preview/Shadow.mp4)

## Get started

| App | First launch |
| --- | --- |
| [Mac 3.8.4 · build 39](https://github.com/DaSilverFire/Shadow/releases/download/v3.8.4/Shadow-3.8.4-macOS-universal.dmg) | On macOS 14 or later, quit any older copy, open the disk image, drag Shadow to Applications, eject the image and open Shadow. Works on Apple silicon and Intel. |
| [Windows 3.8.4 · build 38](https://github.com/DaSilverFire/Shadow/releases/download/v3.8.4/Shadow-3.8.4-Windows-x64.zip) | On 64-bit Windows 10 or 11, quit the old copy from the tray. Extract the whole ZIP and open `Shadow.exe`. Keep its support files together. |

The Mac app is signed and notarized. The Windows preview is unsigned. If Windows blocks it, leave your security settings in place. [Check the download hashes](https://github.com/DaSilverFire/Shadow/releases/download/v3.8.4/SHA256SUMS.txt).

Click the menu-bar or tray icon to open Shadow. Right-click it for quick settings, pause and quit. The small dot marks the click point. You can also keep your usual pointer. Quitting restores the system cursor.

## Pick a companion

Both apps include **44 pets** across six families. Stroke a cat for a purr, watch a dog bow and wag, or try a fox’s cheek nuzzle, a rabbit’s nose bump, a red panda’s hug and a raccoon’s paw wash. Each family remembers your last choice.

[![Foxes, rabbits, red pandas and raccoons](Art/Preview/Woodland.png)](Art/README.md)

Use **Customize** to change a coat, eyes, ears, tail, outfits or movement. Press **+** to make a separate pet. Import a model from a GLB or OBJ file, choose a family in **Moves like**, then export a `.shadowpet` to share. The [Creator kit](https://github.com/DaSilverFire/Shadow/releases/download/v3.8.4/Shadow-Creator-Kit-3.8.zip) includes examples. Try [Fig](Art/Creator/Fig.shadowpet), a rabbit with fox movement, or [Acorn](Art/Creator/Acorn.shadowpet), a chipmunk with red panda movement. [Creator guide](Art/Creator/README.md) · [Instructions for AI agents](Art/Creator/AGENTS.md).

## Play and spare screens

Choose the [sunroom](Art/Preview/Play.png), [orchard](Art/Preview/Orchard.png) or [seaside](Art/Preview/Games.png). Click or drag a toy off the shelf, try Bubble Pop, Target Toss or Peekaboo, or turn on Solo play. The [menu panel](Art/Preview/PlayPanel.png) has the same activities.

In **Settings → Games & Apps**, Free Roam can move your pet to an available display while a game, full-screen app or custom cursor has the pointer. The pet explores, plays with all eight toys, hops onto exposed window edges or [slips behind the wallpaper](Art/Preview/Wallpaper.png). With one display it waits offscreen. [Try it in the preview](Art/Preview/FreeRoam.png).

Choose [Follow apps](Art/Preview/FollowApps.png) to follow the cursor only in selected apps. A separate crosshair option stays fixed and silent. Recognized full-screen video stays clear until Shadow can confirm a pause or the window leaves full screen. Some browsers and players cannot report a pause, so a full-screen browser can stay clear even on an ordinary page.

## Cursor styles

Open **Settings → Cursor dot** to choose three colors and change the size of the dot, text cursor and [resize arrows](Art/Preview/Arrows.png). Try dragging the practice divider. A window move shows four directions. Mac waits until the window starts moving. [Zoom, grab, copy and other symbols](Art/Preview/PointerSymbols.png) take their colors from the dot. App-drawn tools can look different. See the [Windows guide](Windows/Readme.txt).

## Privacy and updates

This is the last 3.8 series before the switch to 0.4.0. Install the Play release so the updater can recognize the new numbering.

Your designs and settings stay on your computer. No account or server is needed to use Shadow. Sound and automatic update checks start off. **Settings → Updates** checks the signed release information on GitHub. You can also opt into daily checks.

Shadow uses pointer signals and window geometry for movement. It never saves keystrokes. The Mac video check uses process identity, optional playback state and display wake requests. It does not read page titles, watch the video, sample sound or record the desktop.

## Build and artwork

The native apps draw live skinned 3D pets using the [shared C++ motion engine](Sources/ShadowCore). The [Mac app](Sources/ShadowMac) uses SwiftUI, AppKit and Metal. The [Windows app](Windows) uses Direct3D, Direct2D and DirectWrite.

[Build and test](Docs/Build.md) · [Editable Blender models](Art/Blender) · [Art and motion](Art/README.md) · [Mac tour source](Art/Pipeline/Tour/README.md) · [Credits](CREDITS.md) · [License and notices](LICENSE.md)

[Cat Cursor](https://cat-cursor-xi.vercel.app/) by @bitan_builds inspired the pointer interaction. Shadow has its own code, models, art and animations.
