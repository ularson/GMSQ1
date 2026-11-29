# TriSynth

A polyphonic (1 to 32 voices) software synthesizer plugin built with JUCE 8.

## Signal flow (per voice)

```
Osc 1 ─┐
Osc 2 ─┼─ level / pan ─> Filter (LP / HP / BP) ─> x Env 1 (amp) x velocity ─> out
Osc 3 ─┘
            ^ Env 2, Env 3, LFO 1, LFO 2, velocity, key track, mod wheel
            └──────────── Modulation Matrix (8 slots) ────────────┘
```

* **3 oscillators**: Sine / Saw / Square / Triangle / Pulse / Noise (PolyBLEP anti-aliased), octave, semitone, fine, level, pan, pulse width
  * **Pulse width** knob per oscillator (only audible on the Pulse wave), also a mod matrix destination
  * **Osc 1 Sync**: hard sync with Osc 2 as the master. 0 = off, 1 = full hard sync; in between pulls Osc 1's phase part of the way back. Detune Osc 1 (or modulate its pitch in the matrix) for the classic sync sweep. Osc 2 doesn't need to be audible for sync to work
  * **Osc 2 FM**: a hidden sine oscillator phase-modulates Osc 2. **FM** sets the depth, **Ratio** sets the modulator frequency relative to Osc 2 (0.25 to 16)
* **3 envelopes**: ADSR. Env 1 is hard-wired to amplitude; Env 2 and Env 3 are free modulation sources
* **2 LFOs**: Sine / Triangle / Saw / Square / Sample & Hold, 0.01 to 50 Hz, retriggered per note
* **Modulation matrix**: 8 slots of `Source -> Destination @ Amount (-1..+1)`; multiple slots can hit the same destination and are summed
* One state-variable filter (LP/HP/BP) so there is something musical to modulate
* Output box: master volume, voice count (1 to 32) and separate pitch-bend range up/down (0 to 24 semitones, default 2). Mod wheel (CC1) and an on-screen keyboard for the standalone build

## Matrix reference

| Sources | Destinations | Amount of 1.0 means |
|---|---|---|
| LFO 1, LFO 2 (bipolar) | Osc 1/2/3 Pitch, All Pitch | +/- 24 semitones |
| Env 2, Env 3 (0..1) | Osc 1/2/3 Level | +/- 1.0 added to level |
| Velocity (0..1) | Osc 1/2/3 Pan | +/- 1.0 added to pan |
| Key Track (-1..1, centered on C4) | Filter Cutoff | +/- 5 octaves |
| Mod Wheel (0..1) | Filter Resonance | +/- 1.0 added |
| | Amp Level | +/- 1.0 around unity gain (tremolo) |
| | Osc 1/2/3 Pulse Width | +/- 0.45 added to pulse width |

Slot 1 is pre-set to `Env 2 -> Filter Cutoff @ 0.4` as a demo.
For vibrato try `LFO 1 -> All Pitch @ 0.02` (about +/- half a semitone), with `Mod Wheel`
as a second source on the same destination.

## Building

Requires CMake 3.22+ and a C++17 compiler. JUCE is downloaded automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Outputs (Standalone, VST3, plus AU on macOS) are in `build/TriSynth_artefacts/`.
`COPY_PLUGIN_AFTER_BUILD` also installs the VST3/AU into your system plugin folder.

## Source layout

| File | Purpose |
|---|---|
| `Parameters.h` | Parameter IDs, layout, mod source/dest enums, cached parameter pointers |
| `ModMatrix.h` | The modulation matrix |
| `DSP.h` | PolyBLEP oscillator and LFO |
| `SynthVoice.h/.cpp` | Voice: oscillators, envelopes, LFOs, filter, matrix evaluation (every 16 samples) |
| `PluginProcessor.h/.cpp` | AudioProcessor, voices, state save/load |
| `PluginEditor.h/.cpp` | UI |

## Ideas for extension

* Add destinations in `ModDest` / `modDestNames()` and handle them in `SynthVoice::updateControlRate()`
* Add more slots by raising `kNumSlots`
* Per-slot source-scaling (matrix slot modulating another slot's amount)
* Unison/detune, glide, effects, presets
