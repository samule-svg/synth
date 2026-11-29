#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// The V/O/I/D look, shared with TAR PIT: black knob bodies with a needle, a fine tick ring,
// a coloured value arc, dark menus, and buttons that can show their label in 8-bit binary.
namespace VoidColours
{
    inline const juce::Colour background { 0xff47080d };   // deep red, behind the panels
    inline const juce::Colour knobBody { 0xff000000 };
    inline const juce::Colour panel { 0xff26282c }, panelOutline { 0xff3a3d44 };
    inline const juce::Colour control { 0xff3a3d44 }, text { 0xffe4e6ea }, textDim { 0xffa9adb5 }, textOff { 0xffc9ccd2 };
    inline const juce::Colour dark { 0xff14161d }, darkRed { 0xff8b1a1a };
}

class VoidLookAndFeel : public juce::LookAndFeel_V4
{
public:
    // the 8-bit ASCII code of each letter, one letter per line ("ON" -> 01001111 / 01001110)
    static juce::StringArray toBinaryLines (const juce::String& text)
    {
        juce::StringArray lines;
        for (auto c : text)
        {
            juce::String bits;
            for (int b = 7; b >= 0; --b)
                bits << (((int) c >> b) & 1);
            lines.add (bits);
        }
        return lines;
    }

    VoidLookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, VoidColours::control);
        setColour (juce::ComboBox::textColourId, VoidColours::text);
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff4a4d54));
        setColour (juce::ComboBox::arrowColourId, VoidColours::textOff);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1f2023));
        setColour (juce::PopupMenu::textColourId, VoidColours::text);
        setColour (juce::PopupMenu::headerTextColourId, VoidColours::textDim);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, VoidColours::darkRed);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TextButton::buttonColourId, VoidColours::control);
        setColour (juce::TextButton::textColourOffId, VoidColours::textOff);
        setColour (juce::TextButton::textColourOnId, VoidColours::dark);
        setColour (juce::Slider::textBoxTextColourId, VoidColours::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff1f2023));
        setColour (juce::TooltipWindow::textColourId, VoidColours::text);
    }

    // value read-outs under the knobs: small, so many knobs fit side by side
    juce::Label* createSliderTextBox (juce::Slider& slider) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (slider);
        l->setFont (juce::FontOptions (11.0f));
        return l;
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return juce::FontOptions (juce::jmin (12.0f, (float) buttonHeight * 0.6f), juce::Font::bold);
    }

    // buttons marked "binary" show their label in binary, stacked one letter per line
    void drawButtonText (juce::Graphics& g, juce::TextButton& button, bool isHighlighted, bool isDown) override
    {
        if (! (bool) button.getProperties()["binary"])
        {
            LookAndFeel_V4::drawButtonText (g, button, isHighlighted, isDown);
            return;
        }

        const auto lines = toBinaryLines (button.getButtonText());
        const auto area = button.getLocalBounds().toFloat().reduced (2.0f, 2.0f);
        const float fontH = juce::jmin (area.getHeight() / ((float) lines.size() * 1.04f), area.getWidth() / (8.0f * 0.62f));
        const float lineH = fontH * 1.04f;

        g.setColour (button.findColour (button.getToggleState() ? juce::TextButton::textColourOnId
                                                                : juce::TextButton::textColourOffId)
                         .withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f));
        g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), fontH, juce::Font::bold));
        const float top = area.getCentreY() - lineH * (float) lines.size() * 0.5f;
        for (int i = 0; i < lines.size(); ++i)
            g.drawText (lines[i], juce::Rectangle<float> (area.getX(), top + lineH * (float) i, area.getWidth(), lineH),
                        juce::Justification::centred, false);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider& slider) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (4.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float arcR = radius - 6.0f;   // leaves room for the tick ring outside the arc
        if (arcR < 4.0f)
            return;
        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        const juce::PathStrokeType stroke (2.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);

        // fine tick ring: 21 ticks, every fifth one longer
        for (int t = 0; t <= 20; ++t)
        {
            const float a = startAngle + (endAngle - startAngle) * (float) t / 20.0f;
            const float r0 = arcR + 3.0f, r1 = arcR + (t % 5 == 0 ? 6.5f : 4.8f);
            g.setColour (a <= angle + 1.0e-4f ? juce::Colour (0xffb6bac2) : juce::Colour (0xff53575f));
            g.drawLine (centre.x + r0 * std::sin (a), centre.y - r0 * std::cos (a),
                        centre.x + r1 * std::sin (a), centre.y - r1 * std::cos (a), 1.0f);
        }

        // track + coloured value arc. Bipolar knobs (marked "bipolar") draw the arc from the centre.
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (VoidColours::control);
        g.strokePath (track, stroke);

        const bool bipolar = (bool) slider.getProperties()["bipolar"];
        const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (value, stroke);

        // knob body: solid black
        const float bodyR = arcR - 5.0f;
        if (bodyR < 4.0f)
            return;
        g.setColour (VoidColours::knobBody);
        g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        // sharp needle pointer on the bevel, pointing outwards
        juce::Path needle;
        const float tip = -bodyR - 1.0f, base = -bodyR + bodyR * 0.35f;
        needle.addTriangle (0.0f, tip, -1.6f, base, 1.6f, base);
        g.setColour (juce::Colour (0xfff4f4f6));
        g.fillPath (needle, juce::AffineTransform::rotation (angle).translated (centre));
    }
};
