# Shadow 0.4.4 · At home

The pet lives in one little house. Pets is the window seat. Play opens the floor for toys. The creator is a fitting room, the library is a family album, and Settings is a desk. Keep the character in front of the illustration, with quiet space behind names and controls.

[Pets](../Preview/Pets044.png) · [Menu](../Preview/Menu044.png) · [Wardrobe](../Preview/Wardrobe044.png) · [Library](../Preview/Library044.png) · [Play](../Preview/Play044.png) · [Settings](../Preview/Settings044.png)

These are native Mac view captures at double resolution. The gallery uses the actual character renderer at a fixed pose. The app and live window checks drive the animated view. Some captures use all 90 pets to check a full collection. The base app still ships with six cats and six dogs.

## Interaction

- Pets keeps the current pet visible and pettable, even with a long name. Switching families and selecting a new pet are separate from installing one. Pause, customize, import, switch and create stay within reach.
- The same three destinations work in the window and the menu panel. The panel keeps Pause and Quit in reach. The editor opens in the resizable window.
- In the creator, group appearance, wardrobe and motion beside the browser. Rename by the portrait. Let someone compare bodies, preview a whole set, then replace one piece. Special reactions still require a complete set. Cancel abandons a draft. Imported models retain fitting and animation tools.
- The library preserves a batch across searches, family filters and review. Get, retry, cancel and remove have different consequences. Retain all protection for active pets, favorites and saved designs.
- Settings groups movement, pointer behavior, reactions and app exceptions. A sample pet stays visible at the chosen size. Cursor and crosshair editors, Free Roam, updates and effects volume remain reachable.
- Play leaves the action area clear. Keep toys, running games, score, reset, audio and help accessible to mouse and keyboard. Changing rooms or lights should never move a toy or reset a game.

## Visual and technical checks

Use system rounded type, a warm day palette and a plum night palette, with the pet's own accent and explicit marks for selection. Keep controls readable without relying on color. Use static, scalable scenery behind the live Metal views. No new desktop animation loop, new permissions or change to pointer handling.

Exercise both appearances at 762 × 500, 862 × 541 and larger window sizes, plus the 380-point menu panel. Check keyboard navigation, Escape, search, multi-select, editing, saving and cancellations in an isolated profile. Compare stills from native views, live pet and toy interactions, the test suites and the clean release build separately. Keep current installations and release feeds in place during development.

## Windows implementation

The Windows UI draws its own controls and caches each room. Compare [Shape](../Preview/WindowsShape044.png), [Outfit](../Preview/WindowsWardrobe044.png) and the [library](../Preview/WindowsLibrary044.png) with the Mac views above.

| Surface | Shared behavior and references |
| --- | --- |
| Pets | Show the pet on a stitched rug with an arched window and a quiet area for controls. The default action is Customize while active and Resume while paused. Preserve petting and double-click reactions. Center the stage in tall windows. |
| Play | Changing the scene changes the view outside in Pets and the editor. The backdrop light switch stays local to Play. Keep the active play surface alive through Toys, Games, scoring and return. |
| Library | Tint portraits by family. Keep Select, the selection count, search, family filter and multi-pet review reachable. Distinguish the Beagle body from the Beagle coat. |
| Creator | Use one permanent section list beside the browser. Outfits include Pieces. Sets applies a complete look. The heading edits the name. Return accepts the field, Escape restores its old value. A second Escape cancels the draft. |
| Shape | Use the chosen body without clothing to show Face, Ears, Tail and Marks. Center close-ups on the head with a fixed camera distance across each row. |
| Settings | Keep Motion visible beside Cursor, Reactions and Apps in the main window. Make Motion a fourth choice in the compact layout. Open Free Roam, Follow apps and Game list directly. Escape and Return close a detail editor to its originating section. |
| Updates | Check daily by default, keep an explicit off, and let the user decide whether to download and install. A verified update changes the Settings icon and the Updates label. Keep the manual check and existing signature validation. |

The [Windows updater](../../Windows/App/Updates.cpp) distinguishes a missing **Daily** value or key from a stored zero and from a registry error. The [Mac updater](../../Sources/ShadowMac/Updates.swift) also honors a saved off choice. Both updaters leave installation to the user. The 0.4.4 app version is independent of the unchanged 0.4.3 pet catalog.

The Mac illustration geometry is in **PetRoom.swift** and **PlayScenery.swift**. Both use static SwiftUI canvases. Windows draws the corresponding scenes in [Home.cpp](../../Windows/App/Home.cpp). **Pages.swift** holds character placement, **StudioSections.swift** holds keyboard order, and **ControlRoom.swift** maps the settings actions. Keep the original character render, skeleton, clips and pointer anchor.

## Trying the Mac interface locally

Run from the project root on a Mac with Xcode selected. Pass a starter app and an unused disk image path. Use a disk image in synced folders because Finder can attach metadata to a loose app bundle. The native preview uses an independent preference domain, a separate model directory and a house icon in the menu bar. It does not launch the desktop cursor or the installation service. Closing the window quits the preview.

```sh
python3 -B Art/Checks/room_preview.py "$HOME/Applications/Shadow.app" "$HOME/Desktop/Shadow Room Preview.dmg"
```

The builder checks its ad hoc signature, then sends events to its own invisible window with a disposable profile. It exercises Pause, Resume, a dog, the creator, the size slider, room lighting, a game and the return to Play. The final check verifies that hidden views stop submitting new Metal draws. This is a machine-local development build.

For the normal product use the existing packaging and update pipeline. The public release and installed copies keep their current version until a separate release decision.
