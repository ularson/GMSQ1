#pragma once

#include "PluginProcessor.h"

//==============================================================================
/** Rotary knob with a caption, bound to a parameter. */
class LabelledKnob : public juce::Component
{
public:
    LabelledKnob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID, const juce::String& text)
        : attachment (apvts, paramID, slider)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 58, 16);
        addAndMakeVisible (slider);

        label.setText (text, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (label);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (16));
        slider.setBounds (r);
    }

private:
    juce::Slider slider;
    juce::Label  label;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

//==============================================================================
/** Drop-down bound to a choice parameter. */
class ChoiceBox : public juce::Component
{
public:
    ChoiceBox (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID)
    {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (paramID)))
            box.addItemList (p->choices, 1);

        addAndMakeVisible (box);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, paramID, box);
    }

    void resized() override { box.setBounds (getLocalBounds()); }

private:
    juce::ComboBox box;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

//==============================================================================
/** Titled panel: optional drop-down on top, row of knobs below. */
class Panel : public juce::Component
{
public:
    Panel (juce::AudioProcessorValueTreeState& s, juce::String panelTitle)
        : apvts (s), title (std::move (panelTitle)) {}

    void addChoice (const juce::String& paramID)
    {
        choice = std::make_unique<ChoiceBox> (apvts, paramID);
        addAndMakeVisible (*choice);
    }

    /** Lay knobs out in a grid with this many columns (0 = a single row). */
    void setColumns (int numColumns) { columns = numColumns; }

    void addKnob (const juce::String& paramID, const juce::String& name)
    {
        auto* k = knobs.add (new LabelledKnob (apvts, paramID, name));
        addAndMakeVisible (k);
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colour (0xff22262e));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (juce::Colour (0xff3a4150));
        g.drawRoundedRectangle (b, 6.0f, 1.0f);

        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawText (title, getLocalBounds().removeFromTop (24).reduced (10, 0), juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8, 4);
        r.removeFromTop (22);

        if (choice != nullptr)
        {
            choice->setBounds (r.removeFromTop (24));
            r.removeFromTop (4);
        }

        if (! knobs.isEmpty())
        {
            const int cols = columns > 0 ? columns : knobs.size();
            const int rowsNeeded = (knobs.size() + cols - 1) / cols;
            const int cellW = r.getWidth() / cols;
            const int cellH = r.getHeight() / rowsNeeded;

            for (int i = 0; i < knobs.size(); ++i)
                knobs[i]->setBounds (r.getX() + (i % cols) * cellW,
                                     r.getY() + (i / cols) * cellH,
                                     cellW, cellH);
        }
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String title;
    std::unique_ptr<ChoiceBox> choice;
    juce::OwnedArray<LabelledKnob> knobs;
    int columns = 0;
};

//==============================================================================
/** The modulation matrix: one row per slot = Source -> Destination @ Amount. */
class MatrixPanel : public juce::Component
{
public:
    explicit MatrixPanel (juce::AudioProcessorValueTreeState& apvts)
    {
        for (int i = 0; i < kNumSlots; ++i)
        {
            auto* row = rows.add (new Row (apvts, i));
            addAndMakeVisible (row);
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colour (0xff22262e));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (juce::Colour (0xff3a4150));
        g.drawRoundedRectangle (b, 6.0f, 1.0f);

        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawText ("Modulation Matrix", getLocalBounds().removeFromTop (24).reduced (10, 0),
                    juce::Justification::centredLeft, true);

        g.setColour (juce::Colours::white.withAlpha (0.5f));
        auto h = getLocalBounds().reduced (8, 0);
        h.removeFromTop (24);
        auto hdr = h.removeFromTop (16);
        hdr.removeFromLeft (22);
        g.drawText ("Source",      hdr.removeFromLeft (176), juce::Justification::centredLeft, true);
        g.drawText ("Destination", hdr.removeFromLeft (196), juce::Justification::centredLeft, true);
        g.drawText ("Amount",      hdr,                      juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8, 4);
        r.removeFromTop (22 + 16);
        const int rowH = r.getHeight() / kNumSlots;
        for (auto* row : rows)
            row->setBounds (r.removeFromTop (rowH));
    }

private:
    struct Row : public juce::Component
    {
        Row (juce::AudioProcessorValueTreeState& apvts, int i)
            : src (apvts, ParamIDs::slot (i, "src")),
              dst (apvts, ParamIDs::slot (i, "dst")),
              attachment (apvts, ParamIDs::slot (i, "amount"), amount)
        {
            amount.setSliderStyle (juce::Slider::LinearHorizontal);
            amount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);

            index.setText (juce::String (i + 1), juce::dontSendNotification);
            index.setJustificationType (juce::Justification::centred);

            addAndMakeVisible (index);
            addAndMakeVisible (src);
            addAndMakeVisible (dst);
            addAndMakeVisible (amount);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (0, 1);
            index.setBounds  (r.removeFromLeft (22));
            src.setBounds    (r.removeFromLeft (170));
            r.removeFromLeft (6);
            dst.setBounds    (r.removeFromLeft (190));
            r.removeFromLeft (6);
            amount.setBounds (r);
        }

        ChoiceBox    src, dst;
        juce::Slider amount;
        juce::Label  index;
        juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    };

    juce::OwnedArray<Row> rows;
};

//==============================================================================
class TriSynthEditor : public juce::AudioProcessorEditor
{
public:
    explicit TriSynthEditor (TriSynthProcessor&);
    ~TriSynthEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    TriSynthProcessor& proc;
    juce::LookAndFeel_V4 laf;

    juce::OwnedArray<Panel> oscPanels, envPanels, lfoPanels;
    Panel filterPanel, outputPanel;
    MatrixPanel matrixPanel;
    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TriSynthEditor)
};
