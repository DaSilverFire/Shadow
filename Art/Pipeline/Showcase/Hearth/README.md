# Hearth

The two README covers use the original Shadow and Biscuit models, the app’s nighttime alcove, and the same Metal renderer and motion engine as the Mac app. Each shot runs once for four seconds. The phone shot has its own framing and type layout. Both reduced-motion images use the resting pose at the end.

## Render

On a Mac with a Metal device, Xcode, Node.js and `sharp` available to Node, run this from the repository root. Use a full checkout including `Assets/Cats` and `Art/Rooms`.

```sh
Art/Pipeline/Showcase/Hearth/make.sh /tmp/shadow-hearth
```

Choose an unused folder. The script writes intermediate PNGs to `frames` and the four WebPs to `Media`. The two covers render at 24 frames per second. The encoder checks the frame count, timing, loop count and dimensions. To reuse a matching testable Swift build, set `SHADOW_PRODUCTS` to its Debug products directory. Set `SHADOW_CORE` to a compatible linked engine object if it lives separately.

The renderer draws onto its own surfaces without opening Shadow or reading the display. No capture, sound or live input is needed. Keep the motion-reduced sources ahead of the animated phone and desktop sources in the README picture element.
