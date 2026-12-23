# STEMPEL

**A drum machine whose beats fade like a seal running out of ink.**
VST3 / AU / Standalone · Windows · macOS · Linux · JUCE 8 · C++17 · by trockenmoos

*Stempel* is German for stamp. In ink painting, the red seal (*rakkan*) is pressed onto the finished
picture. In STEMPEL the sequencer is a sheet of paper, and every beat is such a seal impression.
With each repetition the stamp has a little less ink: the hits get quieter, duller, more brittle,
and some drop out. Re-ink the stamp (*nachstempeln*: by button, MIDI note, chance or every n bars)
and they come back full. A beat changes over time like a fading print.
Part of the ink-drawing family with BÜTTEN, KASURE, AUSBLUTEN, FASER and ENSŌ.

![STEMPEL](docs/screenshot.png)

## How a print fades

Every track has its own stamp with an amount of ink. Each print uses some of it
(*Abnutzung* = how much is lost per pass, spread over the prints of that pass).
What a pale print does is set globally under **ABNUTZUNG**:

| knob | a pale print … |
|---|---|
| **Lautstärke** | is quieter |
| **Helligkeit** | is duller: the stamp strikes softer, fewer highs |
| **Aussetzer** | drops out more often, and breaks up (short gaps inside the hit) |
| **Verwischen** | comes a little late (up to 35 ms) |

**Nachstempeln** (re-inking) per track: *von Hand / MIDI* (only button or note), *alle n Takte*
(every n bars), *Zufall* (on average once in n bars), *wenn leer* (when the stamp is empty).
The stamp button, the ink pad and the MIDI notes work in every mode; **ALLES NACHSTEMPELN** re-inks all.
When the transport starts, every stamp is freshly inked.

## Sounds: physical modelling

Each voice is a stamp striking a material. The **stamp** (wood / stone / rubber) shapes the strike,
the **material** (wood / stone / paper / felt / metal) resonates: a bank of modes with the material's
partials, plus its own noise (paper fibres and crackle, stone grit, felt thump). Dry and percussive.
Per voice: pitch, decay, material, stamp, level, pan, output.

## Features (v1.0)

- 8 tracks × 16 steps, variable length per track (1–16: polymeter), host sync, swing
- Steps: print or accent (right-click / Shift), drag to paint
- Per track: ink amount, wear per pass, restamp mode, n bars, mute
- 8 pattern slots, switched at the next bar (buttons, MIDI notes C3–G3 or Program Change 0–7)
- Each voice playable by MIDI note (C1–G1); restamp by note (C2–G2, all: G#2)
- Single outputs: set a voice to *einzeln* and it plays dry on its own stereo output *Stimme n*
- Bus: saturation, compressor, room, level with soft safety limiter
- 15 presets with patterns “by trockenmoos”; *Muster behalten* keeps your patterns when changing presets
- Interface: the sheet as a grid, every hit a red seal impression that visibly fades and comes back
  when re-inked; background and frame from Christoph Campregher's ink drawings
- Version number in the interface; the project stores all 8 patterns

## MIDI map (Ableton note names, C3 = 60)

| notes | number | does |
|---|---|---|
| C1 – G1 | 36 – 43 | play voice 1 – 8 |
| C2 – G2 | 48 – 55 | restamp track 1 – 8 |
| G#2 | 56 | restamp everything |
| C3 – G3 | 60 – 67 | pattern 1 – 8 (at the next bar) |
| Program Change | 0 – 7 | pattern 1 – 8 |

## Install (pre-built)

Download the ZIP for your system from the **Actions** artifacts or the **Releases** page (built automatically by GitHub Actions).

| System | Copy | to |
|---|---|---|
| Windows | `STEMPEL.vst3` | `C:\Program Files\Common Files\VST3\` |
| macOS | `STEMPEL.vst3` | `/Library/Audio/Plug-Ins/VST3/` |
| macOS (Logic, GarageBand) | `STEMPEL.component` | `/Library/Audio/Plug-Ins/Components/` |
| Linux | `STEMPEL.vst3` | `~/.vst3/` |

Rescan plug-ins in your DAW. STEMPEL appears under *trockenmoos → STEMPEL* (instrument / drum).
In Ableton Live: load it on a MIDI track and press play — the sequencer follows Live's transport.
For the single outputs, set a voice to *einzeln*, then choose *STEMPEL → Stimme n* as input of an audio track.

macOS: the builds are not notarised. If macOS blocks the plug-in:
`sudo xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/STEMPEL.vst3`

## Build

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Stempel_VST3
```
JUCE 8.0.15 is fetched automatically (or `-DSTEMPEL_JUCE_PATH=/path/to/JUCE`).
Tests: `-DSTEMPEL_BUILD_TESTS=ON`, then `StempelTests out-dir` (sequencer, fading, restamp modes, MIDI,
single outputs, state, CPU, GUI snapshots) and `StempelHostCheck STEMPEL.vst3`.

## Credits

Concept, sound design, testing and ink drawings: Christoph Campregher (trockenmoos).
Code written with Claude (Anthropic) — openly declared.
Free, stays free.

## Licence

STEMPEL is free software: you can redistribute it and/or modify it under the terms of the **GNU Affero General Public License, version 3**, as published by the Free Software Foundation. See [LICENSE](LICENSE) for the full text.

The plugin is built with [JUCE](https://juce.com), used here under the AGPLv3 arm of its dual licence, together with the Steinberg VST3 SDK that ships with JUCE. Choosing AGPLv3 is what keeps those licences compatible, and it is why the complete source is published here.

It comes with no warranty.
