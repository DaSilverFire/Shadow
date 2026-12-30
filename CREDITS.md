# Credits

Shadow is an original character made for this project. His model, bones, colours, poses, performances, marks, icons and code were made here.

## Inspiration

The way he behaves is modelled on [Cat Cursor](https://cat-cursor-xi.vercel.app/) by @bitan_builds. It inspired his footsteps, turns, rest and mouse reactions.

Shadow has its own code, models, art and animations.

## Tools

- Blender 5.2.2 LTS for the model, bones and performances, and Cycles for the rendered sheets.
- Pillow and NumPy for textures, packing and checks. FFmpeg for the short films.
- OpenAI Sound for the meow, purr and [source samples](Art/Audio/README.md). Shadow mixes these recordings with locally synthesized voices, instruments and effects.
- Swift, AppKit, SwiftUI, Metal and Core Animation on the Mac, with system fonts and symbols.
- The public [CursorHide example](https://github.com/ggreer/CursorHide/blob/master/CursorHide/AppDelegate.m) showed that an app can hide the pointer from the background. The code here is its own.
- MinGW-w64, GCC, Direct3D 11, Direct2D and DirectWrite for the Windows app, and Wine with DXVK to try it on a Mac.
- The letters in the Windows app are [Nunito](https://github.com/googlefonts/nunito) by the Nunito Project Authors, under the [SIL Open Font License](Windows/Licenses/Nunito.txt).
- dmgbuild, ds-store and mac-alias for the disk image.
- [Sparkle 2.11.1](https://github.com/sparkle-project/Sparkle/releases/tag/2.11.1) for Mac updates.
- [Monocypher 4.0.3](https://monocypher.org/download/) verifies Windows updates with Ed25519. Its [license](Windows/Licenses/Monocypher.txt) is included.
- The Windows importer and updater use [JSON for Modern C++ 3.12.0](https://github.com/nlohmann/json/tree/v3.12.0) by Niels Lohmann under the [MIT license](Windows/Licenses/JSON.txt).

## Notices

Shadow’s original code is [MIT licensed](LICENSE.md). The characters, artwork, models, animation data and media are reserved. See the [scope and third-party notices](NOTICE.md) and [Windows license texts](Windows/Licenses).
