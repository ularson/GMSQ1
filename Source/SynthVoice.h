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
/** One polyphonic voice:

      FM modulator (silent sine) --phase-mod--> Osc 2 --hard-sync master--> Osc 1
      Osc 1/2/3 -> stereo pan -> filter -> Env 1 (amp)

    Env 2/3 and LFO 1/2 are available as modulation sources via the matrix. */
class SynthVoice : public juce::SynthesiserVoice
{
public:
    SynthVoice (const ParamPointers& p, int index) : params (p), voiceIndex (index) {}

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

private:
    /** Re-reads parameters, evaluates the mod matrix and updates DSP settings.
        Runs once every `kControlRate` samples. */
    void updateControlRate();

    static constexpr int   kControlRate = 16;
    static constexpr float kVoiceGain   = 0.25f;   // headroom for several voices x 3 oscs

    const ParamPointers& params;
    const int voiceIndex;

    std::array<Oscillator, kNumOscs> osc;
    Oscillator fmOsc;                                   // silent sine modulator for Osc 2 FM
    std::array<Lfo,        kNumLfos> lfo;
    std::array<juce::ADSR, kNumEnvs> env;
    std::array<juce::dsp::StateVariableTPTFilter<float>, 2> filter;   // left / right

    ModMatrix matrix;

    // Per-chunk derived state
    std::array<int,   kNumOscs> oscWave {};
    std::array<float, kNumOscs> oscGainL {}, oscGainR {};
    std::array<float, kNumOscs> oscPw {}, oscFreq {};
    std::array<int,   kNumLfos> lfoShape {};
    float ampGain = 1.0f;
    float syncAmount = 0.0f;   // Osc 1 hard-sync amount (master = Osc 2)
    float fmDepth = 0.0f;      // Osc 2 FM depth in cycles of phase deviation

    // Live modulation source values
    std::array<float, kNumLfos> lfoValue {};
    std::array<float, kNumEnvs> envValue {};

    // Note state
    float noteHz = 440.0f, noteVelocity = 0.0f, keyTrack = 0.0f, bendNorm = 0.0f, modWheel = 0.0f;
};
