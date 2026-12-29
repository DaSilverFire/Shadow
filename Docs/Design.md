# Design

## The reference

The pointer response was informed by the [Play](https://cat-cursor-xi.vercel.app/#play) and [Sprite sheet](https://cat-cursor-xi.vercel.app/#sheet) views from Cat Cursor by @bitan_builds. Shadow uses its own art and code.

Two details matter for a desktop pointer.

- **The dot** marks the click point. On Mac, My dot uses a smaller radius over text. As a selection leaves the field, the point stays small until mouse-up. A change in the aggregate typing count hides the mark until the mouse moves or a button is pressed.
- **The desktop.** The reference lives in a page. Shadow has to share the pointer with every other app, the Dock, menus, games and full screen.

## The cat

A little night explorer. A round head, two tall ears, a thin tail with a mind of its own, and two simple gold rings for eyes. No nose, no whiskers, and a mouth only when he uses it. The simple face keeps the eyes readable at small sizes.

He is nearly black, so a pale line runs around him. It keeps him clear of dark pages, and hardly shows on light ones. Gold is for his eyes and for whatever he means by something: stars, hearts, the dot, and the selected things in the window.

Small movements start in the ears, the eyes or the tail. Big ones wind up, land and recover.

## How it fits together

| Part | Job |
| --- | --- |
| `Assets/Cats/*.cat` | One pet: his shape, bones, colours, performances and purr, and whether he is a dog. Everything that is particular to him is in there. In both apps they are packed, see [Build.md](Build.md). |
| `Sources/ShadowCore` | Portable C++17 without any system calls. Decides, moves and poses him. `include/ShadowCore.h` is all that an adapter sees. |
| `CatRenderer`, `CatView` | Draw a posed cat with Metal: one skinned shape coloured by the angle of its surface, then the shade under him and the line around him. |
| `Reel` | Draws one round of what he does over and over, asleep or to music, and lets the window server play it. |
| `Stage` | The marks on the floor, then the cat, the dot, and what he says, as a single picture. `CompanionPanel` is the window for it. |
| `Desktop` | One step for each refresh: reads the mouse, asks the engine, shows the result, and looks after the arrow. |
| `CursorLease` | Hides the arrow and gives it back. The rules it goes by were found by measuring, and are listed in the file. |
| `Loft` | Gets him above the window for an administrator's password, for as long as it is open. |
| `Overview` | Hears from the window server that Mission Control is about to open or close, in time to stay the pointer. |
| `Surroundings`, `MenuWatch` | What the pointer is on: the Dock, a menu, or something that has to cover him. |
| `WorldWatch`, `Keyboard` | How many keys were pressed, whether a player sends sound out, and how the battery is. And the keyboard he types on. |
| `TouchPad` | Where the fingers are on the trackpad. macOS tells an app in the background nothing about gestures, so this asks the pad itself. |
| `Manners`, `CursorPicture` | When another app wants the pointer for itself, and where he goes then. |
| `Playground`, `PlayProps`, `Yarn`, `Toys` | The Play room, with a cat of its own. While a menu covers it, the desktop cat carries on as him. |
| `Look` | Bright Eyes: every colour of the app follows from the cat's eyes and from day or night. And the buttons, sliders and switches made for it. |
| `Pages` | The three pages, arranged for the window and for the panel. `PlayField` and `ControlRoom` are two of them. |
| `Petting` | Where a hand touches him on the first page. It goes by his bones, so it stays right while he moves. `sc_pet` tells the engine. |
| `PetStudio`, `PetColors`, `PetProfile` | Customize: a name, features, colours, an outfit and a personality for each pet, as a draft until Done. A cat that somebody has made is such a profile as well, with the name of the pet whose body he has. |
| `WardrobeShelf`, `PetWardrobe`, `PetGear`, `PetChristmas` | What there is to put on, and the whole sets. Clothes and markings are drawn onto his coat by the shader. Hats, glasses, bows and packs are small shapes that sit on one of his bones, cut to the height of his head, his eyes or his back. |
| `TypingSpace` | Whether he is in the way of somebody who writes, and where to wait until the mouse is used again. |
| `GameRhythm` | An optional, per-game beat response. Processes the selected game locally, or uses the tempo you tap. |
| `AnimationSounds` | What he can be heard doing. It follows what he really touches and how far he has got, so a fall that is broken off is never heard to land. |
| `PetAudio`, `PuppyVoice` | The cat’s original meow, the purr loop and recorded calls with synthesized fallbacks. |
| `AppWindow`, `MenuPanel`, `MenuBar` | Where the pages are shown: a window, or a panel under the cat in the menu bar. |

### Windows on the screen

There is one see-through window for each display he is on, as large as the display, above menus and the Dock. It never moves. Only the picture in it does, in the same moment as the dot and the marks. Clicks go through it. A mark on the window tells the screenshot tool to step over it when it picks a window.

While he is the pointer that window is on the level of the arrow itself, above menus and the Dock, and above prompts for a permission or Touch ID. Only two things are different:

- **The window for an administrator's password** is drawn above every other window, whatever their level. While it is open he moves to the same floor of the window server (`Loft`), and never higher, so the lock screen still covers him.
- **The screenshot tool** lies over a whole display and brings a pointer of its own. It comes first: the arrow goes back, and he waits beside it. The same goes for anything that turns out to be in front of him after all, so there is always a pointer to be seen.

### Windows, the system

On Windows he has a small window of his own instead, just large enough for him. It moves along, and lets every click through. The dot is the pointer of Windows itself, in every shape it has. Some rules had to be found on a real PC:

- **Windows' own menus** lie in layers above the windows of every program: the Start menu, the search, the quick settings, messages, the overview of all windows. Only the pointer is above those. So there he goes into the picture of the pointer (`Pointer::wear`), dot and all, and gets a new one up to 125 times a second. `isUnderWindows` asks for the layer of whatever lies where he is. He is small there, as on any menu, which also keeps him within the 256 pixels a pointer may have.
- **Whatever comes up over him**, like a menu or a tooltip, is below him again with the next picture.
- **Each display has a rhythm of its own.** He goes by the one he is on, be it 60 or 240 pictures a second.
- **His picture is only as large as he is.** The ring around a click belongs to it, but if he runs away from it, it gets a small window of its own. Otherwise the picture would reach back to it, and take up to 16 ms instead of one.
- **The arrow comes back** however he ends. The process that sees to it is not a child of his in Windows' eyes, so ending him with everything that belongs to him leaves it alone. And should that one be ended first, he notices and brings the arrow back himself. Either way it takes less than a tenth of a second.

### Being light

- He is drawn as often as the display refreshes while he moves, and at rest only as often as a change could be seen.
- Asleep nothing is drawn. The app looks in twice a second.
- Paused, or in a game with only one display, nothing runs at all.
- Watching a game from another display takes 1.5% of one core.

Earlier measurements used a repeated pointer path on a MacBook Pro. These are development measurements for that configuration.

| | 1.5, sprites | 2.1, live |
| --- | ---: | ---: |
| Moving, share of one core | 26.9% | 11.7% |
| Moving, million cycles a second | 480 | 210 |
| Asleep, share of one core | 0.11% | 0.06 to 0.10% |
| Asleep, million cycles a second | 1.9 | 1.0 |
| Size of the app, with one cat | 540 MB | 11 MB |

The share of a core depends on how fast the processor happens to run, so compare cycles.

On a PC with a display of 240 pictures a second he takes 27% of one core while he runs all the time, 6% while he sits and 1.7% asleep. That is four times as many pictures as on a display with 60.

## The performances

| Name | Group | Seconds | Repeats |
| --- | --- | ---: | --- |
| Idle | Everyday | 4.00 | Yes |
| Walk | Everyday | 0.72 | Yes |
| Run | Everyday | 0.44 | Yes |
| Listen | Everyday | 1.58 | No |
| Loading | Reactions | 3.20 | Yes |
| Left paw | Reactions | 0.42 | No |
| Right paw | Reactions | 0.42 | No |
| Both paws | Reactions | 0.52 | No |
| Spin and fall | Reactions | 3.60 | No |
| Trip | Reactions | 3.70 | No |
| Teeter | Reactions | 3.80 | No |
| Coin | Reactions | 3.80 | No |
| Take off | Reactions | 3.90 | No |
| Timber | Reactions | 3.80 | No |
| Purr and turn | Reactions | 2.60 | No |
| Meow | Reactions | 1.10 | No |
| Roll | Reactions | 0.64 | Yes |
| Sit | Rest | 4.00 | Yes |
| Lie down | Rest | 2.10 | No |
| Sleep | Rest | 3.60 | Yes |
| Wake up | Rest | 2.80 | No |
| Stretch | Rest | 2.80 | No |
| Wash a paw | Rest | 2.20 | No |
| Chase his tail | Everyday | 4.60 | No |
| Stalk | Reactions | 0.90 | Yes |
| Pounce | Reactions | 0.62 | No |
| Type along | Reactions | 0.60 | Yes |
| Bob to music | Reactions | 1.16 | Yes |
| Perk up | Reactions | 1.50 | No |
| Puff up | Gestures | 2.20 | No |
| Get tiny | Gestures | 1.90 | No |
| Reach up | Gestures | 2.00 | No |
| Duck | Gestures | 2.50 | No |
| Huddle up | Gestures | 2.10 | No |
| Star jump | Gestures | 2.10 | No |
| Come close | Gestures | 1.70 | No |
| Wonder | Gestures | 2.10 | No |
| Yawn | Rest | 2.40 | No |
| Scratch an ear | Rest | 2.60 | No |
| Make biscuits | Rest | 3.80 | No |
| Dream | Rest | 3.40 | No |
| Belly up | Rest | 9.00 | No |
| Turn over | Rest | 3.80 | No |
| Eat | Play | 0.90 | Yes |
| Lick his lips | Play | 1.20 | No |
| Leap | Play | 0.80 | No |
| Peek out | Play | 4.00 | Yes |
| Wobble | Joins | 0.83 | No |
| Chase yarn | Joins | 0.92 | Yes |
| Sit down | Joins | 0.67 | No |
| Stand up | Joins | 0.45 | No |
| Short step | Joins | 0.87 | Yes |
| Trot | Joins | 0.67 | Yes |
| Canter | Joins | 0.57 | Yes |
| Quick wake | Joins | 0.50 | No |
| Hold on | Joins | 0.80 | Yes |
| Carry the ball | Joins | 0.80 | Yes |
| Curl up | Joins | 0.15 | No |
| Uncurl | Joins | 0.26 | No |

The last group only joins drawings on the rendered sheets, or needs a toy in his paws. The app doesn't list it. The sixteen from *Chase his tail* to *Peek out*, the five falls from *Trip* to *Timber* and the eight for gestures are for the live cat only and have no sheets.

## The app

The visual theme is called Bright Eyes. By day a page has the colour of the cat's eyes, and by night it is nearly black and only the eyes shine. So the app changes its colour with the cat, and there is one strong thing on every page: what is chosen, or the first thing to press.

- **One app in two places.** Opened from the Finder or the Dock it is a window with an icon in the Dock. Close that, and it lives in the menu bar: a click on the cat there drops the same three pages down in a panel. Neither shows a title or a system toolbar. The other mouse button brings up an ordinary menu.
- **The pointer over it is only the dot,** as he is on the page himself, large or in his room. The arrow stays hidden there too, and doesn't flash up when a window opens or closes.
- **Pages** are 862 by 541 points at first, at least 762 by 500, and 380 wide in the panel, never higher than 620.
- **Rounded letters,** three sizes on a page, and words that can be read: every text has a contrast of 4.5 or more on its page, with any cat. Eyes that are too dark for that are lightened for the page.
- **Everything works with the keyboard and with VoiceOver.** The ring around a thing only shows once a key is used.
- **Motion** is short. Colours go over in 0.3 seconds, and with *Reduce motion* at once.
- **Customize works on a draft.** Neither the pet on the desktop nor the settings hear of it before Done.
- The cat over his room is the only one that takes clicks. The desktop cat stays out of it.
