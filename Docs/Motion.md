# How he moves

This is what `Sources/ShadowCore` does, and the numbers it goes by. They are for the standard size of 108 points and stretch with him. Times are for an animation speed of 1×.

The behaviour is modelled on [Cat Cursor](https://cat-cursor-xi.vercel.app/) by @bitan_builds. Shadow was compared with it on 37 recorded mouse paths. Typically he is 0.1 points from where that cat would be and faces the same way. The largest difference, 15 points, lasted for a moment after a click interrupted a roll.

## Away from the pointer

On a spare screen, [FreeRoam.cpp](../Sources/ShadowCore/FreeRoam.cpp) plans the path and [RoamMotion.hpp](../Sources/ShadowCore/RoamMotion.hpp) supplies foot contacts and weight transfer. Walking phase follows distance on the projected floor. The eyes lead a change of direction. A ledge jump has a crouch, flight and landing, and a seated pet can move with a dragged window. If the ledge disappears the pet drops away.

The eight toy sequences have independent timings. Forepaw contact controls the ball, laser, wind-up mouse and the knot of the feather. Three bubbles burst on separate strokes. Treats disappear in bites. A butterfly can rest on the nose and the pet moves between the two box flaps. The ordinary Free Roam tricks are independent of clothing. Equipping every piece of a matching set enables its special greeting.

## The floor

He walks on a floor seen from 22° above, so a step away from you covers less of the screen than a step sideways (sin 22°, or 0.375 of it). The pointer is a thing on that floor. His forepaws belong on it, and his body stands 0.45 of his size behind them.

## Following

- **On a short lead.** Whatever is out of reach he makes up almost at once, with a time constant of 0.026 s. Whatever is within reach he settles with small steps, over 0.06 s.
- **Turning.** He looks where the pointer is heading, further ahead the faster it goes. The turn is a critically damped spring that never goes faster than 17 radians a second. For a half turn he commits to one way round, through the front if he can.
- **Being pushed.** If the pointer comes at him slowly he steps aside rather than walk backwards. If it comes fast he turns about.
- **Sprinting.** If the pointer was still and is suddenly far away he runs there on his own account: 420 points take about 0.38 s. Clicks made on the way wait until he arrives.
- **Coming to rest.** Half a second after the pointer stops he walks round it until he faces you over his right shoulder, or another side if the edge of the screen is in the way.
- **At the edges.** He moves inward just enough to be seen. The pointer and the dot don't.

## Legs

- He walks from 23 points a second, runs from 215 held for a moment, and walks again below 151.
- His legs turn over as fast as the floor goes by. In a hurry he takes longer steps first, then quicker ones, and past that he bounds.
- A paw on the floor stays where it is. Standing, he puts one down again once it is 2.6 points out of place, and 10.4 while he moves. Normally no more than two are up at a time, and not both of a pair. A step takes 0.07 to 0.17 s.
- A paw that is down slides less than 0.1 points between two pictures. There is a test for that.

## Answers

| Cause | Answer |
| --- | --- |
| Click | The paw is down after 0.4 of the strike (0.42 s, or 0.52 s for both). A ring spreads from there for half a second. Up to three clicks wait their turn, and later ones come quicker. |
| Drag | A tap, and once the pointer has gone 4 points with the button down for 0.08 seconds he holds on with both paws until it is let go. It is the same for a window, a file, a slider or the end of a marked text. Only the ball in Play is ever seen in his paws. |
| Wheel | Rolls, faster with the wheel. He gets up when his head is on top, never part way round. |
| Gentle shake | Three or more strokes back and forth, each up to 200 points, under 1,100 points a second. A cat purrs for 2.6 seconds, leans into a cheek rub and kneads with alternating paws. Moving the pointer leaves the cat in place until the breath ends. The dot stays at the click point and the cat catches up afterward. Another stroke can start a new breath with the other shoulder leading. Dogs bow to play. |
| Hard shake | Four strokes within a second that average 55 points or more, at 1,100 points a second or more. He whirls and falls, see below, and is on his feet again in less than 4 s. |
| One long sweep | Counts as a single stroke at any speed, so he runs. |
| Menu | He shrinks to 0.58 of his size with a time constant of 0.07 s, for as long as the pointer is on it. |

While a shake is building up he stays where it is happening instead of running back and forth. That only goes for strokes that can still become one: no longer than 220 points, or no slower than 0.27 s. On longer ways he goes along, however often.

### Falling over

He whirls three to five times round, winding up a little against the turn first. Then one of six things happens (`Art/Pipeline/falls.py`). They are dealt like cards, so all of them come up before any comes again.

| | |
| --- | --- |
| Spin and fall | He lurches one way and the other, and drops on his back with his legs in the air. This is the one of the reference. |
| Trip | His paws cross. Down on his chin, and his bottom stays up for a while before it goes as well. |
| Teeter | He sits down with a bump, sways further every time, hangs there rowing with his paws, and catches himself. |
| Coin | Stiff as a board, he leans out further the slower he turns, round and round his edge until he rattles flat. |
| Take off | His tail turns into a rotor and lifts him 0.84 of a unit, a quarter of his size. It runs down, he looks at you, and lands flat on his belly. |
| Timber | He stops as proud as anything, and slowly tips over without moving a paw. |

The engine adds the streaks, the dust where he lands and the stars. When each of those happens is in the table `falls` in `Companion.cpp`, and has to go with the script. Half a picture is 2.38 units wide. A test makes sure that he stays inside it whichever way he faces.

## Fingers on the trackpad

`SCFingers` is told where the fingers are, about 120 times a second, and says what they mean. `sc_gesture` passes that on to him.

- **Scrolling** is the system's to tell. As soon as it scrolls with two fingers they can't be a pinch any more.
- **A pinch** begins when two fingers are 2 mm further apart or closer together, and moved less than that as a pair. **A twist** begins after about 9°. **A swipe** takes three or more, all of them, for 4.5 mm. A thumb that rests at the edge spoils it, and that is on purpose. **Gathering** takes four or more.
- **A tap** is over in a quarter of a second, and the second one follows within 0.42 s.

What he does with it:

- **Along with them.** Six performances are scrubbed by the fingers up to 0.8 s of their length, with the first bit of the way counting most and a time constant of 0.032 s. Once the fingers are up, the rest runs by itself (`Art/Pipeline/hands.py`, and the table `grips` in `Companion.cpp`). If they hardly did anything, he just goes back to standing.
- **Large and small.** Pinching makes him up to 1.46 times his size or down to 0.55 of it, about the paws, which stay on the pointer. Let go, he springs back and a little past it.
- **Turning.** He walks round the pointer 1.5 times as far as the fingers turn, stays that way for half a second, and comes back to the front.
- **Running along.** The floor under him moves with the desktop, 6.5 points a second for each millimetre a second of the fingers, and comes to rest over 0.2 s after a flick. His legs only know that the floor goes by, so he runs, on planted paws, without getting anywhere.
- **Something else first.** On his back, in his box, with something in his paws or away from the pointer he takes no notice. A click or a movement of the pointer ends it at once.

## Rest

He turns to you after 0.65 s. In the apps he sits after 15 seconds, lies down 1.5 seconds before the minute is over, and is asleep after 60 (`sc_nap_after`). Until then he looks about, washes, stretches or does one of his tricks every now and then. Both times can be set, up to a minute for sitting and up to five for sleeping.

Without that the engine keeps to the reference: he sits after 1.6 s, lies down after 2.2 s and is asleep after 3.8 s. That is how the two were compared.

A small movement wakes him slowly, over a stretch. Past 26 points, or 260 points a second, he is on his feet in a quarter of a second. Vibration of a few points leaves him asleep.

Asleep he repeats one breath of 3.6 s and a round of z's of 4.4 s. `sc_foresee` tells how he will look some seconds from now, so both can be drawn ahead and played without him. After a long gap the engine first catches up with his breathing, so he wakes from the breath that is showing.

## Of his own accord

None of this happens in the first half minute, and a real movement of the mouse always ends it at once. The comparison with the reference is therefore not affected.

- **Tricks.** Sitting down, he does one if 35 to 90 seconds have passed since the last: a yawn, an ear to scratch, his tail to chase, biscuits, a wash or a stretch, each once before any comes again. With a hand that keeps stopping that is about one stop in eight.
- **Antics.** Asleep he stirs after 25 to 55 seconds, and then after ever longer gaps, up to a quarter of an hour. In 90 minutes of sleep that is about 11 times, and 1% of the time.
- **Pouncing.** After a rest of more than a second the pointer creeps: 7 to 80 points in under a second, never faster than 125 points a second. He gets up as ever, then backs off, wiggles for 0.6 to 1 second and leaps. In the air he can only correct a little, so he may miss. Half a minute or more has to pass before the next.

## What goes on around him

`sc_tell` lets him know, and `sc_request` asks for something at once.

- **Typing.** Four keys, none more than 1.4 seconds after the one before, are typing. He comes round to the front, sits down to his keyboard, and brings the paws down in turn, once for each key. He stops 2.4 seconds after the last one.
- **Out of the way.** If he or the pointer covers the box that is written in, he walks out of it at the fourth key, to the nearest side that has room for him, and waits there until the mouse is used. A page as large as the display has no outside, so there he keeps a strip of 352 by 125 points around the pointer clear. For a password he does neither. The app finds the box and tells him where to go (`sc_make_room`).
- **Music.** Instead of lying down he bobs, two beats in 1.16 seconds, for up to three minutes. Then he sleeps, until something new comes on. It is played by the window server, like his sleep.
- **The battery.** Low means 20 percent or less without the charger. He yawns, his eyes stay half shut whenever he stands still, and there are no other tricks.

## Making way

A game needs the pointer for itself, and so does an app with a cursor of its own. The arrow goes back to it at that moment. He takes a little longer (`sc_send`).

- **With one display** he starts, runs off by the nearer side and is out of sight after at most 1.25 seconds, even if he had been asleep. From then on nothing of him runs. When it is over he comes running in from the nearer side (`sc_enter`) and is at the pointer after half a second.
- **With another display** he runs over there and sits down close to the game, 0.36 of his size above the Dock or the edge. He turns toward it, but only so far that his face can still be seen. He sits with his back to you if the game is on the display above.
- **Watching** he follows the arrow in the game with his eyes, or looks about, and glances at you now and then. How lively it gets he knows from the number of clicks and keys. Every 13 to 40 seconds he does something: one of his tricks, or in the thick of it a jump for joy or two to four swats at the game. Every minute or two he plays along on his keyboard for some seconds. After about five quiet minutes, or ten lively ones, he takes a nap.
- **An arrow that comes over** to his display is prey.

How the app notices all this is in `Manners.swift` and `CursorPicture.swift`:

- **Games** go by their category, their name and where they are installed.
- **A cursor of its own** is any picture that isn't among macOS's own drawings, or an empty one, or a pointer that stays where it is although the mouse moves. It takes 0.9 seconds of movement like that. Dragging doesn't count, and neither does a cursor that disappears while the mouse is still, as over a film.
- **What he can't notice** is an app that hides the cursor altogether, paints one of its own, and isn't known as a game. The window server doesn't tell that as long as he is the one who hides the arrow. For those there is *Make way in apps…*.
- **It is over** when another app comes to the front, or after 2.6 seconds of movement with an ordinary cursor. That doubles every time the same app sends him away again, up to 45 seconds, so that he doesn't run back and forth.

## On show

On a page of the app he is large and keeps his place (`sc_show`). He has an eye on the pointer, as if it were on a pane of glass in front of him, does a trick every 12 to 28 seconds, and swats when you click him. Paused, he sleeps.

## Toys

In Play the room can hold something he would rather have than the pointer (`sc_lure`). Once the mouse has been still for half a second he goes after it with a pointer of his own, no faster than 620 points a second, and comes back at a sprint when it moves. The toys themselves live in `Toys.swift`.

- **Food.** He eats as long as it is there, and small movements of the mouse don't get him away from it.
- **Prey.** He creeps up to 74 points, waits until it holds still, and pounces.
- **Wings.** He watches from below, and leaps when it comes near and low enough.
- **A box.** He leaps in, has three good looks over the edge, and falls asleep. Out again he goes over the edge as well.

## Dogs

A dog goes by the same rules and has the same 59 performances, so everything above holds for him as well. But thirty of them are something else when a dog does them, and have a name of their own (`sc_model_clip`):

| A cat | A dog |
| --- | --- |
| Meows | Barks twice, with a WOOF! above his head |
| Purrs and kneads | Bows to play, with an excited huff |
| Makes biscuits | Digs |
| Washes a paw | Shakes himself |
| Listens | Tilts his head |
| Stalks and pounces | Sniffs and fetches |
| Gives you a paw, or both | The left one, the right one, or a high five |
| Reaches up as high as he can | Sits up and begs |
| Sleeps curled up | Sleeps with his chin on his paws |

Thrown in Play, a cat's ball of yarn is pounced on and batted away. A dog runs after his tennis ball, takes it up, and drops it where the pointer is.

## Choosing a movement family

All 14 movement families are available from a new installation. Downloading a pet adds its body. The movement menu can pair that body with another animal’s gait. A custom pose sequence or imported clip replaces just the chosen action. [Mittens](../Art/Creator/Mittens.shadowpet) replaces the idle with a wave and keeps all the other cat actions. See [the creator guide](../Art/Creator/README.md) for the GLB and pose formats.

## From one thing to the next

Every performance is a track of landmarks: hip, chest, head, ears, paws, tail and so on, 139 numbers at 60 poses a second. Anything can be interrupted at any moment. What he shows is never swapped or faded. The difference between the pose on screen and the one that is due is kept, together with its speed, and runs out smoothly (`Easing` in `Acting.hpp`). Upside down, that happens about his middle, so he can't sink into the floor.

On top of that his body trails his feet a little, his tail trails his body, and his eyes and ears look for the pointer (`Weight`).

## Time

The engine has no clock of its own. It is told the time, where the mouse went since the last step, and its buttons and wheel, and it behaves the same at 30, 60, 120 or 144 steps a second. After each step it says how long that picture can stay up.
