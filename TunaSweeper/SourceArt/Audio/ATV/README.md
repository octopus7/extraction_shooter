# Gasoline ATV audio source

Original procedural sound design for a single-cylinder four-stroke gasoline ATV.
These are synthesized assets, not vehicle field recordings. No external samples,
speech, music, or third-party media were used. All WAV files are lossless 48 kHz,
24-bit PCM, mono for positional vehicle playback.

| Source | Duration | Playback |
| --- | ---: | --- |
| `SW_ATV_Mount_Start.wav` | 3.80 s | Mounting = ignition: starter crank, catch, brief rev, idle settle. Play once. |
| `SW_ATV_Idle_Loop.wav` | 8.00 s | Continuous idle, nominal 1,560 RPM. |
| `SW_ATV_Drive_Loop.wav` | 8.00 s | Continuous driving, nominal 4,200 RPM. |
| `SW_ATV_Boost_Loop.wav` | 8.00 s | Continuous sprint/high throttle, nominal 6,840 RPM. |
| `SW_ATV_Dismount_Stop.wav` | 2.40 s | Dismount when engine shuts down: idle, cutoff, decaying rotation. Play once. |
| `SW_ATV_Dismount_Mechanical.wav` | 0.95 s | Optional engine-on exit: footrest/seat/suspension cue without ignition/shutdown. |
| `ATV_Audition_Sequence.wav` | 22.12 s | Preview: start, idle, driving, boost, driving, idle, stop. Do not import as gameplay SFX. |

## Playback

- Play Mount_Start once. Its final 0.83 s blends into the tail of the idle
  loop. At 3.80 s the game switches directly to Idle at 0.75 gain.
- Idle, Drive and Boost have source RMS levels of -22.8, -19.5 and -17.6 dBFS.
  The vehicle blends these loops by speed and boost state and adjusts the
  pitch of Drive and Boost with engine speed.
- Dismount_Stop includes ignition cutoff, deceleration and cooling ticks.
  The separate Dismount_Mechanical recording remains an optional alternative
  for leaving the engine running.
- Engine loops have full-file forward `smpl` loop metadata, inclusive end sample
  383,999. Their underlying signal and noise are periodic; do not add fades at
  the loop boundary. Explicitly enable `bLooping` in Unreal; WAV metadata alone
  should not be treated as an import-setting guarantee.
- Import production cues to `/Game/Audio/ATV` with the WAV basenames. The existing
  native importer supports `-TunaSweeperImportAudioSource=...`,
  `-TunaSweeperImportAudioDest=/Game/Audio/ATV`,
  `-TunaSweeperImportAudioName=...`, and `-TunaSweeperImportAudioQuit`.
  Add `-TunaSweeperImportAudioNoLoop` for Start, Stop, and Mechanical.
  Use `-unattended -nullrhi -nosplash`; omit `-nosound` during import, because
  the startup importer needs the BINKA decoder registered by audio initialization.
  Game-state routing and attenuation are separate integration work.

## Reproduction and validation

Run from the repository with Python 3.10+ and NumPy:

```text
python Tools/ATVAudio/render_atv_audio.py
python Tools/ATVAudio/validate_atv_audio.py
```

The renderer varies the crank speed and strength of each exhaust pulse, then
models exhaust resonances, valve clatter, intake turbulence and starter gears.
Fixed seeds keep the renders reproducible. The source checks in `audio_qa.json`
cover file hashes, format, duration, peak, RMS, DC, clipping and loop boundaries.

All six SoundWaves are stored under `TunaSweeper/Content/Audio/ATV`.
`Tools/ATVAudio/verify_unreal_audio.py` checks their saved duration, channel
count, sample rate and loop flags in a fresh UE 5.8 process and writes
`unreal_audio_validation.json`. Listen to the preview to assess the mix.
