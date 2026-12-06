#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

//==============================================================================
// Engine dimensions
constexpr int kNumOscs   = 3;
constexpr int kNumEnvs   = 3;
constexpr int kNumLfos   = 2;
constexpr int kMaxVoices = 32;   // upper limit of the "Voices" parameter

// Envelope roles (indices into the voice's envelope array)
constexpr int kFilterEnv = 0;    // Env 1: filter contour, also a modulation matrix source
constexpr int kModEnv    = 1;    // Env 2: free modulation matrix source
constexpr int kAmpEnv    = 2;    // Env 3: amplitude

//==============================================================================
// Modulation matrix: a table with one cell per (destination row, source column).
// The order here MUST match modSourceNames() / modDestNames() below.
enum ModSource
{
    SrcEnv1 = 0,
    SrcEnv2,
    SrcLfo1,
    SrcLfo2,
    SrcVelocity,
    SrcKeyTrack,
    SrcModWheel,
    NumSources
};

enum ModDest
{
    DstOsc1Pitch = 0, DstOsc2Pitch, DstOsc3Pitch,   // keep these three consecutive
    DstOsc1PW, DstOsc2PW, DstOsc3PW,                // keep these three consecutive
    DstOsc1Level, DstOsc2Level, DstOsc3Level,       // keep these three consecutive
    DstCutoff,
    DstResonance,
    DstAmp,
    NumDests
};

// How much a modulation amount of +1.0 (= 100 %) moves each destination
constexpr float kPitchModSemitones = 24.0f;  // +/- 2 octaves
constexpr float kCutoffModOctaves  = 5.0f;   // +/- 5 octaves
constexpr float kPwModRange        = 0.45f;  // +/- 0.45 pulse width
constexpr float kLfoPitchSemitones = 12.0f;  // LFO Gain of 1.0 -> +/- 12 semitones when the destination is Pitch
constexpr float kLfoCutoffOctaves  = 5.0f;   // ... +/- 5 octaves for Filter cutoff (Pulse width: +/- kPwModRange)
constexpr float kFilterEnvOctaves  = 6.0f;   // filter "Env Amt" of 1.0 sweeps up to +6 octaves

//==============================================================================
/** Shows at most 3 decimals and drops trailing zeros: 0.7000001 -> "0.7", 2000.0 -> "2000" */
inline juce::String formatValue (float v)
{
    auto s = juce::String (v, 3);

    if (s.containsChar ('.'))
        s = s.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");

    if (s == "-0")
        s = "0";

    return s;
}

inline juce::StringArray waveNames()
{
    return { "Sine", "Saw", "Square", "Triangle", "Pulse", "Noise",
             "Sine B", "Saw B", "Square B", "Triangle B", "Pulse B", "Noise B" };
}

inline juce::StringArray lfoShapeNames()   { return { "Sine", "Triangle", "Saw", "Square", "Sample & Hold", "Random" }; }
inline juce::StringArray lfoSourceNames() { return { "No source", "Mod wheel" }; }
inline juce::StringArray lfoDestNames()   { return { "Pitch", "Filter cutoff", "Pulse width" }; }
inline juce::StringArray filterTypeNames() { return { "Lowpass", "Highpass", "Bandpass" }; }
inline juce::StringArray filterSlopeNames(){ return { "12 dB", "24 dB" }; }
inline juce::StringArray arpModeNames()    { return { "Up", "Down", "Sample & Hold", "Random" }; }
inline juce::StringArray arpRateNames()    { return { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }; }

/** Step length in quarter notes for each entry of arpRateNames() */
inline float arpRateBeats (int index)
{
    static const float beats[] = { 1.0f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f };
    return beats[juce::jlimit (0, 5, index)];
}

inline juce::StringArray modSourceNames()
{
    return { "Env 1", "Env 2", "LFO 1", "LFO 2", "Vel", "Key", "Mod" };
}

inline juce::StringArray modDestNames()
{
    return { "Osc 1 Pitch", "Osc 2 Pitch", "Osc 3 Pitch",
             "Osc 1 PW",    "Osc 2 PW",    "Osc 3 PW",
             "Osc 1 Level", "Osc 2 Level", "Osc 3 Level",
             "Cutoff", "Resonance", "Amp Level" };
}

//==============================================================================
namespace ParamIDs
{
    inline juce::String osc  (int i, const char* p) { return "osc"  + juce::String (i + 1) + "_" + p; }
    inline juce::String env  (int i, const char* p) { return "env"  + juce::String (i + 1) + "_" + p; }
    inline juce::String lfo  (int i, const char* p) { return "lfo"  + juce::String (i + 1) + "_" + p; }

    /** Parameter number of each matrix row. These are the row numbers from before "All Pitch" and
        the Pan rows were removed, so matrix settings saved earlier still load into the right cells. */
    inline constexpr int modDestParamIndex[] = { 0, 1, 2, 4, 5, 6, 7, 8, 9, 13, 14, 15 };

    /** One matrix cell: destination row `dest`, source column `src`. */
    inline juce::String mod  (int dest, int src)
    {
        return "mod_d" + juce::String (modDestParamIndex[dest]) + "_s" + juce::String (src);
    }

    inline const juce::String filterType   { "filter_type" };
    inline const juce::String filterSlope  { "filter_slope" };
    inline const juce::String filterCutoff { "filter_cutoff" };
    inline const juce::String filterReso   { "filter_reso" };
    inline const juce::String filterEnv    { "filter_env" };
    inline const juce::String filterKey    { "filter_key" };
    inline const juce::String master       { "master" };
    inline const juce::String voices       { "voices" };
    inline const juce::String bendUp       { "bend_up" };
    inline const juce::String bendDown     { "bend_down" };
    inline const juce::String mono         { "mono" };
    inline const juce::String legato       { "legato" };
    inline const juce::String glide        { "glide" };
    inline const juce::String detune       { "unison_detune" };

    inline const juce::String arpOn        { "arp_on" };
    inline const juce::String arpMode      { "arp_mode" };
    inline const juce::String arpOctaves   { "arp_octaves" };
    inline const juce::String arpRate      { "arp_rate" };
    inline const juce::String arpGate      { "arp_gate" };
    inline const juce::String arpTempo     { "arp_tempo" };
    inline const juce::String arpSync      { "arp_sync" };
}

//==============================================================================
inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    // every float shows at most 3 decimals
    auto addFloat = [&layout] (const String& id, const String& name, NormalisableRange<float> range,
                               float def, const String& unit = {})
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
                        AudioParameterFloatAttributes().withLabel (unit)
                                                       .withStringFromValueFunction ([] (float v, int) { return formatValue (v); })));
    };

    // matrix cells are stored as -1..1 but shown as -100..100 (%)
    auto addPercent = [&layout] (const String& id, const String& name)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                        NormalisableRange<float> { -1.0f, 1.0f, 0.001f }, 0.0f,
                        AudioParameterFloatAttributes()
                            .withStringFromValueFunction ([] (float v, int) { return formatValue (v * 100.0f); })
                            .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 100.0f; })));
    };

    auto addChoice = [&layout] (const String& id, const String& name, const StringArray& items, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };

    auto addBool = [&layout] (const String& id, const String& name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };

    // ---- Oscillators ------------------------------------------------------
    const int   defWave  [kNumOscs] = { 1, 1, 1 };            // all Saw
    const int   defOct   [kNumOscs] = { 0, 0, -1 };
    const float defFine  [kNumOscs] = { 0.5f, -0.5f, 0.0f };   // cents
    const float defLevel [kNumOscs] = { 0.7f, 0.7f, 0.7f };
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
        addBool   (ParamIDs::osc (i, "mute"),   n + "Mute", false);

        if (i == 0)   // hard-sync amount, Osc 1 is the sync master of Osc 2
            addFloat (ParamIDs::osc (0, "sync"), "Sync (Osc 1 master, Osc 2 slave)", { 0.0f, 1.0f, 0.001f }, 0.0f);

        if (i == 1)   // FM from a dedicated (silent) sine modulator
        {
            addFloat (ParamIDs::osc (1, "fm"), "Osc 2 FM", { 0.0f, 1.0f, 0.001f }, 0.0f);

            NormalisableRange<float> ratioRange (0.25f, 16.0f, 0.01f);
            ratioRange.setSkewForCentre (2.0f);
            addFloat (ParamIDs::osc (1, "fmratio"), "Osc 2 FM Ratio", ratioRange, 1.0f);
        }
    }

    // ---- Envelopes: 1 = filter, 2 = mod, 3 = amp ----------------------------------
    const NormalisableRange<float> timeRange { 0.001f, 10.0f, 0.0f, 0.3f };
    const float envDef[kNumEnvs][4] = { { 0.005f, 0.5f,  0.0f, 0.3f },    // Env 1 (filter)
                                        { 0.05f,  0.5f,  0.5f, 0.5f },    // Env 2 (mod)
                                        { 0.005f, 0.25f, 0.7f, 0.3f } };  // Env 3 (amp)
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

        // direct routing: LFO x Gain (x Mod wheel, if chosen as the source) -> destination
        NormalisableRange<float> gainRange (0.0f, 1.0f, 0.001f);
        gainRange.setSkewForCentre (0.2f);                       // fine control for subtle vibrato
        addFloat  (ParamIDs::lfo (i, "gain"),  n + "Gain",  gainRange, i == 0 ? 0.2f : 0.0f);   // LFO 1: vibrato from the mod wheel
        addBool   (ParamIDs::lfo (i, "reset"), n + "Reset", true);   // restart the LFO on every note
        addChoice (ParamIDs::lfo (i, "src"),   n + "Source",      lfoSourceNames(), i == 0 ? 1 : 0);   // LFO 1: Mod wheel
        addChoice (ParamIDs::lfo (i, "dst"),   n + "Destination", lfoDestNames(),   0);
    }

    // ---- Filter -------------------------------------------------------------
    addChoice (ParamIDs::filterType,   "Filter Type",      filterTypeNames(),  0);
    addChoice (ParamIDs::filterSlope,  "Filter Slope",     filterSlopeNames(), 1);   // 24 dB, Moog-style
    addFloat  (ParamIDs::filterCutoff, "Filter Cutoff",    { 20.0f, 20000.0f, 0.0f, 0.25f }, 20000.0f, "Hz");
    addFloat  (ParamIDs::filterReso,   "Filter Resonance", { 0.0f, 1.0f, 0.001f }, 0.0f);
    addFloat  (ParamIDs::filterEnv,    "Filter Env Amount (Env 1)", { -1.0f, 1.0f, 0.001f }, 0.0f);
    addFloat  (ParamIDs::filterKey,    "Filter Key Follow", { 0.0f, 1.0f, 0.001f }, 0.0f);

    // ---- Output / voices / pitch bend / mono ---------------------------------------
    addFloat  (ParamIDs::master,       "Master",           { 0.0f, 1.0f, 0.001f }, 0.7f);
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::voices, 1 }, "Voices", 1, kMaxVoices, 16));
    addFloat  (ParamIDs::bendUp,   "Bend Up",   { 0.0f, 24.0f, 1.0f }, 2.0f, "st");
    addFloat  (ParamIDs::bendDown, "Bend Down", { 0.0f, 24.0f, 1.0f }, 2.0f, "st");
    addBool   (ParamIDs::mono,   "Mono",   false);
    addBool   (ParamIDs::legato, "Legato", false);
    addFloat  (ParamIDs::glide,  "Glide",  { 0.0f, 2.0f, 0.001f, 0.4f }, 0.0f, "s");
    addFloat  (ParamIDs::detune, "Mono Unison Detune", { 0.0f, 50.0f, 0.1f }, 10.0f, "ct");

    // ---- Arpeggiator ------------------------------------------------------
    addBool   (ParamIDs::arpOn, "Arp On", false);
    addChoice (ParamIDs::arpMode, "Arp Mode", arpModeNames(), 0);
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::arpOctaves, 1 }, "Arp Octaves", 1, 4, 1));
    addChoice (ParamIDs::arpRate, "Arp Rate", arpRateNames(), 3);
    addFloat  (ParamIDs::arpGate,  "Arp Gate",  { 0.05f, 1.0f, 0.001f }, 0.6f);
    addFloat  (ParamIDs::arpTempo, "Arp Tempo", { 40.0f, 240.0f, 0.1f }, 120.0f, "BPM");
    addBool   (ParamIDs::arpSync, "Arp Host Sync", true);

    // ---- Modulation matrix: every cell is its own parameter, default 0 -------------------
    const auto srcNames = modSourceNames();
    const auto dstNames = modDestNames();
    for (int d = 0; d < NumDests; ++d)
        for (int s = 0; s < NumSources; ++s)
            addPercent (ParamIDs::mod (d, s), "Mod " + dstNames[d] + " <- " + srcNames[s]);

    return layout;
}

//==============================================================================
// Raw atomic pointers, cached once so voices can read parameters cheaply
struct ParamPointers
{
    struct Osc  { std::atomic<float> *wave, *octave, *semi, *fine, *level, *pan, *pw, *mute; };
    struct Env  { std::atomic<float> *attack, *decay, *sustain, *release; };
    struct Lfo  { std::atomic<float> *shape, *rate, *gain, *reset, *src, *dst; };

    std::array<Osc, kNumOscs> osc;
    std::array<Env, kNumEnvs> env;
    std::array<Lfo, kNumLfos> lfo;
    std::array<std::array<std::atomic<float>*, NumSources>, NumDests> mod;

    std::atomic<float> *filterType, *filterSlope, *filterCutoff, *filterReso, *filterEnv, *filterKey, *master;
    std::atomic<float> *voices, *bendUp, *bendDown, *mono, *legato, *glide, *detune;
    std::atomic<float> *syncAmount, *fmAmount, *fmRatio;
    std::atomic<float> *arpOn, *arpMode, *arpOctaves, *arpRate, *arpGate, *arpTempo, *arpSync;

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
                                get (ParamIDs::osc (i, "pw")),    get (ParamIDs::osc (i, "mute")) };

        for (int i = 0; i < kNumEnvs; ++i)
            env[(size_t) i] = { get (ParamIDs::env (i, "attack")),  get (ParamIDs::env (i, "decay")),
                                get (ParamIDs::env (i, "sustain")), get (ParamIDs::env (i, "release")) };

        for (int i = 0; i < kNumLfos; ++i)
            lfo[(size_t) i] = { get (ParamIDs::lfo (i, "shape")), get (ParamIDs::lfo (i, "rate")),
                                get (ParamIDs::lfo (i, "gain")),  get (ParamIDs::lfo (i, "reset")),
                                get (ParamIDs::lfo (i, "src")),   get (ParamIDs::lfo (i, "dst")) };

        for (int d = 0; d < NumDests; ++d)
            for (int src = 0; src < NumSources; ++src)
                mod[(size_t) d][(size_t) src] = get (ParamIDs::mod (d, src));

        filterType   = get (ParamIDs::filterType);
        filterSlope  = get (ParamIDs::filterSlope);
        filterCutoff = get (ParamIDs::filterCutoff);
        filterReso   = get (ParamIDs::filterReso);
        filterEnv    = get (ParamIDs::filterEnv);
        filterKey    = get (ParamIDs::filterKey);
        master       = get (ParamIDs::master);

        voices       = get (ParamIDs::voices);
        bendUp       = get (ParamIDs::bendUp);
        bendDown     = get (ParamIDs::bendDown);
        mono         = get (ParamIDs::mono);
        legato       = get (ParamIDs::legato);
        glide        = get (ParamIDs::glide);
        detune       = get (ParamIDs::detune);

        syncAmount   = get (ParamIDs::osc (0, "sync"));
        fmAmount     = get (ParamIDs::osc (1, "fm"));
        fmRatio      = get (ParamIDs::osc (1, "fmratio"));

        arpOn        = get (ParamIDs::arpOn);
        arpMode      = get (ParamIDs::arpMode);
        arpOctaves   = get (ParamIDs::arpOctaves);
        arpRate      = get (ParamIDs::arpRate);
        arpGate      = get (ParamIDs::arpGate);
        arpTempo     = get (ParamIDs::arpTempo);
        arpSync      = get (ParamIDs::arpSync);
    }
};
