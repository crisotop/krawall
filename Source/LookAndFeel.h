#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

inline juce::Font krawallFont (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

class KrawallLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KrawallLookAndFeel()
    {
        const juce::Colour text (0xffd8d8e0);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2a2b37));
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, juce::Colour (0xff9a9bb0));
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff23242f));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff3a3b48));
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
        const float radius = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const float lw = 4.0f;
        const float arcR = radius - lw * 0.5f;
        const juce::PathStrokeType stroke (lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        juce::Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0xff34354a));
        g.strokePath (track, stroke);

        if (pos > 0.001f)
        {
            juce::Path value;
            value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, angle, true);
            g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
            g.strokePath (value, stroke);
        }

        const float knobR = arcR - 7.0f;
        g.setColour (juce::Colour (0xff2c2d3c));
        g.fillEllipse (c.x - knobR, c.y - knobR, knobR * 2.0f, knobR * 2.0f);
        g.setColour (juce::Colour (0xff474859));
        g.drawEllipse (c.x - knobR, c.y - knobR, knobR * 2.0f, knobR * 2.0f, 1.0f);

        juce::Path pointer;
        pointer.startNewSubPath (c.getPointOnCircumference (knobR * 0.25f, angle));
        pointer.lineTo (c.getPointOnCircumference (knobR * 0.85f, angle));
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.strokePath (pointer, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const auto accent = b.findColour (juce::ToggleButton::tickColourId);
        const bool on = b.getToggleState();
        const float corner = r.getHeight() * 0.5f;

        g.setColour (on ? accent : juce::Colour (0xff2a2b37));
        g.fillRoundedRectangle (r, corner);
        g.setColour (on ? accent.brighter (0.2f) : juce::Colour (0xff4a4b5a).withAlpha (highlighted ? 1.0f : 0.7f));
        g.drawRoundedRectangle (r, corner, 1.0f);
        g.setColour (on ? juce::Colour (0xff15151c) : juce::Colour (0xffa0a0b0));
        g.setFont (krawallFont (12.0f, true));
        g.drawText (b.getButtonText(), r, juce::Justification::centred);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return krawallFont (13.0f, true); }
};
