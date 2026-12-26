# Shadow

Shadow is a native desktop pet for macOS and Windows. Choose an animal, give it a name and try a gentle wiggle, a fast sweep or a roll of the mouse wheel.

[Get the desktop apps](https://github.com/DaSilverFire/Shadow/releases) · [Credits](CREDITS.md) · [Notices](LICENSE.md)

![Eleven cats and six dogs in Shadow](Art/Preview/AllPets.png)

This source snapshot corresponds to Windows 3.2, build 22. It includes the shared engine, the two native apps and all 17 runtime pets. The tag for this snapshot is **windows-3.2**. The latest Mac features are on the [main branch](https://github.com/DaSilverFire/Shadow).

## Build from source

On macOS with Xcode installed, run `./script/build_and_run.sh --package`. With the MinGW-w64 cross compiler and Python 3 installed, run `./script/windows.sh` for Windows. Run `./script/test_core.sh` to check the shared motion engine.
