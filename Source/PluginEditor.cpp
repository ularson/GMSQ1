#include "PluginEditor.h"

GmSq1Editor::GmSq1Editor (GmSq1Processor& p)
    : juce::AudioProcessorEditor (&p),
      proc (p),
      filterPanel (p.apvts, "Filter"),
      outputPanel (p.apvts, "Output"),
      arpPanel (p.apvts, "Arpeggiator"),
      matrixPanel (p.apvts)
{
    setLookAndFeel (&laf);

    // ---- Oscillators ----------------------------------------------------------
    for (int i = 0; i < kNumOscs; ++i)
    {
        auto* panel = oscPanels.add (new Panel (proc.apvts, "Oscillator " + juce::String (i + 1)));
        panel->setAccent (Accent::oscillators);
        panel->setColumns (4);
        panel->addToggle (ParamIDs::osc (i, "mute"), "Mute");
        panel->addChoice (ParamIDs::osc (i, "wave"));
        panel->addKnob (ParamIDs::osc (i, "octave"), "Oct");
        panel->addKnob (ParamIDs::osc (i, "semi"),   "Semi");
        panel->addKnob (ParamIDs::osc (i, "fine"),   "Fine");
        panel->addKnob (ParamIDs::osc (i, "level"),  "Level");
        panel->addKnob (ParamIDs::osc (i, "pan"),    "Pan");
        panel->addKnob (ParamIDs::osc (i, "pw"),     "PW");

        if (i == 0)
            panel->addKnob (ParamIDs::osc (0, "sync"), "Sync");   // Osc 1 is the sync master of Osc 2

        if (i == 1)
        {
            panel->addKnob (ParamIDs::osc (1, "fm"),      "FM");
            panel->addKnob (ParamIDs::osc (1, "fmratio"), "FM Ratio");
        }

        addAndMakeVisible (panel);
    }

    // ---- Envelopes: 1 = filter, 2 = mod, 3 = amp ---------------------------------
    const char* envNames[kNumEnvs] = { "Envelope 1 (Filter)", "Envelope 2 (Mod)", "Envelope 3 (Amp)" };
    for (int i = 0; i < kNumEnvs; ++i)
    {
        auto* panel = envPanels.add (new Panel (proc.apvts, envNames[i]));
        panel->setAccent (Accent::envelopes);
        panel->addKnob (ParamIDs::env (i, "attack"),  "A");
        panel->addKnob (ParamIDs::env (i, "decay"),   "D");
        panel->addKnob (ParamIDs::env (i, "sustain"), "S");
        panel->addKnob (ParamIDs::env (i, "release"), "R");
        addAndMakeVisible (panel);
    }

    // ---- LFOs: drop-downs stacked on the left, Rate and Gain knobs on the right -----------
    for (int i = 0; i < kNumLfos; ++i)
    {
        auto* panel = lfoPanels.add (new Panel (proc.apvts, "LFO " + juce::String (i + 1)));
        panel->setAccent (Accent::lfo);
        panel->setChoiceColumn (124);
        panel->addToggle (ParamIDs::lfo (i, "reset"), "Reset");   // restart the LFO on every note
        panel->addChoice (ParamIDs::lfo (i, "shape"));
        panel->addChoice (ParamIDs::lfo (i, "src"));              // No source / Mod wheel (scales the Gain)
        panel->addChoice (ParamIDs::lfo (i, "dst"));              // Pitch / Filter cutoff / Pulse width
        panel->addKnob (ParamIDs::lfo (i, "rate"), "Rate");
        panel->addKnob (ParamIDs::lfo (i, "gain"), "Gain");
        addAndMakeVisible (panel);
    }

    // ---- Filter: type + slope, cutoff, resonance, envelope amount (Env 1), key follow ------
    filterPanel.setAccent (Accent::filter);
    filterPanel.addChoice (ParamIDs::filterType);
    filterPanel.addChoice (ParamIDs::filterSlope);
    filterPanel.addKnob (ParamIDs::filterCutoff, "Cutoff");
    filterPanel.addKnob (ParamIDs::filterReso,   "Reso");
    filterPanel.addKnob (ParamIDs::filterEnv,    "Env Amt");
    filterPanel.addKnob (ParamIDs::filterKey,    "Key");
    addAndMakeVisible (filterPanel);

    // ---- Arpeggiator -------------------------------------------------------------------
    arpPanel.setAccent (Accent::arpeggiator);
    arpPanel.addToggle (ParamIDs::arpOn,   "On");
    arpPanel.addToggle (ParamIDs::arpSync, "Host Sync");
    arpPanel.addChoice (ParamIDs::arpMode);
    arpPanel.addChoice (ParamIDs::arpRate);
    arpPanel.addKnob (ParamIDs::arpOctaves, "Octaves");
    arpPanel.addKnob (ParamIDs::arpGate,    "Gate");
    arpPanel.addKnob (ParamIDs::arpTempo,   "Tempo");
    addAndMakeVisible (arpPanel);

    // ---- Output: master, voices, detune, glide, pitch bend; Mono / Legato switches ----
    outputPanel.setAccent (Accent::output);
    outputPanel.addToggle (ParamIDs::legato, "Legato");
    outputPanel.addToggle (ParamIDs::mono,   "Mono");
    outputPanel.addKnob (ParamIDs::master,   "Master");
    outputPanel.addKnob (ParamIDs::voices,   "Voices");         // with Mono on: number of unison voices
    outputPanel.addKnob (ParamIDs::detune,   "Detune");         // spread of the unison voices
    outputPanel.addKnob (ParamIDs::glide,    "Glide");
    outputPanel.addKnob (ParamIDs::bendUp,   "Bend Up");
    outputPanel.addKnob (ParamIDs::bendDown, "Bend Down");
    addAndMakeVisible (outputPanel);

    addAndMakeVisible (matrixPanel);

    setSize (Ui::kWindowW, Ui::kWindowH);
}

GmSq1Editor::~GmSq1Editor()
{
    setLookAndFeel (nullptr);
}

void GmSq1Editor::paint (juce::Graphics& g)
{
    g.fillAll (laf.theme().windowBg);
}

void GmSq1Editor::resized()
{
    using namespace Ui;

    auto r = getLocalBounds().reduced (kMargin);

    auto layoutRow = [] (juce::Rectangle<int> row, auto& panels)
    {
        const int w = row.getWidth() / panels.size();
        for (auto* p : panels)
            p->setBounds (row.removeFromLeft (w).reduced (kPanelGap));
    };

    layoutRow (r.removeFromTop (kOscH), oscPanels);
    layoutRow (r.removeFromTop (kEnvH), envPanels);

    // LFO 1 | LFO 2 | Filter (the filter is exactly as wide as its four knobs)
    auto row = r.removeFromTop (kRow3H);
    const int filterW = 4 * kKnobW + 2 * kPadX + 2 * kPanelGap;
    const int lfoW = (row.getWidth() - filterW) / 2;
    lfoPanels[0]->setBounds (row.removeFromLeft (lfoW).reduced (kPanelGap));
    lfoPanels[1]->setBounds (row.removeFromLeft (lfoW).reduced (kPanelGap));
    filterPanel.setBounds   (row.reduced (kPanelGap));

    // Modulation matrix: left half. Arpeggiator over Output: right half.
    matrixPanel.setBounds (r.removeFromLeft (r.getWidth() / 2).reduced (kPanelGap));
    arpPanel.setBounds    (r.removeFromTop (r.getHeight() / 2).reduced (kPanelGap));
    outputPanel.setBounds (r.reduced (kPanelGap));
}
