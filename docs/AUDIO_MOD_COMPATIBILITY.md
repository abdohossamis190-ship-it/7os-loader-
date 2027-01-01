# Audio-mod compatibility on PS5

This document separates audio features that already exist in 7OS from the additional work needed for radio mods such as AuxVI. A mod is not considered compatible merely because its files are detected or because a Windows audio DLL import resolves.

## Existing audio components

| Component | Current capability | Boundary |
|---|---|---|
| `host/core/sound.*` | Multi-voice PCM mixer, resampling, volume/gain, filtering, playback queue and completion tags | Mixer output is not itself a GTA radio station |
| `host/core/mp3.*` | Bounded MP3 decoding | Does not capture another process's audio |
| `host/core/sound_wav` | PCM/float WAV parsing | Parser now validates RIFF/chunk bounds, format alignment, byte rate, frame alignment and extensible subtype GUIDs |
| `port/pe/win_sound.*` | Windows-style `waveOut` and `PlaySound` compatibility | Does not implement WASAPI process-loopback capture |
| `port/pe/vicehook_sound.*` | File-based `audioPlay`, stop, volume, state and positional playback | Not a radio-deck or playlist API |
| `payload/blob/soundout.*` | PS5 audio-output worker that consumes the mixer | System audio output is not equivalent to injection into the game's own radio engine |

## AuxVI requirements

AuxVI is a useful reference because it combines several independent systems:

1. A media source that supplies decoded audio.
2. Audio capture/streaming from that source into the game.
3. A 48 kHz stereo source attached to the game's radio/deck path.
4. Station, track, playlist and playback-state integration.
5. VISE Game UI pictures and text for its radio panel and phone features.

The current PS5 port does not yet provide the AuxVI process-loopback capture path, verified GTA radio-deck integration, or the standard VISE Game UI callbacks. The PC radio addresses and signatures must not be copied into a PS5 build as if they were portable.

## Development sequence

1. Harden and regression-test the existing WAV/PCM path.
2. Define a versioned, bounded plugin audio-stream API with explicit buffer ownership, queue limits, completion notifications, pause/resume and cleanup.
3. Connect that stream to a verified PS5 game-audio/radio source. Keep system-output playback distinct from in-game radio playback.
4. Add verified PS5 Game UI picture/text operations needed by radio mods.
5. Port and test one reference mod feature at a time. AuxVI's PC-only capture and UI code must be adapted, not assumed to work unchanged.

## Licensing

AuxVI is published as AGPL-3.0-only. 7OS is currently GPL-3.0-only. No AuxVI implementation code is copied by this compatibility work; its documented architecture is used as a technical reference. Any future direct reuse requires a deliberate licensing decision and preserved notices. VISE is MIT-licensed and its applicable notices remain in `THIRD-PARTY.md`.

## Verification

CI's host-side audio test exercises valid PCM, float and WAVEFORMATEXTENSIBLE files, malformed RIFF and chunk sizes, invalid block alignment and byte rates, truncated format declarations, invalid subtype GUIDs and output-pointer validation. This is parser verification only. It does not prove radio playback or runtime compatibility on PS5.
