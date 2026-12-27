# Shadow

A little black cat with gold eyes who follows your pointer across the desktop. Shadow bats at clicks, hangs on when you drag a window and curls up when you take a break. Switch pets any time.

**[Mac 3.7](https://github.com/DaSilverFire/Shadow/releases/download/v3.7/Shadow-3.7-macOS-universal.dmg)** · **[Windows 3.6.1](https://github.com/DaSilverFire/Shadow/releases/download/v3.7/Shadow-3.6.1-Windows-x64.zip)** · [Watch the new animals](Art/Preview/NewPets.mp4) · [Costumes in motion](Art/Preview/Memes37.mp4)

[![Five dogs, four foxes and four rabbits in Shadow for Mac](Art/Preview/NewPets.png)](Art/Preview/NewPets.mp4)

## Install

| Computer | Download | First launch |
| --- | --- | --- |
| macOS 14 or later, Apple silicon or Intel | **[Mac 3.7 · DMG](https://github.com/DaSilverFire/Shadow/releases/download/v3.7/Shadow-3.7-macOS-universal.dmg)** | Quit any older copy. Open the disk image, drag Shadow into Applications, eject the image and open Shadow. |
| Windows 10 or 11, x64 | **[Windows 3.6.1 · ZIP](https://github.com/DaSilverFire/Shadow/releases/download/v3.7/Shadow-3.6.1-Windows-x64.zip)** | Quit an older copy from the tray. Extract the entire folder and open `Shadow.exe`. Keep the files together. |

The Mac app is signed with Developer ID and notarized by Apple. The Windows preview is unsigned. If Windows blocks it, leave your security settings in place. [SHA-256 checksums](https://github.com/DaSilverFire/Shadow/releases/download/v3.7/SHA256SUMS.txt) · [Release notes](https://github.com/DaSilverFire/Shadow/releases/tag/v3.7)

## Meet your pet

- **On your desktop**, make a slow curve and then a fast straight sweep. Shake the pointer back and forth to see a tumble. Click to make a paw reach out or scroll to roll. The little dot marks where you click. The overlay is click-through.
- **Pets** lets you stroke your companion, tap a nose, give a high five or choose the **+** at the end of a row to create your own pet. The cat and dog creators have 16 more [Looks](Art/Preview/CreatorLooks.png).
- **Customize → Memes** lets you try on a costume. **My colors** keeps your coat and eyes. Save it and double-click the pet in Pets to play its trick. **Take off** brings back your earlier outfit.
- **Play** gives you a room to toss a ball or offer a treat. **Settings** controls size, pace, rest time and the cursor dot. Sound starts muted.
- Close the window to keep your pet around. **Pause** restores your usual pointer. Right-click the pet icon in the menu bar or tray and choose **Quit** to exit.

## Which pets are in each edition?

| | Mac 3.7 | Windows 3.6.1 |
| --- | --- | --- |
| Cats | 11 | 11 |
| Dogs | 11 | 6 |
| Foxes and rabbits | 4 of each | — |
| Extra creator Looks | 16 | 16 |
| Wearable reactions | 20 | 8 |

**Mac** adds Yuzu the Shiba Inu, Fifi the poodle, Bean the pug, Ranger the German shepherd and Dash the Dalmatian. Look for the fox's cheek nuzzle and the rabbit's binky. Try **Snow Dive** with Cinder or **Carrot Tax** with Button. [Meet the four families](Art/README.md) · [Cat expressions](Art/Preview/CatFaces.mp4) · [A dog turning](Art/Preview/Mouths.mp4)

**Windows** has the [original 17 pets](Art/Preview/AllPets.png), [eight costume reactions](Art/Preview/Memes.mp4) and improved behaviour when a game or another app takes over the cursor. Your pet can wait on the nearest spare monitor. [Windows guide](Windows/Readme.txt) · [Matching Windows source](https://github.com/DaSilverFire/Shadow/tree/windows-3.6.1)

## Updates and privacy

Install Mac 3.7 manually once if you have an older version. After that, use **Check for Updates…** in the menu bar or [Settings → Updates](Art/Preview/Updates.png). Daily checks are opt-in. You choose when to install and restart. The Mac updater looks for a signed Mac release independently of the Windows version.

The pets run locally without an account. Update checks contact GitHub for the release list. [How the updater works](Art/Pipeline/Updates/README.md). The typing response uses activity counts. On Mac, if Accessibility access is already available, Shadow can use the focused field's position and size to step out of the way. The app does not record typed text.

## Source and artwork

The desktop apps draw animated 3D pets from skinned models. The [C++ core](Sources/ShadowCore) handles movement. The [Mac app](Sources/ShadowMac) uses Swift, AppKit and Metal. The [Windows app](Windows) uses Win32 and Direct3D.

[Build guide](Docs/Build.md) · [Tests](Tests) · [Editable Blender models](Art/Blender) · [Export the pets and costumes](Art/Pipeline/Animals/README.md) · [Runtime files](Assets/Cats) · [Motion guide](Docs/Motion.md)

Shadow has original art, animation and code. [Cat Cursor](https://cat-cursor-xi.vercel.app/) by @bitan_builds inspired the pointer interaction. [Credits](CREDITS.md) · [Notices](LICENSE.md)
