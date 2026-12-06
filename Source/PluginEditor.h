#pragma once
#include "PluginProcessor.h"
#include "PresetSystem.h"
#include "LookAndFeel.h"
#include "EqGraph.h"
#include "Logo.h"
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

// The sampler's waveform: the sample the last note played, with its start point and loop drawn on it.
// Drag a marker to move it. Empty: a hint to drop files here.
class SampleView : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    SampleView (SynthProcessor& p, juce::Colour c) : processor (p), colour (c)
    {
        for (const auto* id : { "smp_start", "smp_loop_start", "smp_loop_end", "smp_loop", "smp_on", "smp_xfade" })
            params.push_back (p.apvts.getParameter (id));
        startTimerHz (15);
    }

    std::function<void()> onEmptyClick;   // the editor opens the file chooser

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff17181b));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (VoidColours::panelOutline);
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

        const auto set = processor.getSampleSet();
        g.setFont (juce::FontOptions (11.0f));
        if (set == nullptr || set->zones.empty())
        {
            g.setColour (juce::Colour (0xff7d818a));
            const juce::String text = processor.isLoadingSamples() ? "Loading..."
                                    : set != nullptr && ! set->problems.isEmpty() ? set->problems[0]
                                    : "Drop audio files or a folder here (WAV, AIFF, FLAC, OGG), or click LOAD";
            g.drawFittedText (text, getLocalBounds().reduced (8), juce::Justification::centred, 2);
            return;
        }

        const int zi = juce::jlimit (0, (int) set->zones.size() - 1, processor.getLastZone() < 0 ? 0 : processor.getLastZone());
        const auto& z = set->zones[(size_t) zi];
        const bool on = value (4) > 0.5f;
        const auto wave = r.reduced (2.0f, 14.0f);

        // loop region
        const int loop = juce::roundToInt (value (3));
        const float ls = juce::jmin (value (1), value (2)), le = juce::jmax (value (1), value (2));
        if (loop > 0)
        {
            g.setColour (colour.withAlpha (0.12f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xFor (ls), wave.getY(), xFor (le), wave.getBottom()));
            if (loop == 1 && value (5) > 0.0f)   // crossfade zone before the loop end
            {
                const float xf = juce::jmin (value (5) * (le - ls), ls, (le - ls) * 0.5f);
                g.setColour (colour.withAlpha (0.18f));
                g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xFor (le - xf), wave.getY(), xFor (le), wave.getBottom()));
            }
        }

        // the waveform (min/max per column)
        g.setColour (colour.withAlpha (on ? 0.85f : 0.35f));
        const int cols = Sampler::peakColumns;
        const float peak = juce::jmax (0.05f, *std::max_element (z.peaks.begin(), z.peaks.end()), -*std::min_element (z.peaks.begin(), z.peaks.end()));
        const float colW = wave.getWidth() / (float) cols;
        for (int c = 0; c < cols; ++c)
        {
            const float x = wave.getX() + colW * (float) c;
            const float lo = z.peaks[(size_t) c * 2] / peak, hi = z.peaks[(size_t) c * 2 + 1] / peak;
            const float top = wave.getCentreY() - hi * wave.getHeight() * 0.5f, bottom = wave.getCentreY() - lo * wave.getHeight() * 0.5f;
            g.fillRect (x, top, colW + 0.6f, juce::jmax (1.0f, bottom - top));   // touching columns: a solid shape
        }

        // markers: start (white), loop start and end (accent)
        auto marker = [&] (float pos, juce::Colour c, const char* tag)
        {
            const float x = xFor (pos);
            g.setColour (c);
            g.drawLine (x, wave.getY() - 2.0f, x, wave.getBottom() + 2.0f, 1.5f);
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.drawText (tag, juce::Rectangle<float> (x - 12.0f, r.getBottom() - 13.0f, 24.0f, 12.0f), juce::Justification::centred, false);
        };
        if (loop > 0)
        {
            marker (ls, colour, "L");
            marker (le, colour, "L");
        }
        marker (value (0), juce::Colours::white, "S");

        // what is shown, and how the set is laid out
        const int root = z.root >= 0 ? z.root : juce::roundToInt (processor.apvts.getRawParameterValue ("smp_root")->load());
        juce::String info = z.name + "   root " + noteName (root) + (z.root < 0 ? " (ROOT knob)" : "")
                          + "   keys " + noteName (z.lowKey) + "-" + noteName (z.highKey);
        if (z.lowVel > 0 || z.highVel < 127) info << "   velocity " << z.lowVel << "-" << z.highVel;
        info << "   " << juce::String (z.audio.getNumSamples() / z.sampleRate, 2) << " s";
        g.setFont (juce::FontOptions (10.0f));
        g.setColour (VoidColours::textDim);
        g.drawText (info, r.reduced (6.0f, 1.0f).removeFromTop (13.0f), juce::Justification::centredLeft, true);
        juce::String summary = juce::String ((int) set->zones.size()) + (set->zones.size() == 1 ? " sample" : " samples");
        if (! set->problems.isEmpty()) summary << ", " << set->problems.size() << " not loaded";
        if (processor.isLoadingSamples()) summary = "Loading...";
        g.setColour (set->problems.isEmpty() ? juce::Colour (0xff7d818a) : juce::Colour (0xffe0735a));
        g.drawText (summary, r.reduced (6.0f, 1.0f).removeFromTop (13.0f), juce::Justification::centredRight, true);
    }

    juce::String getTooltip() override
    {
        const auto set = processor.getSampleSet();
        if (set == nullptr || set->problems.isEmpty())
            return "Drag S to move the start, L to move the loop. Drop files here to replace the samples.";
        return "Not loaded:\n" + set->problems.joinIntoString ("\n");
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto set = processor.getSampleSet();
        if (set == nullptr || set->zones.empty())
        {
            if (onEmptyClick) onEmptyClick();
            return;
        }
        // the nearest marker within reach (start, loop start, loop end)
        dragging = -1;
        float best = 10.0f;
        for (int m : { 0, 1, 2 })
        {
            if (m > 0 && juce::roundToInt (value (3)) == 0) continue;
            const float d = std::abs (xFor (value (m)) - e.position.x);
            if (d < best) { best = d; dragging = m; }
        }
        if (dragging >= 0) params[(size_t) dragging]->beginChangeGesture();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0) return;
        const auto wave = getLocalBounds().toFloat().reduced (2.0f, 14.0f);
        const float v = juce::jlimit (0.0f, 1.0f, (e.position.x - wave.getX()) / wave.getWidth());
        auto* p = params[(size_t) dragging];
        p->setValueNotifyingHost (p->convertTo0to1 (v));
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging >= 0) params[(size_t) dragging]->endChangeGesture();
        dragging = -1;
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        bool near = false;
        for (int m : { 0, 1, 2 })
            near |= std::abs (xFor (value (m)) - e.position.x) < 10.0f && (m == 0 || juce::roundToInt (value (3)) > 0);
        setMouseCursor (near ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }

private:
    float value (int i) const { auto* p = params[(size_t) i]; return p->convertFrom0to1 (p->getValue()); }
    float xFor (float pos) const
    {
        const auto wave = getLocalBounds().toFloat().reduced (2.0f, 14.0f);
        return wave.getX() + wave.getWidth() * juce::jlimit (0.0f, 1.0f, pos);
    }
    void timerCallback() override { repaint(); }

    SynthProcessor& processor;
    juce::Colour colour;
    std::vector<juce::RangedAudioParameter*> params;
    int dragging = -1;
};

// REYNOLDS: a live graph of the pitch the flow is making (the last couple of seconds), with the regime's name.
// Its colour follows the regime: blue laminar, amber transitional, red turbulent.
class FlowGraph : public juce::Component, private juce::Timer
{
public:
    static juce::Colour colourOf (Reynolds::Regime r)
    {
        return r == Reynolds::Regime::laminar ? juce::Colour (0xff6aaee6)
             : r == Reynolds::Regime::transitional ? juce::Colour (0xfff0b545) : juce::Colour (0xffff4a3d);
    }

    explicit FlowGraph (SynthProcessor& p) : processor (p)
    {
        re = p.apvts.getRawParameterValue ("re_number");
        depth = p.apvts.getRawParameterValue ("re_depth");
        on = p.apvts.getRawParameterValue ("re_on");
        startTimerHz (30);
    }

    std::function<void (Reynolds::Regime)> onRegimeChange;   // the editor re-colours the panel
    Reynolds::Regime getRegime() const { return regime; }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto colour = colourOf (regime);
        const bool active = on->load() > 0.5f;
        g.setColour (juce::Colour (0xff17181b));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (colour.withAlpha (0.5f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

        // the regime's name, and the Reynolds number
        auto top = r.reduced (6.0f, 2.0f).removeFromTop (16.0f);
        g.setColour (colour);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (Reynolds::regimeName (regime), top, juce::Justification::centredLeft, false);
        g.setColour (VoidColours::textDim);
        g.setFont (juce::FontOptions (10.0f));
        const int n = juce::roundToInt (re->load());
        g.drawText ("Re " + (n >= 1000 ? juce::String (n / 1000) + "," + juce::String (n % 1000).paddedLeft ('0', 3) : juce::String (n)),
                    top, juce::Justification::centredRight, false);

        // the pitch over time: centre line = in tune, top and bottom = +-DEPTH
        auto plot = r.reduced (4.0f).withTrimmedTop (16.0f);
        g.setColour (juce::Colour (0xff2a2c31));
        g.drawHorizontalLine ((int) plot.getCentreY(), plot.getX(), plot.getRight());
        float values[count];
        processor.getFlow().readHistory (values, count);
        const float range = juce::jmax (1.0f, depth->load());
        juce::Path trace;
        for (int i = 0; i < count; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (count - 1);
            const float y = plot.getCentreY() - juce::jlimit (-1.0f, 1.0f, values[i] / range) * plot.getHeight() * 0.48f;
            i == 0 ? trace.startNewSubPath (x, y) : trace.lineTo (x, y);
        }
        auto fill = trace;
        fill.lineTo (plot.getRight(), plot.getCentreY());
        fill.lineTo (plot.getX(), plot.getCentreY());
        fill.closeSubPath();
        g.setColour (colour.withAlpha (active ? 0.18f : 0.07f));
        g.fillPath (fill);
        g.setColour (colour.withAlpha (active ? 1.0f : 0.4f));
        g.strokePath (trace, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (! active)
        {
            g.setColour (VoidColours::textDim.withAlpha (0.8f));
            g.setFont (juce::FontOptions (10.0f));
            g.drawText ("OFF", plot, juce::Justification::bottomRight, false);
        }
    }

private:
    void timerCallback() override
    {
        const auto now = Reynolds::regimeOf (re->load());
        if (now != regime)
        {
            regime = now;
            if (onRegimeChange) onRegimeChange (regime);
        }
        repaint();
    }

    static constexpr int count = 400;   // 2 s at 200 values per second
    SynthProcessor& processor;
    std::atomic<float> *re = nullptr, *depth = nullptr, *on = nullptr;
    Reynolds::Regime regime = Reynolds::Regime::laminar;
};

class SynthEditor : public juce::AudioProcessorEditor,
                    public juce::FileDragAndDropTarget,
                    private juce::ValueTree::Listener,
                    private juce::AsyncUpdater
{
public:
    explicit SynthEditor (SynthProcessor&);
    ~SynthEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int editorWidth = 1200, editorHeight = 740;

    // drop audio files or folders anywhere on the window to load them into the sampler
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    static juce::StringArray audioFilesIn (const juce::StringArray& filesOrFolders);
    void loadIntoSampler (const juce::StringArray& files);

private:
    // the panels on screen, left to right, top to bottom
    enum PanelId { osc1, osc2, mix, voice, filter, filterEnv, ampEnv, lfo, sampler, drive, reynolds, master, numPanels };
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

    // sampler
    void chooseSampleFiles();
    std::unique_ptr<SampleView> sampleView;
    std::unique_ptr<ChoiceButtons> loopModeButtons;
    juce::TextButton samplerOn, keyTrackButton { "KEY TRACK" }, loadButton { "LOAD..." }, clearButton { "CLEAR" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> samplerOnAttachment, keyTrackAttachment;
    std::unique_ptr<juce::FileChooser> chooser;

    // DRIVE
    std::unique_ptr<ChoiceButtons> driveTypeButtons;
    juce::TextButton driveOn, infernoButton { "INFERNO" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> driveOnAttachment, infernoAttachment;
    std::unique_ptr<juce::ParameterAttachment> infernoGlow;   // repaints the DRIVE panel's glow

    // REYNOLDS
    void setRegime (Reynolds::Regime);
    std::unique_ptr<FlowGraph> flowGraph;
    juce::TextButton reynoldsOn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> reynoldsOnAttachment;
    bool infernoLit = false;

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
    Logo logo;                       // the emblem, at the far right of the MASTER title

    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthEditor)
};
