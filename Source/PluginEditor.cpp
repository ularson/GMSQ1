#include "PluginEditor.h"

TriSynthEditor::TriSynthEditor (TriSynthProcessor& p)
    : juce::AudioProcessorEditor (&p),
      proc (p),
      filterPanel (p.apvts, "Filter"),
      outputPanel (p.apvts, "Output"),
      matrixPanel (p.apvts),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    laf.setColourScheme (juce::LookAndFeel_V4::getMidnightColourScheme());
    setLookAndFeel (&laf);

    // ---- Oscillators ----------------------------------------------------------
    for (int i = 0; i < kNumOscs; ++i)
    {
        auto* panel = oscPanels.add (new Panel (proc.apvts, "Oscillator " + juce::String (i + 1)));
        panel->setColumns (4);
        panel->addChoice (ParamIDs::osc (i, "wave"));
        panel->addKnob (ParamIDs::osc (i, "octave"), "Oct");
        panel->addKnob (ParamIDs::osc (i, "semi"),   "Semi");
        panel->addKnob (ParamIDs::osc (i, "fine"),   "Fine");
        panel->addKnob (ParamIDs::osc (i, "level"),  "Level");
        panel->addKnob (ParamIDs::osc (i, "pan"),    "Pan");
        panel->addKnob (ParamIDs::osc (i, "pw"),     "PW");

        if (i == 0)
            panel->addKnob (ParamIDs::osc (0, "sync"), "Sync");

        if (i == 1)
        {
            panel->addKnob (ParamIDs::osc (1, "fm"),      "FM");
            panel->addKnob (ParamIDs::osc (1, "fmratio"), "FM Ratio");
        }

        addAndMakeVisible (panel);
    }

    // ---- Envelopes ------------------------------------------------------------
    const char* envNames[kNumEnvs] = { "Envelope 1 (Amp)", "Envelope 2 (Mod)", "Envelope 3 (Mod)" };
    for (int i = 0; i < kNumEnvs; ++i)
    {
        auto* panel = envPanels.add (new Panel (proc.apvts, envNames[i]));
        panel->addKnob (ParamIDs::env (i, "attack"),  "A");
        panel->addKnob (ParamIDs::env (i, "decay"),   "D");
        panel->addKnob (ParamIDs::env (i, "sustain"), "S");
        panel->addKnob (ParamIDs::env (i, "release"), "R");
        addAndMakeVisible (panel);
    }

    // ---- LFOs -----------------------------------------------------------------
    for (int i = 0; i < kNumLfos; ++i)
    {
        auto* panel = lfoPanels.add (new Panel (proc.apvts, "LFO " + juce::String (i + 1)));
        panel->addChoice (ParamIDs::lfo (i, "shape"));
        panel->addKnob (ParamIDs::lfo (i, "rate"), "Rate");
        addAndMakeVisible (panel);
    }

    // ---- Filter ---------------------------------------------------------------------
    filterPanel.addChoice (ParamIDs::filterType);
    filterPanel.addKnob (ParamIDs::filterCutoff, "Cutoff");
    filterPanel.addKnob (ParamIDs::filterReso,   "Reso");
    addAndMakeVisible (filterPanel);

    // ---- Output: master, voices, pitch bend -------------------------------------------
    outputPanel.addKnob (ParamIDs::master,   "Master");
    outputPanel.addKnob (ParamIDs::voices,   "Voices");
    outputPanel.addKnob (ParamIDs::bendUp,   "Bend Up");
    outputPanel.addKnob (ParamIDs::bendDown, "Bend Down");
    addAndMakeVisible (outputPanel);

    addAndMakeVisible (matrixPanel);
    addAndMakeVisible (keyboard);

    setSize (1000, 850);
}

TriSynthEditor::~TriSynthEditor()
{
    setLookAndFeel (nullptr);
}

void TriSynthEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff171a20));
}

void TriSynthEditor::resized()
{
    auto r = getLocalBounds().reduced (8);

    keyboard.setBounds (r.removeFromBottom (64));
    r.removeFromBottom (6);

    matrixPanel.setBounds (r.removeFromBottom (250));
    r.removeFromBottom (6);

    auto layoutRow = [] (juce::Rectangle<int> row, auto& panels)
    {
        const int w = row.getWidth() / panels.size();
        for (auto* p : panels)
            p->setBounds (row.removeFromLeft (w).reduced (3));
    };

    layoutRow (r.removeFromTop (215), oscPanels);   // two rows of knobs
    r.removeFromTop (6);
    layoutRow (r.removeFromTop (140), envPanels);
    r.removeFromTop (6);

    // bottom row: LFO 1 | LFO 2 | Filter | Output
    auto row = r;
    const int total = row.getWidth();
    lfoPanels[0]->setBounds (row.removeFromLeft (total * 18 / 100).reduced (3));
    lfoPanels[1]->setBounds (row.removeFromLeft (total * 18 / 100).reduced (3));
    filterPanel.setBounds   (row.removeFromLeft (total * 24 / 100).reduced (3));
    outputPanel.setBounds   (row.reduced (3));
}
