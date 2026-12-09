# GMSQ1 (GreyMatters)

A polyphonic (1 to 32 voices) software synthesizer plugin built with JUCE 8.

<img width="817" height="821" alt="GMSQ1" src="https://github.com/user-attachments/assets/9ab777bb-8f5d-4bb3-9da4-8058c7e6d04c" />

## Signal flow (per voice)

```
                 Osc 1 (sync master) ──resets──> Osc 2 <──phase-mod── FM sine modulator
Osc 1 ─┐
Osc 2 ─┼─ mute / level / pan ─> Filter (LP/HP/BP, 12 or 24 dB) ─> x Env 3 (amp) x velocity ─> out
Osc 3 ─┘                              ^ Env 1 (Env Amt), key follow
            ^ Env 1, Env 2, LFO 1, LFO 2, velocity, key, mod wheel
            └──────────── Modulation Matrix (table) ────────────┘

MIDI in ─> Arpeggiator ─> Synth (poly, or Mono / Legato) ─> voices
```

## Look

The editor is compact (812 x 694): one 13 px font everywhere, tight knob spacing. The modulation matrix takes
the left half of the bottom area; the arpeggiator with the Output section under it takes the right half.

Each section's knobs have their own accent colour (the value arc): oscillators light blue, envelopes yellow,
LFOs orange, filter light green, arpeggiator pink, output purple. They are set in the `Accent` namespace in
`Source/PluginEditor.h`.

## Defaults

All oscillators Saw at level 0.7; Osc 1 fine +0.5 ct, Osc 2 fine -0.5 ct; filter cutoff 20000 Hz, resonance 0, Env Amt 0
(24 dB lowpass); 16 voices; Legato off; LFO 1 = Mod wheel to Pitch at Gain 0.2 (vibrato from the mod wheel).

## LFOs

Each LFO has a shape, a **Rate** and its own direct routing. Shapes: Sine, Triangle, Saw, Square, Sample & Hold (jumps to a new random value every cycle) and Random (glides smoothly to a new random value every cycle). The routing:

* **Gain**: how much of the LFO reaches the destination (0 = off). At 1.0 it is +/- 12 semitones for
  Pitch, +/- 5 octaves for Filter cutoff, or +/- 0.45 for Pulse width (all oscillators)
* **Source**: *No source* (Gain alone sets the depth) or *Mod wheel* (the mod wheel scales the Gain,
  e.g. vibrato that fades in as you push the wheel)
* **Destination**: Pitch, Filter cutoff or Pulse width
* **Reset** (checkbox): on = the LFO restarts on every note; off = it is free-running, a note joins it
  at its current position

The LFO 1 / LFO 2 columns of the matrix are separate: they carry the raw LFO (Gain doesn't apply), and
you scale them in the cell.

## Envelopes

* **Env 1**: filter envelope (the filter's **Env Amt** knob); also a matrix source
* **Env 2**: free matrix source
* **Env 3**: amplitude

## Filter

Lowpass / Highpass / Bandpass, each in **12 dB** or **24 dB** per octave (24 dB = two 12 dB stages in
series, the default). **Env Amt** (-1..1) sweeps the cutoff with Env 1, up to 6 octaves.
**Key** is key follow: 0 = off, 1 = the cutoff follows the keyboard one octave per octave (centered on C4).

## Mono / Legato / Glide (Minimoog-style)

Turn on **Mono** (Output box) for a single voice with last-note priority: a new key steals the voice,
and releasing it returns to the previous key that is still held. With **Legato** on as well, overlapping
notes only change the pitch without restarting the envelopes (the Minimoog's single trigger);
release all keys and the next one triggers a fresh note. With Legato off, every new key retriggers
the envelopes. **Glide** is portamento time between notes. In poly mode, when more keys are held than
the **Voices** limit, the oldest voice is stolen.

**Mono unison:** in Mono mode, **Voices** is the number of voices that play the note together.
Voice 1 stays in tune and every other voice is detuned automatically: they alternate sharp / flat,
each pair a step further out, and the outermost voices reach the **Detune** amount (0 to 50 cents,
default 10). The stack's level is scaled down as voices are added. With Voices = 1 there is no detune.

## Oscillators

* 12 waveforms: **Sine, Saw, Square, Triangle, Pulse, Noise** (computed live, PolyBLEP anti-aliased)
  and **Sine B, Saw B, Square B, Triangle B, Pulse B, Noise B** (analog-flavoured, see below)
* Octave, semitone, fine, level, pan, pulse width, and a **Mute** checkbox
  (a muted oscillator still runs, so it can be a sync master or FM carrier)
* **Pulse width**: only audible on Pulse / Pulse B; also a mod matrix destination
* **Sync** (knob on Osc 1): hard sync with **Osc 1 as the master and Osc 2 as the slave**.
  0 = off, 1 = full hard sync. Sweep Osc 2's pitch (Oct / Semi / Fine, or an envelope / LFO in the
  matrix) for the classic sync sweep. Resets happen at the master's exact sub-sample wrap time
  and the step is band-limited, so sweeps stay clean. Osc 1 doesn't need to be audible
* **FM** (Osc 2): a hidden sine oscillator phase-modulates Osc 2. **FM** = depth, **FM Ratio** = modulator
  frequency relative to Osc 2 (0.25 to 16)

### The "B" (analog) waveforms

Band-limited wavetables, mip-mapped about every half octave so they don't alias. They are hand-shaped
imitations of the *traits* of Minimoog / Prophet 5 oscillators, not circuit models:

| Wave | Character |
|---|---|
| Saw B | slightly bowed ramp, reset edge with a finite fall time |
| Square B | rounded edges, slight droop across each half (AC coupling) |
| Triangle B | softly rounded peaks |
| Sine B | triangle through a tanh shaper (a few % odd harmonics) |
| Pulse B | two phase-shifted Saw B reads, so it inherits the saw shape; works with PW |
| Noise B | pink-ish noise (white noise is Noise) |

To change the character, edit `analogShape()` in `Source/Wavetable.h`.

## Arpeggiator

Sits in front of the synth. Controls: **On**, **Host Sync** (follow the DAW tempo, otherwise use **Tempo**),
**Mode**, **Rate** (1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32), **Octaves** (1 to 4), **Gate**.

| Mode | Behaviour |
|---|---|
| Up | lowest to highest across the octave range, then repeat |
| Down | highest to lowest, then repeat |
| Sample & Hold | a random pattern is sampled when the held notes change, then held (the same random loop repeats until the chord changes) |
| Random | a fresh random note from the held notes on every step |

Keys held when the arp is switched on keep sounding normally until released; keys held when it is
switched off start sounding normally, so nothing can get stuck.

## Output box

Master volume, Voices (1 to 32), Detune, Glide, Bend Up / Bend Down (0 to 24 semitones, default 2), and the Mono / Legato switches.

## Modulation matrix

A table: destinations down the side, sources across the top, a horizontal slider in every cell
(-100 to +100 %). A destination's modulation is the sum of its row. Drag a cell left / right to change it
(a plain click changes nothing), or **double-click to type a value** in %, then press Return
(Escape cancels).

| Sources (columns) | Destinations (rows) | 100 % means |
|---|---|---|
| Env 1, Env 2 (0..1) | Osc 1/2/3 Pitch | +/- 24 semitones |
| LFO 1, LFO 2 (bipolar) | Osc 1/2/3 PW | +/- 0.45 added to pulse width |
| Vel (0..1) | Osc 1/2/3 Level | +/- 1.0 added to level |
| Key (-1..1, centered on C4) | Cutoff | +/- 5 octaves |
| Mod (mod wheel, 0..1) | Resonance | +/- 1.0 added |
| | Amp Level | +/- 1.0 around unity gain (tremolo) |

The filter's own Env Amt / Key knobs add on top of the matrix's Cutoff row.
For a sync sweep: set Sync (Osc 1) to 1, Osc 2 to a saw, then put Env 2 or LFO 1 on the Osc 2 Pitch row (try 30 %).

Double-click a knob to reset it to its default (matrix cells are typed instead, see above). Values show at most 3 decimals.

## Building

Requires CMake 3.22+, git and a C++17 compiler (Xcode command line tools on macOS, Visual Studio 2022 on Windows).

```bash
bash build.sh        # macOS / Linux   (Windows: build.bat)
```

The script **deletes the `build` folder first**, so every build is a clean one, then configures and builds a
Release version (on macOS a universal binary: Apple Silicon + Intel, macOS 10.13 or newer).
JUCE is downloaded once into `./JUCE` (not into `build`), so deleting `build` doesn't download it again.
To use a JUCE you already have: `cmake -B build -DJUCE_DIR=/path/to/JUCE`.

Results are in `build/GMSQ1_artefacts/Release/` (Standalone, VST3, plus Audio Unit on macOS). They are not copied into
your plug-in folders; use the installer below, or copy them by hand.

## Installers

* macOS: `bash installer/macos/make-installer.sh` creates `dist/GMSQ1-<version>-macOS.pkg`
* Windows: `installer\windows\make-installer.bat` creates `dist\GMSQ1-<version>-Windows-Setup.exe` (needs Inno Setup)

How to sign and notarize them (so other people get no security warnings, i.e. "becoming a trusted developer") is
explained in **INSTALLER.md**.

## Source layout

| File | Purpose |
|---|---|
| `Parameters.h` | Parameter IDs, layout, mod source/dest enums, cached parameter pointers |
| `ModMatrix.h` | The modulation matrix (table of amounts) |
| `Wavetable.h` | Band-limited analog-flavoured wavetables (B waves) |
| `DSP.h` | Oscillator (PolyBLEP, wavetables, sync, FM) and LFO |
| `Arpeggiator.h` | MIDI arpeggiator |
| `SynthVoice.h/.cpp` | Voice: oscillators, envelopes, LFOs, filter, glide, matrix evaluation (every 16 samples) |
| `SynthEngine.h` | Synthesiser with the optional Mono / Legato / last-note-priority mode |
| `SynthLookAndFeel.h` | Knob style and matrix cell drawing |
| `PluginProcessor.h/.cpp` | AudioProcessor, voices, arp, state save/load |
| `PluginEditor.h/.cpp` | UI |
