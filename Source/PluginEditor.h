#pragma once
#include "PluginProcessor.h"
#include "PresetSystem.h"
#include "LookAndFeel.h"
#include "EqGraph.h"
#include <memory>
#include <vector>

// A row of buttons for a choice parameter (waveform, filter type, voice mode): one lit at a time.
class ChoiceButtons : public juce::Component
{
public:
    ChoiceButtons (juce::AudioProcessorValueTreeState& state, const juce::String& paramId,
                   const juce::StringArray& labels, juce::Colour accent)
    {
        auto* param = state.getParameter (paramId);
        jassert (param != nullptr);
        for (int i = 0; i < labels.size(); ++i)
        {
            auto* b = buttons.add (new juce::TextButton (labels[i]));
            b->setClickingTogglesState (false);
            b->setColour (juce::TextButton::buttonOnColourId, accent);
            b->setTooltip (param->getName (64) + ": " + param->getText (param->convertTo0to1 ((float) i), 64));
            b->onClick = [this, i] { if (attachment) attachment->setValueAsCompleteGesture ((float) i); };
            addAndMakeVisible (b);
        }
        attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
        {
            const int sel = juce::roundToInt (v);
            for (int i = 0; i < buttons.size(); ++i)
                buttons[i]->setToggleState (i == sel, juce::dontSendNotification);
        });
        attachment->sendInitialUpdate();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        const int w = r.getWidth() / juce::jmax (1, buttons.size());
        for (int i = 0; i < buttons.size(); ++i)
        {
            auto* b = buttons[i];
            b->setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < buttons.size() - 1 ? juce::Button::ConnectedOnRight : 0));
            b->setBounds (i == buttons.size() - 1 ? r : r.removeFromLeft (w));
        }
    }

    juce::TextButton* getButton (int i) { return buttons[i]; }

private:
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// A small drawing of an envelope's shape (attack, decay, sustain, release), redrawn as the knobs move.
class EnvelopeView : public juce::Component
{
public:
    EnvelopeView (juce::AudioProcessorValueTreeState& state, const juce::String& prefix, juce::Colour c) : colour (c)
    {
        const char* keys[4] = { "attack", "decay", "sustain", "release" };
        for (int i = 0; i < 4; ++i)
        {
            attachments[(size_t) i] = std::make_unique<juce::ParameterAttachment> (
                *state.getParameter (prefix + "_" + keys[i]), [this, i] (float v) { values[(size_t) i] = v; repaint(); });
            attachments[(size_t) i]->sendInitialUpdate();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colour (0xff17181b));
        g.fillRoundedRectangle (r, 3.0f);

        // times on a square-root scale so short and long envelopes both read well; sustain gets a fixed stretch
        auto span = [] (float seconds) { return std::sqrt (juce::jmax (0.0f, seconds)); };
        const float a = span (values[0]), d = span (values[1]), s = values[2], rl = span (values[3]), hold = 0.6f;
        const float total = juce::jmax (0.01f, a + d + hold + rl);
        const auto area = r.reduced (4.0f, 3.0f);
        auto px = [&] (float t) { return area.getX() + area.getWidth() * t / total; };
        auto py = [&] (float level) { return area.getBottom() - area.getHeight() * level; };

        juce::Path p;
        p.startNewSubPath (px (0.0f), py (0.0f));
        p.lineTo (px (a), py (1.0f));
        p.quadraticTo (px (a + d * 0.25f), py (s), px (a + d), py (s));
        p.lineTo (px (a + d + hold), py (s));
        p.quadraticTo (px (a + d + hold + rl * 0.2f), py (0.0f), px (total), py (0.0f));
        auto fill = p;
        fill.closeSubPath();
        g.setColour (colour.withAlpha (0.18f));
        g.fillPath (fill);
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.5f));
    }

private:
    juce::Colour colour;
    std::array<float, 4> values {};
    std::array<std::unique_ptr<juce::ParameterAttachment>, 4> attachments;
};

class SynthEditor : public juce::AudioProcessorEditor,
                    private juce::ValueTree::Listener,
                    private juce::AsyncUpdater
{
public:
    explicit SynthEditor (SynthProcessor&);
    ~SynthEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int editorWidth = 1200, editorHeight = 650;

private:
    // the panels on screen, left to right, top to bottom
    enum PanelId { osc1, osc2, mix, voice, filter, filterEnv, ampEnv, lfo, master, numPanels };
    struct Panel { const char* title; juce::Colour colour; int numKnobs; juce::Rectangle<int> bounds; };

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        int panel = 0;
    };

    void addKnob (const juce::String& paramId, const juce::String& label, PanelId panel, bool bipolar = false);
    void styleKnob (Knob&, juce::Colour);

    void choosePreset (int index);
    void stepPreset (int delta);

    void selectBand (int band);
    void flattenEq();

    // the preset menu follows the preset saved in the state
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected (juce::ValueTree&) override;
    void handleAsyncUpdate() override;

    SynthProcessor& processor;
    VoidLookAndFeel lnf;
    std::array<Panel, numPanels> panels;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::unique_ptr<ChoiceButtons> oscWave[2], voiceModeButtons, filterTypeButtons, lfoWaveButtons;
    juce::TextButton oscOn[2];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> oscOnAttachment[2];
    std::unique_ptr<EnvelopeView> filterEnvView, ampEnvView;
    juce::Label mixHint;

    // header: preset browser
    juce::TextButton prevPreset { "<" }, nextPreset { ">" };
    juce::ComboBox presetBox;

    // bottom: the output EQ on a spectral graph, with the selected band's controls under it
    EqGraph eqGraph;
    juce::TextButton eqOnButton { "EQ" }, eqFlatButton { "FLAT" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> eqOnAttachment;
    std::array<juce::TextButton, VoidEq::numBands> bandButtons;
    juce::Label bandLabel;
    std::array<Knob, 3> bandKnobs;   // Freq, Gain and Q of the selected band
    int selectedBand = 1;
    juce::Rectangle<int> nameBox;    // where "#07654" in hex and binary is painted

    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthEditor)
};
