#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "Parameters.h"
#include "ModMatrix.h"
#include "DSP.h"

//==============================================================================
class SynthSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

//==============================================================================
/** Position (0..1) of each free-running LFO. The processor advances it every block, and a voice
    whose LFO has Reset switched off starts that LFO from here instead of from 0. */
struct LfoClock
{
    std::array<float, kNumLfos> phase {};
};

/** One voice:

      Osc 1 --hard-sync master--> Osc 2 <--phase-mod-- FM modulator (silent sine)
      Osc 1/2/3 -> mute / level / pan -> filter (12 or 24 dB) -> x Env 3 (amp) x velocity

    Env 1 drives the filter (Env Amt knob), Env 1 and Env 2 are also matrix sources, as are
    LFO 1/2, velocity, key and mod wheel. */
class SynthVoice : public juce::SynthesiserVoice
{
public:
    SynthVoice (const ParamPointers& p, int index, const LfoClock& clock)
        : params (p), voiceIndex (index), lfoClock (clock) {}

    /** Voices above the "Voices" limit refuse new notes (notes they are already
        playing are allowed to finish). The Synthesiser only hands notes to
        voices that return true here, which gives us a real-time safe voice limit. */
    bool canPlaySound (juce::SynthesiserSound* s) override
    {
        return voiceIndex < (int) params.voices->load() && dynamic_cast<SynthSound*> (s) != nullptr;
    }

    void startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*, int currentPitchWheelPosition) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int newValue) override;
    void controllerMoved (int controllerNumber, int newValue) override;
    void setCurrentPlaybackSampleRate (double newRate) override;
    void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;

    /** Mono / legato: switch a sounding voice to a new note without restarting it.
        retrigger = false keeps the envelopes running (legato); true restarts them
        from their current level (no click). The pitch glides if Glide > 0. */
    void changeNote (int midiNoteNumber, float velocity, bool retrigger);

    /** Mono unison: this voice is number `index` of `count` voices playing the same note.
        Voice 0 stays in tune, the others are detuned (spread = the Detune knob). */
    void setUnison (int index, int count) noexcept { unisonIndex = index; unisonCount = count; }

private:
    /** Re-reads parameters, evaluates the mod matrix and updates DSP settings.
        Runs once every `kControlRate` samples. */
    void updateControlRate();

    static constexpr int   kControlRate = 16;
    static constexpr float kVoiceGain   = 0.25f;   // headroom for several voices x 3 oscs

    const ParamPointers& params;
    const int voiceIndex;
    const LfoClock& lfoClock;

    std::array<Oscillator, kNumOscs> osc;
    Oscillator fmOsc;                                   // silent sine modulator for Osc 2 FM
    std::array<Lfo,        kNumLfos> lfo;
    std::array<juce::ADSR, kNumEnvs> env;

    // [channel * 2 + stage]: left = 0,1  right = 2,3. Stage 2 is only used for the 24 dB slope.
    std::array<juce::dsp::StateVariableTPTFilter<float>, 4> filter;
    bool filter24 = false;

    ModMatrix matrix;

    // Per-chunk derived state
    std::array<int,   kNumOscs> oscWave {};
    std::array<float, kNumOscs> oscGainL {}, oscGainR {};
    std::array<float, kNumOscs> oscPw {}, oscFreq {};
    std::array<int,   kNumLfos> lfoShape {};
    float ampGain = 1.0f;
    float unisonGain = 1.0f;
    int   unisonIndex = 0, unisonCount = 1;
    float syncAmount = 0.0f;   // hard-sync amount (master = Osc 1, slave = Osc 2)
    float fmDepth = 0.0f;      // Osc 2 FM depth in cycles of phase deviation

    // Live modulation source values
    std::array<float, kNumLfos> lfoValue {};
    std::array<float, kNumEnvs> envValue {};

    // Note state
    int   noteNumber = 60;
    float targetNote = 60.0f, glideNote = 60.0f;   // MIDI note numbers (fractional while gliding)
    float noteHz = 440.0f, noteVelocity = 0.0f, keyTrack = 0.0f, bendNorm = 0.0f, modWheel = 0.0f;
};
