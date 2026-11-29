#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

//==============================================================================
// Engine dimensions
constexpr int kNumOscs   = 3;
constexpr int kNumEnvs   = 3;   // Env 1 is hard-wired to amplitude, Env 2 & 3 are mod sources
constexpr int kNumLfos   = 2;
constexpr int kNumSlots  = 8;   // modulation matrix rows
constexpr int kMaxVoices = 32;  // upper limit of the "Voices" parameter

//==============================================================================
// Modulation matrix sources / destinations.
// The order here MUST match modSourceNames() / modDestNames() below.
enum ModSource
{
    SrcNone = 0,
    SrcLfo1,
    SrcLfo2,
    SrcEnv2,
    SrcEnv3,
    SrcVelocity,
    SrcKeyTrack,
    SrcModWheel,
    NumSources
};

enum ModDest
{
    DstNone = 0,
    DstOsc1Pitch, DstOsc2Pitch, DstOsc3Pitch,   // keep these three consecutive
    DstAllPitch,
    DstOsc1Level, DstOsc2Level, DstOsc3Level,   // keep these three consecutive
    DstOsc1Pan,   DstOsc2Pan,   DstOsc3Pan,     // keep these three consecutive
    DstCutoff,
    DstResonance,
    DstAmp,
    DstOsc1PW, DstOsc2PW, DstOsc3PW,            // keep these three consecutive
    NumDests
};

// How much a modulation amount of +1.0 moves each destination
constexpr float kPitchModSemitones = 24.0f;  // +/- 2 octaves
constexpr float kCutoffModOctaves  = 5.0f;   // +/- 5 octaves
constexpr float kPwModRange        = 0.45f;  // +/- 0.45 pulse width

inline juce::StringArray waveNames()      { return { "Sine", "Saw", "Square", "Triangle", "Pulse", "Noise" }; }
inline juce::StringArray lfoShapeNames()  { return { "Sine", "Triangle", "Saw", "Square", "Sample & Hold" }; }
inline juce::StringArray filterTypeNames(){ return { "Lowpass", "Highpass", "Bandpass" }; }

inline juce::StringArray modSourceNames()
{
    return { "None", "LFO 1", "LFO 2", "Env 2", "Env 3", "Velocity", "Key Track", "Mod Wheel" };
}

inline juce::StringArray modDestNames()
{
    return { "None",
             "Osc 1 Pitch", "Osc 2 Pitch", "Osc 3 Pitch", "All Pitch",
             "Osc 1 Level", "Osc 2 Level", "Osc 3 Level",
             "Osc 1 Pan",   "Osc 2 Pan",   "Osc 3 Pan",
             "Filter Cutoff", "Filter Resonance", "Amp Level",
             "Osc 1 PW", "Osc 2 PW", "Osc 3 PW" };
}

//==============================================================================
namespace ParamIDs
{
    inline juce::String osc  (int i, const char* p) { return "osc"  + juce::String (i + 1) + "_" + p; }
    inline juce::String env  (int i, const char* p) { return "env"  + juce::String (i + 1) + "_" + p; }
    inline juce::String lfo  (int i, const char* p) { return "lfo"  + juce::String (i + 1) + "_" + p; }
    inline juce::String slot (int i, const char* p) { return "mod"  + juce::String (i + 1) + "_" + p; }

    inline const juce::String filterType   { "filter_type" };
    inline const juce::String filterCutoff { "filter_cutoff" };
    inline const juce::String filterReso   { "filter_reso" };
    inline const juce::String master       { "master" };
    inline const juce::String voices       { "voices" };
    inline const juce::String bendUp       { "bend_up" };
    inline const juce::String bendDown     { "bend_down" };
}

//==============================================================================
inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const String& id, const String& name, NormalisableRange<float> range,
                               float def, const String& unit = {})
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
                                                           AudioParameterFloatAttributes().withLabel (unit)));
    };

    auto addChoice = [&layout] (const String& id, const String& name, const StringArray& items, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };

    // ---- Oscillators ------------------------------------------------------
    const int   defWave  [kNumOscs] = { 1, 1, 2 };
    const int   defOct   [kNumOscs] = { 0, 0, -1 };
    const float defFine  [kNumOscs] = { 0.0f, 7.0f, 0.0f };
    const float defLevel [kNumOscs] = { 0.7f, 0.5f, 0.3f };
    const float defPan   [kNumOscs] = { -0.2f, 0.2f, 0.0f };

    for (int i = 0; i < kNumOscs; ++i)
    {
        const String n = "Osc " + String (i + 1) + " ";
        addChoice (ParamIDs::osc (i, "wave"),   n + "Wave",     waveNames(), defWave[i]);
        addFloat  (ParamIDs::osc (i, "octave"), n + "Octave",   { -3.0f, 3.0f, 1.0f },      (float) defOct[i]);
        addFloat  (ParamIDs::osc (i, "semi"),   n + "Semitone", { -12.0f, 12.0f, 1.0f },    0.0f);
        addFloat  (ParamIDs::osc (i, "fine"),   n + "Fine",     { -100.0f, 100.0f, 0.1f },  defFine[i], "ct");
        addFloat  (ParamIDs::osc (i, "level"),  n + "Level",    { 0.0f, 1.0f, 0.001f },     defLevel[i]);
        addFloat  (ParamIDs::osc (i, "pan"),    n + "Pan",      { -1.0f, 1.0f, 0.001f },    defPan[i]);
        addFloat  (ParamIDs::osc (i, "pw"),     n + "Pulse Width", { 0.05f, 0.95f, 0.001f }, 0.5f);

        if (i == 0)   // hard-sync amount, Osc 2 is the sync master
            addFloat (ParamIDs::osc (0, "sync"), "Osc 1 Sync", { 0.0f, 1.0f, 0.001f }, 0.0f);

        if (i == 1)   // FM from a dedicated (silent) sine modulator
        {
            addFloat (ParamIDs::osc (1, "fm"), "Osc 2 FM", { 0.0f, 1.0f, 0.001f }, 0.0f);

            NormalisableRange<float> ratioRange (0.25f, 16.0f, 0.01f);
            ratioRange.setSkewForCentre (2.0f);
            addFloat (ParamIDs::osc (1, "fmratio"), "Osc 2 FM Ratio", ratioRange, 1.0f);
        }
    }

    // ---- Envelopes --------------------------------------------------------
    const NormalisableRange<float> timeRange { 0.001f, 10.0f, 0.0f, 0.3f };
    const float envDef[kNumEnvs][4] = { { 0.005f, 0.25f, 0.7f, 0.3f },    // Env 1 (amp)
                                        { 0.005f, 0.5f,  0.0f, 0.3f },    // Env 2
                                        { 0.05f,  0.5f,  0.5f, 0.5f } };  // Env 3
    for (int i = 0; i < kNumEnvs; ++i)
    {
        const String n = "Env " + String (i + 1) + " ";
        addFloat (ParamIDs::env (i, "attack"),  n + "Attack",  timeRange, envDef[i][0], "s");
        addFloat (ParamIDs::env (i, "decay"),   n + "Decay",   timeRange, envDef[i][1], "s");
        addFloat (ParamIDs::env (i, "sustain"), n + "Sustain", { 0.0f, 1.0f, 0.001f }, envDef[i][2]);
        addFloat (ParamIDs::env (i, "release"), n + "Release", timeRange, envDef[i][3], "s");
    }

    // ---- LFOs -------------------------------------------------------------
    for (int i = 0; i < kNumLfos; ++i)
    {
        const String n = "LFO " + String (i + 1) + " ";
        addChoice (ParamIDs::lfo (i, "shape"), n + "Shape", lfoShapeNames(), 0);
        addFloat  (ParamIDs::lfo (i, "rate"),  n + "Rate",  { 0.01f, 50.0f, 0.0f, 0.35f }, i == 0 ? 5.0f : 0.5f, "Hz");
    }

    // ---- Filter / master --------------------------------------------------
    addChoice (ParamIDs::filterType,   "Filter Type",      filterTypeNames(), 0);
    addFloat  (ParamIDs::filterCutoff, "Filter Cutoff",    { 20.0f, 20000.0f, 0.0f, 0.25f }, 2000.0f, "Hz");
    addFloat  (ParamIDs::filterReso,   "Filter Resonance", { 0.0f, 1.0f, 0.001f }, 0.2f);
    addFloat  (ParamIDs::master,       "Master",           { 0.0f, 1.0f, 0.001f }, 0.7f);

    // ---- Voices / pitch bend ----------------------------------------------
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::voices, 1 }, "Voices", 1, kMaxVoices, 8));
    addFloat (ParamIDs::bendUp,   "Bend Up",   { 0.0f, 24.0f, 1.0f }, 2.0f, "st");
    addFloat (ParamIDs::bendDown, "Bend Down", { 0.0f, 24.0f, 1.0f }, 2.0f, "st");

    // ---- Modulation matrix ------------------------------------------------
    for (int i = 0; i < kNumSlots; ++i)
    {
        const String n = "Mod " + String (i + 1) + " ";
        // Slot 1 is pre-wired as a demo: Env 2 -> Filter Cutoff
        const int   defSrc = (i == 0) ? (int) SrcEnv2   : (int) SrcNone;
        const int   defDst = (i == 0) ? (int) DstCutoff : (int) DstNone;
        const float defAmt = (i == 0) ? 0.4f : 0.0f;

        addChoice (ParamIDs::slot (i, "src"),    n + "Source",      modSourceNames(), defSrc);
        addChoice (ParamIDs::slot (i, "dst"),    n + "Destination", modDestNames(),   defDst);
        addFloat  (ParamIDs::slot (i, "amount"), n + "Amount",      { -1.0f, 1.0f, 0.001f }, defAmt);
    }

    return layout;
}

//==============================================================================
// Raw atomic pointers, cached once so voices can read parameters cheaply
struct ParamPointers
{
    struct Osc    { std::atomic<float> *wave, *octave, *semi, *fine, *level, *pan, *pw; };
    struct Env    { std::atomic<float> *attack, *decay, *sustain, *release; };
    struct Lfo    { std::atomic<float> *shape, *rate; };
    struct Slot   { std::atomic<float> *source, *dest, *amount; };

    std::array<Osc,  kNumOscs>  osc;
    std::array<Env,  kNumEnvs>  env;
    std::array<Lfo,  kNumLfos>  lfo;
    std::array<Slot, kNumSlots> slot;
    std::atomic<float> *filterType, *filterCutoff, *filterReso, *master;
    std::atomic<float> *voices, *bendUp, *bendDown, *syncAmount, *fmAmount, *fmRatio;

    explicit ParamPointers (juce::AudioProcessorValueTreeState& s)
    {
        auto get = [&s] (const juce::String& id)
        {
            auto* p = s.getRawParameterValue (id);
            jassert (p != nullptr);
            return p;
        };

        for (int i = 0; i < kNumOscs; ++i)
            osc[(size_t) i] = { get (ParamIDs::osc (i, "wave")),  get (ParamIDs::osc (i, "octave")),
                                get (ParamIDs::osc (i, "semi")),  get (ParamIDs::osc (i, "fine")),
                                get (ParamIDs::osc (i, "level")), get (ParamIDs::osc (i, "pan")),
                                get (ParamIDs::osc (i, "pw")) };

        for (int i = 0; i < kNumEnvs; ++i)
            env[(size_t) i] = { get (ParamIDs::env (i, "attack")),  get (ParamIDs::env (i, "decay")),
                                get (ParamIDs::env (i, "sustain")), get (ParamIDs::env (i, "release")) };

        for (int i = 0; i < kNumLfos; ++i)
            lfo[(size_t) i] = { get (ParamIDs::lfo (i, "shape")), get (ParamIDs::lfo (i, "rate")) };

        for (int i = 0; i < kNumSlots; ++i)
            slot[(size_t) i] = { get (ParamIDs::slot (i, "src")), get (ParamIDs::slot (i, "dst")),
                                 get (ParamIDs::slot (i, "amount")) };

        filterType   = get (ParamIDs::filterType);
        filterCutoff = get (ParamIDs::filterCutoff);
        filterReso   = get (ParamIDs::filterReso);
        master       = get (ParamIDs::master);
        voices       = get (ParamIDs::voices);
        bendUp       = get (ParamIDs::bendUp);
        bendDown     = get (ParamIDs::bendDown);
        syncAmount   = get (ParamIDs::osc (0, "sync"));
        fmAmount     = get (ParamIDs::osc (1, "fm"));
        fmRatio      = get (ParamIDs::osc (1, "fmratio"));
    }
};
