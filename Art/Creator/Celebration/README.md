# New Year outfits for Shadow

Dress any pet in **Customize → Outfit → Presets**. Choose **New Year** or **Gala** and pick a look. Try swapping the Confetti cape in **Night sky** for the Firework pack under **Back**. Pick a color under the picture, spin the pet to check the fit, then save your changes. Both collections stay available year round.

## Make a separate pet

All 19 files start with **Shadow**, one of the included cats. Use Shadow **0.7.1** or later on both computers.

1. Extract the ZIP. On Mac choose **File → Import Pet**. On Windows press **Ctrl+O**.
2. Open one of the files below, give the new companion a name and choose **Create**. Each file describes a whole pet, even when it shows just one item.
3. Choose **Customize → Outfit** to edit the new pet. Export a fresh `.shadowpet` copy to share it.

## Twelve looks

| New Year | Gala |
| --- | --- |
| [Confetti](New%20Year/Confetti.shadowpet) · Party hat and a present | [Ball drop](Gala/Ball%20drop.shadowpet) · Gold crown and 2027 glasses |
| [Encore](New%20Year/Encore.shadowpet) · Propeller cap and stereo | [Finale](Gala/Finale.shadowpet) · Sparklers, clock and teal rocket |
| [First light](New%20Year/First%20light.shadowpet) · Ribbon and bouquet | [Last chime](Gala/Last%20chime.shadowpet) · Pocket watch and golden tux |
| [Jubilee](New%20Year/Jubilee.shadowpet) · Crown and wings | [Liftoff](Gala/Liftoff.shadowpet) · Turquoise frames and a firework pack |
| [Midnight](New%20Year/Midnight.shadowpet) · Top hat and monocle | [Night sky](Gala/Night%20sky.shadowpet) · Sparkler band and confetti cape |
| [Skyrocket](New%20Year/Skyrocket.shadowpet) · Planet hat and jetpack | [Rose gold](Gala/Rose%20gold.shadowpet) · Pink crown and matching jacket |

## Seven individual items

On the Hats, Glasses, Clothes and Back shelves, the sparkle button takes you to the newest items. For the clock, choose **Neck → Midnight**. Rotate the pet to see the clock face. The **Midnight** look in the New Year collection is a separate outfit.

| Try one item | Where to find it in Outfit | Field in the recipe |
| --- | --- | --- |
| [2027 glasses](Pieces/2027%20glasses.shadowpet) | Glasses → 2027 | `spectacles` = `"2027"` |
| [Fireworks crown](Pieces/Fireworks%20crown.shadowpet) | Hats → Fireworks crown | `hat` = `"Fireworks crown"` |
| [Sparkler headband](Pieces/Sparkler%20headband.shadowpet) | Hats → Sparkler band | `hat` = `"Sparkler band"` |
| [Midnight clock](Pieces/Midnight%20clock.shadowpet) | Neck → Midnight | `finish.wear` = `1`, `finish.charm` = `5` |
| [Golden tuxedo](Pieces/Golden%20tuxedo.shadowpet) | Clothes → Golden tux | `clothes` = `"Golden tux"` |
| [Confetti cape](Pieces/Confetti%20cape.shadowpet) | Back → Confetti cape | `pack` = `"Confetti cape"` |
| [Firework rocket](Pieces/Firework%20rocket.shadowpet) | Back → Firework | `pack` = `"Firework"` |

For hand edits, work on a copy. The clothing fields live inside `finish.additions`. The clock uses the two numeric fields directly inside `finish`. Keep `"2027"` in quotes. These examples use version 1 of the file format. Keep the original version and other fields when adding a piece to a more detailed design.
