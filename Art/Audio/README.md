# The sounds of Shadow

[Listen to Wild Studio](Shadow051.mp3) · [Compare 0.5.0](Shadow050.mp3) · [Recording list](Companion.json) · [Studio and Play](../Handoff/Hearth050.md)

In Wild Studio 0.5.1, open **Settings → Reactions → Sounds**. The adjacent speaker adjusts the volume. A new profile starts muted. Try stroking Shadow, switching to a dog, playing Moon Bells, then performing a Star jump in Studio.

## What you hear

- Each of the 14 movement families has a call and a quieter response. The voice follows **Moves like** for a custom pet. A costume or nickname cannot change it. The sample starts with two paw taps, a dog greeting and the original 0.4.4 cat meow, followed by the fox and the other eleven families. A dog barks once when a petting gesture begins. Continuing the same stroke does not start the greeting again. The pant remains available for other actions. Shadow keeps his two familiar purr breaths.
- The 39 action and game effects each have three takes. Taps use a soft pad and wood resonance. Rolls brush felt, a snack crackles, a toy compresses, and a cup rings. The notes of Moon Bells stay in tune as the strikes change.
- The eight Studio tricks have contact cues. A clap belongs to High five, footsteps to Tiptoe and a rising brush, glint and soft landing to Star jump. The engine follows the actual animation phase. Interrupting a jump before landing cancels that sound.

## Credits and sources

The [source clips](Materials) were generated for Shadow with OpenAI Sound, then selected, trimmed and leveled locally. The purr also uses the earlier [Shadow purr](Purr.wav) made with OpenAI Sound. Cats use [the original 0.4.4 meow](../../Assets/Sounds/meow.wav) at 32 kHz for 960 ms at every animation speed. The bank holds a 24 kHz copy for fallback. The bark uses two different attacks from Wags, and Puppy supplies the four pant pulses. The woodland calls combine edited sounds with original synthesis. The voices aim for a familiar animal sound while keeping the timing of each animated performance.

The original signal generators for [contacts](../Pipeline/Audio/tactile.py), [instruments](../Pipeline/Audio/instruments.py) and [wild pets](../Pipeline/Audio/wild.py) run offline. [The mix](../Pipeline/Audio/bank.py) adds short wooden room reflections, balances each performance, fades the edges and leaves room for overlapping cues. The sample ends with a short melody played on the same notes and drums available in the app.

## App integration

[Companion.sfx](Companion.sfx) contains 145 mono, 24 kHz, signed PCM16 recordings in 3,671,604 bytes. The first 24 bytes hold the magic and counts. Each subsequent 12-byte entry holds the byte offset, frame count and FNV-1a checksum. The 117 effect variations are ordered by [SCEffectID](../../Sources/ShadowCore/include/ShadowCore.h), then take. The last 28 entries follow the movement families, call first. The [reader](../../Sources/ShadowCore/Sound.cpp) checks the table, lengths and requested samples, applies the actor's register and adapts bank voice duration to animation speed. Both desktop players use the original WAV directly for the meow.

The [Mac adapter](../../Sources/ShadowMac/CompanionAudio.swift) maps the bank on first use. The main effect player rotates through takes on successful starts, keeps at most 18 decoded players, and allows up to six to overlap. Notes can follow at 32 ms, other effects at 80 ms. The voice player is separate. A missing or invalid resource falls back to the earlier synthesis and bundled sounds. No helper process, account, streaming or sound download is needed. Use the Studio preview builder or release staging script to include the new bank. A bare Swift build needs the resources staged separately.

## Rebuild and check

Use a fresh directory. The checked build used Python 3, NumPy 2.3.5 and FFmpeg with libmp3lame. The reader and trick checks require C++17. Run these commands at the repository root.

```sh
scratch="$(mktemp -d)"
VECLIB_MAXIMUM_THREADS=1 OPENBLAS_NUM_THREADS=1 python3 -B Art/Pipeline/Audio/bank.py "$scratch/Bank"
cmp Art/Audio/Companion.sfx "$scratch/Bank/Companion.sfx"
cmp Art/Audio/Companion.json "$scratch/Bank/Companion.json"
bash Art/Checks/check-sound.sh --sanitize
python3 -B Art/Checks/SoundLevels.py
python3 -B Art/Pipeline/Audio/sampler051.py "$scratch/Meet the sounds.wav"
ffmpeg -i "$scratch/Meet the sounds.wav" -c:a libmp3lame -q:a 2 "$scratch/Meet the sounds.mp3"
```

To compare every take with 0.5.0, pass the previous sound bank as the first argument to [compare.py](../Pipeline/Audio/compare.py). It checks both banks, then writes an offline page. Select a call or effect and press either version to play the matching take.

```sh
python3 -B Art/Pipeline/Audio/compare.py "/path/to/0.5.0/Companion.sfx" "$scratch/Listen.html"
```

The [preview writer](../Pipeline/Audio/preview.py) creates WAV and MP3 samples and a stereo film with the 912 original video frames copied intact. The film places each pet slightly to its own side and aligns 44 cues to the first frame at or beyond its contact. The app itself plays the mono sources.

For the Mac player and profile checks, follow the [Studio build steps](../Handoff/Hearth050.md). The [silent native tests](../Checks/SoundChecks.swift) exercise NSSound decoding, voice selection and mute behavior without sending audio to speakers. Physical sound devices and the installed desktop overlay need a separate release check.
