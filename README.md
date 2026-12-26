# Shadow

A little black cat with gold eyes who follows your pointer across the desktop. Shadow bats at clicks, holds on when you drag a window and curls up when you take a break. Pick from 11 cats and 6 dogs, or make one your own.

**[Get the desktop apps](https://github.com/DaSilverFire/Shadow/releases/latest)** · [Watch the pets in motion](Art/Preview/Greetings.mp4) · [Customize a pet](Art/README.md#play-on-the-mac) · [Build from source](Docs/Build.md)

![Shadow and friends, eleven cats and six dogs](Art/Preview/AllPets.png)

## Download

| Computer | Download | First launch |
| --- | --- | --- |
| macOS 14 or newer, Apple silicon or Intel | **[Mac 3.4 · DMG](https://github.com/DaSilverFire/Shadow/releases/download/v3.4/Shadow-3.4-macOS-universal.dmg)** | Open the image, drag Shadow to Applications, eject the image and open Shadow. |
| Windows 10 or 11, x64 | **[Windows 3.2 · ZIP](https://github.com/DaSilverFire/Shadow/releases/download/v3.4/Shadow-3.2-Windows-x64.zip)** | Extract the entire folder and open `Shadow.exe`. Keep the files together. |

The Windows preview is unsigned. If Windows blocks it, leave your security settings in place. [SHA-256 checksums](https://github.com/DaSilverFire/Shadow/releases/download/v3.4/SHA256SUMS.txt) are available for both downloads. The automatically generated source archives are for development.

Close the window and Shadow stays in the menu bar or system tray. **Pause** restores your usual pointer. Right-click the pet icon and choose **Quit** to exit.

## Meet your pet

- **Pets** lets you stroke your pet, pick a name, change eye colours or try on a hat. Cats lean into a scratch and purr. Dogs wag and pant.
- **Play** gives you a room for games. Toss the ball and see who swats it and who brings it back.
- **On the desktop**, try a slow curve, a straight sprint and a quick back-and-forth shake. Scroll to roll. The little dot marks the click point. The desktop overlay is click-through.
- **Settings** controls size, pace, sensitivity, rest time and the colours of the pointer. Sound starts muted.

## New on Mac

[![Sleeping cats and dogs dream about their favourite toys and treats](Art/Preview/Dreams.png)](Art/Preview/Dreams.mp4)

Leave your pet to curl up with **Settings → Little tricks** on. Every now and then the Zs give way to a dream. Watch the fish swim and the butterfly flap its wings. A particularly tasty dream might even bring out a little drool. [Watch all seven dreams](Art/Preview/Dreams.mp4) · [Explore the Blender miniatures](Art/README.md#sleep-and-dreams-on-mac)

[![Shadow holds up a paw for a high five in Pets](Art/Preview/HighFive.png)](Art/Preview/Greetings.mp4)

**Settings → Cursor dot → Text cursor → My dot** keeps your colours over text. The dot gets smaller while you select, hides as you type with Typing enabled, and returns when you move the mouse. [Try the sample field](Art/Preview/TypingDot.png).

**Settings → Edges** lets a pet slip away, peek out or reach back for your pointer. Sometimes the pet [sprints up the screen](Art/Preview/Zoomies.mp4), getting faster and faster before a skid, flop or bounce. You decide how often, how long and whether to allow it on a spare display.

**Settings → Crosshair** turns your pet into a [stationary pointer](Art/Preview/GameCrosshair.png) in a foreground game. It starts off. Pick its position, size and opacity. While the crosshair is showing, pet events and sounds stop across displays.

In **Pets**, tap a paw, tap the tail or double-click for a greeting. The plus circle works for both cats and dogs. [Customize → Details](Art/Preview/Details.png) adds eye glints, painted tails and a favourite reaction.

## How it works

Shadow runs locally. It needs no account, server or internet connection. The typing response uses activity counts without reading individual keys. The Mac app can use a focused field's position and size if Accessibility access is already available. It does not request access to read field contents.

The two apps draw an animated 3D pet from the same skinned models. The shared C++ engine handles motion. Swift, AppKit and Metal power the Mac app. Win32 and Direct3D power the Windows app.

| Folder | Contents |
| --- | --- |
| [Sources/ShadowCore](Sources/ShadowCore) | Motion, reactions and skeletal animation |
| [Sources/ShadowMac](Sources/ShadowMac) | Mac overlay, pointer, renderer and settings |
| [Windows](Windows) | Windows app and build files |
| [Assets/Cats](Assets/Cats) | All 17 live pets, including the dogs |
| [Art](Art/README.md) | Editable Blender files, texture sources, animation recipes, previews and checks |
| [Tests](Tests) | Engine and platform tests |

Follow the [build guide](Docs/Build.md) or read [how the animals move](Docs/Motion.md). The [windows-3.2 tag](https://github.com/DaSilverFire/Shadow/tree/windows-3.2) contains the sources for the Windows download.

Shadow has original art, animation and code. [Cat Cursor](https://cat-cursor-xi.vercel.app/) by @bitan_builds inspired the pointer interaction. [Credits](CREDITS.md) · [Notices](LICENSE.md)
