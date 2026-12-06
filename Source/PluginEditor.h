#pragma once

#include "PluginProcessor.h"
#include "SynthLookAndFeel.h"

//==============================================================================
/** Layout metrics (pixels). Everything in the editor is sized from these. */
namespace Ui
{
    constexpr int kKnobW = 62, kKnobH = 71;       // one knob: caption 14 + dial 43 + value 14
    constexpr int kLabelH = 14, kValueH = 14;
    constexpr int kPadX = 6, kPadY = 3;           // inside a panel
    constexpr int kTitleH = 20;
    constexpr int kComboH = 20, kComboGap = 3;
    constexpr int kPanelGap = 2;                  // each panel is inset by this much, so panels are 4 px apart
    constexpr int kMargin = 6;                    // around the whole editor

    constexpr int kMatrixHeaderH = 16, kCellH = 18, kMatrixLabelW = 80;

    constexpr int panelHeight (int content) { return 2 * kPanelGap + 2 * kPadY + kTitleH + content; }

    constexpr int kOscH    = panelHeight (kComboH + kComboGap + 2 * kKnobH);   // combo + two rows of knobs
    constexpr int kEnvH    = panelHeight (kKnobH);
    constexpr int kRow3H   = panelHeight (kComboH + kComboGap + kKnobH);       // LFOs + filter
    constexpr int kMatrixH = panelHeight (kMatrixHeaderH + NumDests * kCellH);

    constexpr int kWindowW = 812;                                              // 800 px of panels + margins
    constexpr int kWindowH = 2 * kMargin + kOscH + kEnvH + kRow3H + kMatrixH;
}

/** Knob accent colours (the value arc), one per section. */
namespace Accent
{
    const juce::Colour oscillators { 0xff54c8f5 };   // light blue
    const juce::Colour envelopes   { 0xfff5cf47 };   // yellow
    const juce::Colour lfo         { 0xfff2894a };   // orange
    const juce::Colour filter      { 0xff7fe08f };   // light green
    const juce::Colour arpeggiator { 0xfff070c0 };   // pink
    const juce::Colour output      { 0xffa17df5 };   // purple
}

//==============================================================================
/** Double-clicking the slider resets it to the parameter's default value. */
inline void setDoubleClickToDefault (juce::AudioProcessorValueTreeState& apvts,
                                     const juce::String& paramID, juce::Slider& slider)
{
    if (auto* p = apvts.getParameter (paramID))
        slider.setDoubleClickReturnValue (true, apvts.getParameterRange (paramID)
                                                     .convertFrom0to1 (p->getDefaultValue()));
}

//==============================================================================
/** Slider for the knobs. The number under the knob always gets the small value font, no matter which
    look and feel happened to create the value box (JUCE re-creates it whenever the look changes). */
class KnobSlider : public juce::Slider
{
public:
    void lookAndFeelChanged() override
    {
        juce::Slider::lookAndFeelChanged();
        applyValueFont();
    }

    void applyValueFont()
    {
        for (auto* child : getChildren())
            if (auto* box = dynamic_cast<juce::Label*> (child))
                box->setFont (juce::Font (juce::FontOptions (kKnobValueFontSize)));
    }
};

/** Rotary knob with a caption, bound to a parameter. */
class LabelledKnob : public juce::Component
{
public:
    LabelledKnob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID, const juce::String& text)
        : attachment (apvts, paramID, slider)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 48, Ui::kValueH);

        // no border (and no box) around the value; set on the slider itself so it can't be missed
        slider.setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);

        setDoubleClickToDefault (apvts, paramID, slider);
        addAndMakeVisible (slider);
        slider.applyValueFont();

        label.setText (text, juce::dontSendNotification);
        label.setFont (juce::Font (juce::FontOptions (kUiFontSize)));
        label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (label);
    }

    /** Colour of the value arc around the knob. */
    void setAccent (juce::Colour colour) { slider.setColour (juce::Slider::rotarySliderFillColourId, colour); }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (Ui::kLabelH));
        slider.setBounds (r);
    }

private:
    KnobSlider   slider;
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
/** Titled panel. Layout, top to bottom:
      - title row (toggles such as "Mute" sit at its right end)
      - a row of drop-downs (or a column of them on the left, see setChoiceColumn)
      - the knobs, in a single row or in a grid (setColumns) */
class Panel : public juce::Component
{
public:
    Panel (juce::AudioProcessorValueTreeState& s, juce::String panelTitle)
        : apvts (s), title (std::move (panelTitle)) {}

    void addChoice (const juce::String& paramID)
    {
        auto* c = choices.add (new ChoiceBox (apvts, paramID));
        addAndMakeVisible (c);
    }

    void addToggle (const juce::String& paramID, const juce::String& text)
    {
        auto* t = toggles.add (new Toggle (apvts, paramID, text));
        addAndMakeVisible (t->button);
    }

    void addKnob (const juce::String& paramID, const juce::String& name)
    {
        auto* k = knobs.add (new LabelledKnob (apvts, paramID, name));
        if (hasAccent)
            k->setAccent (accent);
        addAndMakeVisible (k);
    }

    /** Value-arc colour for all the knobs of this panel. */
    void setAccent (juce::Colour colour)
    {
        accent = colour;
        hasAccent = true;
        for (auto* k : knobs)
            k->setAccent (colour);
    }

    /** Lay knobs out in a grid with this many columns (0 = a single row). */
    void setColumns (int numColumns) { columns = numColumns; }

    /** Stack the drop-downs in a column of this width on the left, with the knobs to the right of it. */
    void setChoiceColumn (int width) { choiceColumnWidth = width; }

    /** Limit how wide a drop-down in the row may get (0 = share the full width). */
    void setMaxChoiceWidth (int width) { maxChoiceWidth = width; }

    void paint (juce::Graphics& g) override
    {
        const auto& t = themeFor (*this);

        auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (t.panelBg);
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (t.panelBorder);
        g.drawRoundedRectangle (b, 4.0f, 1.0f);

        g.setColour (t.title);
        g.setFont (kUiFontSize);
        g.drawText (title, getLocalBounds().removeFromTop (Ui::kTitleH + Ui::kPadY).reduced (8, 0),
                    juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        using namespace Ui;
        auto r = getLocalBounds().reduced (kPadX, kPadY);

        auto titleRow = r.removeFromTop (kTitleH);
        for (int i = toggles.size(); --i >= 0;)
            toggles[i]->button.setBounds (titleRow.removeFromRight (toggles[i]->width));

        if (! choices.isEmpty())
        {
            if (choiceColumnWidth > 0)
            {
                auto column = r.removeFromLeft (choiceColumnWidth);
                for (auto* c : choices)
                {
                    c->setBounds (column.removeFromTop (kComboH));
                    column.removeFromTop (kComboGap);
                }
            }
            else
            {
                auto row = r.removeFromTop (kComboH);
                int w = row.getWidth() / choices.size();
                if (maxChoiceWidth > 0)
                    w = juce::jmin (w, maxChoiceWidth);

                for (auto* c : choices)
                    c->setBounds (row.removeFromLeft (w).reduced (2, 0));

                r.removeFromTop (kComboGap);
            }
        }

        if (! knobs.isEmpty())
        {
            // fixed-size knobs, each centred in its grid cell
            const int cols = columns > 0 ? columns : knobs.size();
            const int cellW = r.getWidth() / cols;

            for (int i = 0; i < knobs.size(); ++i)
                knobs[i]->setBounds (r.getX() + (i % cols) * cellW + (cellW - kKnobW) / 2,
                                     r.getY() + (i / cols) * kKnobH,
                                     kKnobW, kKnobH);
        }
    }

private:
    struct Toggle
    {
        Toggle (juce::AudioProcessorValueTreeState& s, const juce::String& paramID, const juce::String& text)
            : width (26 + 7 * text.length())
        {
            button.setButtonText (text);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, paramID, button);
        }

        int width;
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    juce::AudioProcessorValueTreeState& apvts;
    juce::String title;
    juce::OwnedArray<ChoiceBox> choices;
    juce::OwnedArray<Toggle> toggles;
    juce::OwnedArray<LabelledKnob> knobs;
    int columns = 0, choiceColumnWidth = 0, maxChoiceWidth = 0;
    juce::Colour accent;
    bool hasAccent = false;
};

//==============================================================================
/** One cell of the modulation matrix: a small horizontal slider (-100..100 %) drawn as a table
    cell by SynthLookAndFeel.
      - drag left / right to change the value (a plain click never changes it)
      - double-click to type a value in %, Return to apply, Escape to cancel */
class MatrixCell : public juce::Slider
{
public:
    MatrixCell (juce::AudioProcessorValueTreeState& apvts, int dest, int src)
        : attachment (apvts, ParamIDs::mod (dest, src), *this)
    {
        setSliderStyle (juce::Slider::LinearBar);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setSliderSnapsToMousePosition (false);   // relative drag, so the first click of a double-click changes nothing
        setMouseDragSensitivity (100);           // dragging 100 px sweeps the whole range
    }

    void mouseDoubleClick (const juce::MouseEvent&) override { showEditor(); }

    void resized() override
    {
        juce::Slider::resized();
        if (editor != nullptr)
            editor->setBounds (getLocalBounds());
    }

private:
    void showEditor()
    {
        if (editing)
            return;

        editing = true;
        editor = std::make_unique<juce::TextEditor>();
        editor->setJustification (juce::Justification::centred);
        editor->setIndents (2, 1);
        editor->setBorder (juce::BorderSize<int> (0));
        editor->setFont (juce::Font (juce::FontOptions (kUiFontSize)));
        editor->setInputRestrictions (8, "0123456789.-");
        editor->setColour (juce::TextEditor::backgroundColourId,     themeFor (*this).cellBg.darker (0.4f));
        editor->setColour (juce::TextEditor::textColourId,           juce::Colours::white);
        editor->setColour (juce::TextEditor::outlineColourId,        juce::Colours::transparentBlack);
        editor->setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        editor->setText (getTextFromValue (getValue()), false);
        editor->onReturnKey = [this] { finishEditing (true); };
        editor->onEscapeKey = [this] { finishEditing (false); };
        editor->onFocusLost = [this] { finishEditing (true); };

        addAndMakeVisible (*editor);
        editor->setBounds (getLocalBounds());
        editor->selectAll();
        editor->grabKeyboardFocus();
    }

    void finishEditing (bool apply)
    {
        if (! editing)
            return;

        editing = false;
        const auto text = editor != nullptr ? editor->getText() : juce::String();

        if (editor != nullptr)
            editor->setVisible (false);

        // don't delete the editor from inside its own callback
        juce::Component::SafePointer<MatrixCell> safe (this);
        juce::MessageManager::callAsync ([safe]
        {
            if (safe != nullptr && ! safe->editing)
                safe->editor.reset();
        });

        if (apply)
            setValue (getValueFromText (text), juce::sendNotificationSync);   // text is in %, the parameter text function converts
    }

    bool editing = false;
    std::unique_ptr<juce::TextEditor> editor;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

//==============================================================================
/** The modulation matrix as a table: destinations down the side, sources across the top,
    a small horizontal slider in every cell. The cells share the width of the panel. */
class MatrixPanel : public juce::Component
{
public:
    explicit MatrixPanel (juce::AudioProcessorValueTreeState& apvts)
    {
        for (int d = 0; d < NumDests; ++d)
            for (int s = 0; s < NumSources; ++s)
                addAndMakeVisible (cells.add (new MatrixCell (apvts, d, s)));
    }

    void paint (juce::Graphics& g) override
    {
        using namespace Ui;
        const auto& t = themeFor (*this);

        auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (t.panelBg);
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (t.panelBorder);
        g.drawRoundedRectangle (b, 4.0f, 1.0f);

        g.setFont (kUiFontSize);
        g.setColour (t.title);
        g.drawText ("Modulation Matrix", getLocalBounds().removeFromTop (kTitleH + kPadY).reduced (8, 0),
                    juce::Justification::centredLeft, true);

        const auto srcNames = modSourceNames();
        const auto dstNames = modDestNames();

        g.setColour (t.title.withAlpha (0.7f));

        for (int s = 0; s < NumSources; ++s)
            g.drawText (srcNames[s], gridArea.getX() + s * cellW, gridArea.getY() - kMatrixHeaderH, cellW, kMatrixHeaderH,
                        juce::Justification::centred, false);

        for (int d = 0; d < NumDests; ++d)
            g.drawText (dstNames[d], gridArea.getX() - kMatrixLabelW, gridArea.getY() + d * kCellH, kMatrixLabelW - 5, kCellH,
                        juce::Justification::centredRight, false);
    }

    void resized() override
    {
        using namespace Ui;
        auto r = getLocalBounds().reduced (kPadX, kPadY);
        r.removeFromTop (kTitleH);
        r.removeFromTop (kMatrixHeaderH);
        r.removeFromLeft (kMatrixLabelW);

        cellW = r.getWidth() / NumSources;
        gridArea = juce::Rectangle<int> (r.getX(), r.getY(), NumSources * cellW, NumDests * kCellH);

        // a 1 px gap around every cell separates them without borders
        for (int d = 0; d < NumDests; ++d)
            for (int s = 0; s < NumSources; ++s)
                cells[d * NumSources + s]->setBounds (juce::Rectangle<int> (gridArea.getX() + s * cellW,
                                                                            gridArea.getY() + d * kCellH,
                                                                            cellW, kCellH).reduced (1));
    }

private:
    int cellW = 40;
    juce::Rectangle<int> gridArea;
    juce::OwnedArray<MatrixCell> cells;
};

//==============================================================================
class GmSq1Editor : public juce::AudioProcessorEditor
{
public:
    explicit GmSq1Editor (GmSq1Processor&);
    ~GmSq1Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    GmSq1Processor& proc;
    SynthLookAndFeel laf;

    juce::OwnedArray<Panel> oscPanels, envPanels, lfoPanels;
    Panel filterPanel, outputPanel, arpPanel;
    MatrixPanel matrixPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GmSq1Editor)
};
