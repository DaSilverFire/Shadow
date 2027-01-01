# Windows Setup

Setup packages the exact portable payload as a per-user x64 Windows Installer product. A small native dialog asks for consent and presents a sign-in checkbox. It starts unchecked for a new installation. A later setup keeps the previous choice. The app also exposes **Settings → Apps → Open at sign-in** for installed copies. Launching at sign-in uses `--quiet`.

## Build

Use a verified extracted folder and a **new** build directory. The native build needs Python 3.11+, x64 MinGW-w64 and Windows Installer. On macOS or Linux, set `WINE` to a Wine executable and use a disposable `WINEPREFIX`. Build the preview from the project root with

```sh
python3 -B Windows/Setup/build.py "path/to/Shadow Playroom Preview" "path/to/new-build" --version 0.7.0 --build 138 --preview
```

The output is `Product/Shadow-Playroom-Preview-0.7.0-Windows-x64-138-Setup.exe`. The executable embeds the full Windows Installer package and verifies its SHA-256 before installation. For an offline readback, invoke Setup with `--verify-only`. This command verifies the embedded bytes and exits without displaying a window or installing anything.

For the 0.7.1 desktop release, use the extracted updater ZIP.

```sh
python3 -B Windows/Setup/build.py "path/to/Shadow for Windows" "path/to/new-build" --version 0.7.1 --build 150
```

Run the resulting `Shadow-0.7.1-Windows-x64-Setup.exe` without arguments for the installer dialog. The production executable supports `--check-target` for a read-only package and destination check. For an explicitly requested unattended installation, `--install-quiet` uses the same safeguards, preserves the sign-in choice and leaves the app closed. It returns zero only after verification. Unexpected arguments return 2.

For a regular release, omit `--preview` and supply the real version and build of the verified release folder. The build script checks the existing 16-file list from `Windows/Updates/feed.py` and the version of `Shadow.exe`. It keeps the same file names, bytes and application identity. The ordinary ZIP and signed update record remain the inputs to Shadow's updater. Publish Setup separately if a release is authorized. Never put the setup program into the signed ZIP or use it as the update payload.

## What Setup changes

- It uses the current account's local Programs folder. Preview and release have distinct product identifiers, installation directories and Start menu links.
- A regular Start launch opens the installed app. The optional shortcut in that account's Startup folder starts the tray only. The launcher checks for conflicting files and shortcuts and refuses a downgrade or a locked executable.
- Windows Installer handles product registration, upgrade rollback and removal. There are no custom actions. Removal targets the installed package and its own links. Shadow's profile, downloaded pets and sound library live outside the install directory. Keep personal exports outside the app folder to avoid name collisions.
- Repair uses the same setup executable. A newer signed in-app update can advance the actual app version beyond the original installer registration. Setup compares the executable before replacing it.

## Validation

Use a disposable fixture account with a synthetic Windows profile. The separate test binaries in `Tests/Windows/SetupChecks.cpp` and `Tests/Windows/SetupEngine.cpp` require a marked test Wine prefix and are excluded from both downloads. They exercise the actual installer engine and embedded data without opening the interactive dialog. Check registration, the Start target, opt-in and opt-out, upgrades, downgrade refusal, repair and removal. Verify the complete payload, a saved pet and a private sound after each change. The system Start search index and an actual sign-in require a separate native test.
