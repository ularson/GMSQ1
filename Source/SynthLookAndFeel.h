#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** Font size used for every piece of text in the UI (panel headers, drop-downs, knob captions, values). */
constexpr float kUiFontSize = 13.0f;

/** The numbers under the knobs are a bit smaller than the rest of the text. */
constexpr float kKnobValueFontSize = 11.0f;

//==============================================================================
/** The colours of the dark look. */
struct Theme
{
    juce::Colour windowBg, panelBg, panelBorder, title;
    juce::Colour ring, ringBorder, capTop, capBottom, pointer;
    juce::Colour cellBg, cellZero;
};

inline const Theme& getTheme()
{
    static const Theme midnight = []
    {
        Theme t;
        t.windowBg    = juce::Colour (0xff171a20);
        t.panelBg     = juce::Colour (0xff22262e);
        t.panelBorder = juce::Colour (0xff3a4150);
        t.title       = juce::Colours::white.withAlpha (0.85f);
        t.ring        = juce::Colour (0xff101216);
        t.ringBorder  = juce::Colour (0xff3a4150);
        t.capTop      = juce::Colour (0xfff4f4f4);
        t.capBottom   = juce::Colour (0xff8d9097);
        t.pointer     = juce::Colour (0xff1c1f24);
        t.cellBg      = juce::Colour (0xff1a1d23);
        t.cellZero    = juce::Colours::white.withAlpha (0.12f);
        return t;
    }();

    return midnight;
}

//==============================================================================
/** Dark look with:
      - rotary knobs: a dark ring with a value arc around a shaded cap with a pointer. The arc uses
        the slider's rotarySliderFillColourId, so every panel can give its knobs its own accent colour
      - "LinearBar" sliders drawn as table cells for the modulation matrix: a bar growing from the
        centre (zero) towards the value, with the value as text on top
      - one small font size everywhere */
class SynthLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SynthLookAndFeel()
    {
        setColourScheme (juce::LookAndFeel_V4::getMidnightColourScheme());

        // no border / box around the values under the knobs
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    }

    const Theme& theme() const { return getTheme(); }

    //--------------------------------------------------------------------------
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (kUiFontSize)); }
    juce::Font getPopupMenuFont() override                { return juce::Font (juce::FontOptions (kUiFontSize)); }

    juce::Label* createSliderTextBox (juce::Slider& slider) override
    {
        auto* label = juce::LookAndFeel_V4::createSliderTextBox (slider);
        label->setFont (juce::Font (juce::FontOptions (kKnobValueFontSize)));   // only knobs have value boxes
        return label;
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                           bool highlighted, bool down) override
    {
        const float box = kUiFontSize * 1.1f;
        drawTickBox (g, button, 2.0f, ((float) button.getHeight() - box) * 0.5f, box, box,
                     button.getToggleState(), button.isEnabled(), highlighted, down);

        g.setColour (button.findColour (juce::ToggleButton::textColourId));
        g.setFont (kUiFontSize);
        g.drawFittedText (button.getButtonText(),
                          button.getLocalBounds().withTrimmedLeft ((int) box + 8).withTrimmedRight (2),
                          juce::Justification::centredLeft, 1);
    }

    //--------------------------------------------------------------------------
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const auto& t = theme();
        const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (3.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        // dark outer ring
        g.setColour (t.ring);
        g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);
        g.setColour (t.ringBorder);
        g.drawEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 1.0f);

        // value arc in this knob's accent colour
        const float arcRadius = radius - 3.5f;
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (arc, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // shaded cap
        const float capRadius = radius * 0.70f;
        juce::ColourGradient cap (t.capTop,    centre.x - capRadius * 0.4f, centre.y - capRadius * 0.6f,
                                  t.capBottom, centre.x + capRadius * 0.5f, centre.y + capRadius * 0.8f,
                                  false);
        g.setGradientFill (cap);
        g.fillEllipse (centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);
        g.setColour (juce::Colour (0x55000000));
        g.drawEllipse (centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f, 1.0f);

        // pointer
        juce::Path pointer;
        pointer.addRoundedRectangle (-1.5f, -capRadius + 2.5f, 3.0f, capRadius * 0.5f, 1.5f);
        g.setColour (t.pointer);
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearBar)
        {
            juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos,
                                                    minSliderPos, maxSliderPos, style, slider);
            return;
        }

        // ---- matrix cell ---------------------------------------------------------------
        const auto& t = theme();
        const auto cell = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);

        g.setColour (t.cellBg);
        g.fillRect (cell);

        // bar from zero to the value
        const double mn = slider.getMinimum(), mx = slider.getMaximum();
        const float zeroX = (float) x + (float) width * (float) ((0.0 - mn) / (mx - mn));
        const float barL = juce::jmin (zeroX, sliderPos);
        const float barR = juce::jmax (zeroX, sliderPos);

        g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId).withAlpha (0.6f));
        g.fillRect (barL, cell.getY() + 1.0f, barR - barL, cell.getHeight() - 2.0f);

        // zero line
        g.setColour (t.cellZero);
        g.fillRect (zeroX - 0.5f, cell.getY() + 1.0f, 1.0f, cell.getHeight() - 2.0f);

        // value text (max 3 decimals, formatted by the parameter)
        const bool isZero = std::abs (slider.getValue()) < 1.0e-6;
        g.setColour (juce::Colours::white.withAlpha (isZero ? 0.45f : 0.95f));
        g.setFont (juce::jmin (kUiFontSize, cell.getHeight() - 3.0f));
        g.drawText (slider.getTextFromValue (slider.getValue()), cell.toNearestInt(),
                    juce::Justification::centred, false);
    }
};

/** The theme of the look and feel a component is currently using. */
inline const Theme& themeFor (const juce::Component& c)
{
    if (auto* laf = dynamic_cast<const SynthLookAndFeel*> (&c.getLookAndFeel()))
        return laf->theme();

    return getTheme();
}
