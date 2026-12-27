#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace col
{
    const juce::Colour background (0xff0b101b), panel (0xff121a2b), border (0xff1e2b45),
                       white (0xffffffff), grey (0xff8a99b5), cyan (0xff00e5ff), magenta (0xffff2a85);
}

inline juce::Font uiFont (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (col::panel);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
}

inline juce::Path arcPath (juce::Point<float> c, float radius, float from, float to)
{
    juce::Path p;
    p.addCentredArc (c.x, c.y, radius, radius, 0.0f, from, to, true);
    return p;
}

class VocalmixLook : public juce::LookAndFeel_V4
{
public:
    VocalmixLook()
    {
        setColour (juce::PopupMenu::backgroundColourId, col::panel);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::border);
        setColour (juce::TextButton::textColourOffId, col::grey);
        setColour (juce::TextButton::textColourOnId, col::white);
        setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        setColour (juce::TextButton::buttonOnColourId, col::border);
    }

    // Perillas de anillo neon. El dial grande usa gradiente cian-magenta.
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider& s) override
    {
        const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
        const auto c = area.getCentre();
        const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 5.0f;
        const bool hero = s.getName() == "hero";
        const float thick = hero ? 9.0f : 3.5f;
        const float angle = start + pos * (end - start);
        const juce::PathStrokeType stroke (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        g.setColour (col::background);
        g.strokePath (arcPath (c, radius, start, end), stroke);

        const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
        const auto value = arcPath (c, radius, start, angle);
        g.setColour (accent.withAlpha (0.18f));
        g.strokePath (value, juce::PathStrokeType (thick + 6.0f));
        if (hero) g.setGradientFill (juce::ColourGradient (col::magenta, c.x - radius, c.y + radius,
                                                           col::cyan, c.x, c.y - radius, false));
        else      g.setColour (accent);
        g.strokePath (value, stroke);

        if (hero)
        {
            const auto dot = c.getPointOnCircumference (radius, angle);
            g.setColour (col::white);
            g.fillEllipse (juce::Rectangle<float> (15.0f, 15.0f).withCentre (dot));
        }
        else
        {
            const float body = radius - 7.0f;
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff273552), c.x, c.y - body,
                                                     juce::Colour (0xff0f1626), c.x, c.y + body, false));
            g.fillEllipse (juce::Rectangle<float> (body * 2, body * 2).withCentre (c));
            g.setColour (accent);
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (c.getPointOnCircumference (body * 0.65f, angle)));
        }
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           juce::Slider::SliderStyle, juce::Slider&) override
    {
        const float cy = (float) y + (float) h * 0.5f;
        g.setColour (col::border);
        g.fillRoundedRectangle ((float) x, cy - 3.0f, (float) w, 6.0f, 3.0f);
        g.setColour (col::cyan);
        g.fillRoundedRectangle ((float) x, cy - 3.0f, juce::jmax (6.0f, pos - (float) x), 6.0f, 3.0f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        if (b.getToggleState() || over)
        {
            g.setColour (col::border.withAlpha (b.getToggleState() ? 1.0f : 0.5f));
            g.fillRoundedRectangle (r, 6.0f);
        }
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return uiFont (12.0f, true); }
};
