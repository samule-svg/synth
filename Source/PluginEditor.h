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
        regime = Reynolds::regimeOf (re->load());   // right from the first paint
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

// The γ panel's picture: a source moving at β (the arrow) sends out wavefronts; each one spreads from where the source
// was when it left, so they crowd together ahead of it and spread out behind it. The observer (the dot at angle θ)
// hears whatever spacing reaches them: crowded = blueshift (higher), spread out = redshift (lower). The source's
// clock runs slow by γ, so it sends them out γ times less often: across the path (90°) that alone lowers the pitch.
class BoostView : public juce::Component, private juce::Timer
{
public:
    static juce::Colour colourOf (Lorentz::Shift s)
    {
        return s == Lorentz::Shift::blue ? juce::Colour (0xff5aa8ff) : s == Lorentz::Shift::red ? juce::Colour (0xffff4a3d) : juce::Colour (0xffe4e6ea);
    }

    explicit BoostView (SynthProcessor& p)
    {
        on = p.apvts.getRawParameterValue ("lz_on");
        beta = p.apvts.getRawParameterValue ("lz_beta");
        angle = p.apvts.getRawParameterValue ("lz_angle");
        shift = Lorentz::shiftOf (Lorentz::doppler (beta->load(), angle->load()));   // right from the first paint
        setInterceptsMouseClicks (false, false);
        startTimerHz (30);
    }

    std::function<void (Lorentz::Shift)> onShiftChange;   // the editor re-colours the panel
    Lorentz::Shift getShift() const { return shift; }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const double b = beta->load(), th = angle->load();
        const double gam = Lorentz::gamma (b), d = Lorentz::doppler (b, th);
        const auto colour = colourOf (shift);
        const bool active = on->load() > 0.5f;
        const float alpha = active ? 1.0f : 0.4f;

        g.setColour (juce::Colour (0xff17181b));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (colour.withAlpha (0.5f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

        auto inner = r.reduced (6.0f, 2.0f);
        auto top = inner.removeFromTop (16.0f), bottom = inner.removeFromBottom (14.0f);
        g.setColour (colour);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (Lorentz::shiftName (shift), top, juce::Justification::centredLeft, false);
        g.setColour (VoidColours::textDim);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (juce::String::fromUTF8 ("\xce\xb3 ") + juce::String (gam, 3), top, juce::Justification::centredRight, false);
        const double semis = 12.0 * std::log2 (d);
        g.drawText ("D " + juce::String (d, 3), bottom, juce::Justification::centredLeft, false);
        g.setColour (colour.withAlpha (alpha));
        g.drawText ((semis >= 0.0 ? "+" : "") + juce::String (semis, 1) + " st", bottom, juce::Justification::centredRight, false);

        // ---- the wavefronts
        const auto plot = inner.reduced (0.0f, 1.0f);
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (plot.toNearestInt());
        const float rMax = plot.getWidth() * 0.62f;
        const float sx = plot.getCentreX() + (float) b * rMax * 0.45f, sy = plot.getCentreY();
        constexpr int fronts = 7;
        for (int k = 0; k < fronts; ++k)
        {
            const float age = ((float) k + phase) / (float) fronts;   // 0 = just sent, 1 = the oldest shown
            const float radius = age * rMax;
            const float cx = sx - (float) b * radius;                  // it spreads from where the source was
            g.setColour (colour.withAlpha (alpha * (0.85f - 0.7f * age)));
            g.drawEllipse (cx - radius, sy - radius, 2.0f * radius, 2.0f * radius, 1.1f);
        }
        // the source and its velocity
        g.setColour (colour.withAlpha (alpha));
        g.fillEllipse (sx - 3.0f, sy - 3.0f, 6.0f, 6.0f);
        if (b > 0.005)
        {
            juce::Path arrow;
            arrow.addArrow ({ sx + 5.0f, sy, sx + 5.0f + (float) b * plot.getWidth() * 0.3f, sy }, 1.4f, 6.0f, 5.0f);
            g.fillPath (arrow);
        }
        // the observer, at angle θ from the direction of motion
        const float rad = juce::degreesToRadians ((float) th), dist = juce::jmin (plot.getHeight() * 0.42f, rMax * 0.8f);
        const float ox = sx + dist * std::cos (rad), oy = sy - dist * std::sin (rad);
        g.setColour (VoidColours::textDim.withAlpha (0.6f * alpha));
        const float dashes[] = { 2.0f, 3.0f };
        g.drawDashedLine ({ sx, sy, ox, oy }, dashes, 2, 1.0f);
        g.setColour (VoidColours::text.withAlpha (alpha));
        g.drawEllipse (ox - 3.5f, oy - 3.5f, 7.0f, 7.0f, 1.4f);
        if (! active)
        {
            g.setColour (VoidColours::textDim.withAlpha (0.8f));
            g.setFont (juce::FontOptions (10.0f));
            g.drawText ("OFF", plot, juce::Justification::topRight, false);
        }
    }

private:
    void timerCallback() override
    {
        const double b = beta->load();
        const auto now = Lorentz::shiftOf (Lorentz::doppler (b, angle->load()));
        if (now != shift)
        {
            shift = now;
            if (onShiftChange) onShiftChange (shift);
        }
        // the wavefronts move outwards; the source's clock is slow by γ, so they are sent less often as β rises
        phase += (float) (0.9 / 30.0 / Lorentz::gamma (b));
        phase -= std::floor (phase);
        repaint();
    }

    std::atomic<float> *on = nullptr, *beta = nullptr, *angle = nullptr;
    Lorentz::Shift shift = Lorentz::Shift::none;
    float phase = 0.0f;
};

// The GOD FREQUENCY panel's picture: the tuning and the drone in words, and the drone's frequency as a cymatic figure,
// the pattern sand makes on a plate vibrating at that frequency (a stylised Chladni figure: higher frequencies
// make more rings and more spokes). It glows while the drone sounds.
class CymaticsView : public juce::Component, private juce::Timer
{
public:
    static juce::Colour gold() { return juce::Colour (0xffffcf5a); }

    explicit CymaticsView (SynthProcessor& p)
    {
        a4 = p.apvts.getRawParameterValue ("god_a4");
        tone = p.apvts.getRawParameterValue ("god_tone");
        level = p.apvts.getRawParameterValue ("god_level");
        setInterceptsMouseClicks (false, false);
        startTimerHz (20);
    }

    int getToneIndex() const { return juce::jlimit (0, God::numTones - 1, juce::roundToInt (tone->load())); }

    // the plate's pattern: 0 where the plate moves most, 1 on the still lines where the sand gathers
    static float sand (float hz, float x, float y, float turn)
    {
        const float r = std::sqrt (x * x + y * y);
        if (r > 1.0f) return 0.0f;
        const int spokes = 3 + (int) (hz / 100.0f) % 6;   // 432 Hz: 7 (folded into 3..8)
        const float rings = 1.5f + hz / 160.0f;           // 432 Hz: 4.2
        const float v = std::cos ((float) spokes * (std::atan2 (y, x) + turn)) * std::cos (juce::MathConstants<float>::pi * rings * r)
                      + 0.35f * std::cos (juce::MathConstants<float>::pi * rings * 2.0f * r);
        return std::exp (-v * v * 18.0f);
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const int ti = getToneIndex();
        const float hz = God::toneHz[ti], lvl = level->load(), tuning = a4->load();
        const auto colour = gold();
        g.setColour (juce::Colour (0xff17181b));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (colour.withAlpha (0.5f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

        // ---- the words
        auto text = r.reduced (8.0f, 5.0f).withTrimmedRight (r.getHeight() + 4.0f);
        g.setColour (colour);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText ("A4 " + juce::String (tuning, 1) + " Hz", text.removeFromTop (22.0f), juce::Justification::centredLeft, false);
        g.setFont (juce::FontOptions (10.0f));
        g.setColour (VoidColours::textDim);
        const float cents = 100.0f * God::semitonesFor (tuning);
        const juce::String what = std::abs (tuning - God::godA4) < 0.05f ? "THE GOD FREQUENCY"
                                : std::abs (tuning - God::standardA4) < 0.05f ? "CONCERT PITCH" : "CUSTOM TUNING";
        g.drawText (what + "  " + (cents >= 0.0f ? "+" : "") + juce::String (cents, 1) + " ct", text.removeFromTop (14.0f), juce::Justification::centredLeft, false);
        text.removeFromTop (6.0f);
        g.setColour (lvl > 0.0f ? colour : colour.withAlpha (0.45f));
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText ("TONE " + juce::String (juce::roundToInt (hz)) + " Hz", text.removeFromTop (17.0f), juce::Justification::centredLeft, false);
        g.setFont (juce::FontOptions (10.0f));
        g.setColour (VoidColours::textDim);
        g.drawText (juce::String (God::toneNames[ti]) + (lvl > 0.0f ? "" : "  - OFF"), text.removeFromTop (14.0f),
                    juce::Justification::centredLeft, false);

        // ---- the plate
        const auto plate = r.withLeft (r.getRight() - r.getHeight()).reduced (6.0f);
        const int size = juce::jmax (8, (int) plate.getWidth());
        if (! image.isValid() || image.getWidth() != size) image = juce::Image (juce::Image::ARGB, size, size, true);
        const float glow = lvl > 0.0f ? 0.55f + 0.45f * juce::jmin (1.0f, lvl * 2.0f) : 0.35f;
        {
            juce::Image::BitmapData px (image, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x)
                {
                    const float u = 2.0f * ((float) x + 0.5f) / (float) size - 1.0f, v = 2.0f * ((float) y + 0.5f) / (float) size - 1.0f;
                    const float d = std::sqrt (u * u + v * v);
                    if (d > 1.0f) { px.setPixelColour (x, y, juce::Colours::transparentBlack); continue; }
                    const float a = sand (hz, u, v, turn) * glow;
                    px.setPixelColour (x, y, juce::Colour (0xff0c0c0e).interpolatedWith (colour, a));
                }
        }
        g.drawImageAt (image, (int) plate.getX(), (int) plate.getY());
        g.setColour (colour.withAlpha (0.4f));
        g.drawEllipse (plate.getX(), plate.getY(), (float) size, (float) size, 1.0f);
    }

private:
    void timerCallback() override
    {
        turn += 0.004f * (level->load() > 0.0f ? 1.0f : 0.25f);   // the figure turns slowly (faster while it sounds)
        repaint();
    }

    std::atomic<float> *a4 = nullptr, *tone = nullptr, *level = nullptr;
    juce::Image image;
    float turn = 0.0f;
};

// The FOURIER panel: the Fourier transform of the output (the spectrum now) and, under it, the spectrogram (the
// spectrum over time, scrolling left). SIZE sets how fine the frequencies are told apart (1K = quick and blurry
// in pitch, 8K = sharp in pitch but slower to follow); FREEZE holds the picture. The size is saved with the session.
class FourierView : public juce::Component, private juce::Timer
{
public:
    static constexpr juce::uint32 accentArgb = 0xffc9a0ff;   // lavender
    static juce::Colour accent() { return juce::Colour (accentArgb); }

    explicit FourierView (SynthProcessor& p) : processor (p)
    {
        const char* names[] = { "1K", "2K", "4K", "8K" };
        for (int i = 0; i < 4; ++i)
        {
            auto& b = sizeButtons[(size_t) i];
            b.setButtonText (names[i]);
            b.setColour (juce::TextButton::buttonOnColourId, accent());
            b.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
            b.setTooltip ("FFT size " + juce::String (1 << (Fourier::minOrder + i))
                          + (i == 0 ? ": follows quickly, frequencies blur" : i == 3 ? ": the sharpest frequencies, follows slowly" : ""));
            b.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < 3 ? juce::Button::ConnectedOnRight : 0));
            b.onClick = [this, i] { setOrder (Fourier::minOrder + i); };
            addAndMakeVisible (b);
        }
        freeze.setButtonText ("FREEZE");
        freeze.setClickingTogglesState (true);
        freeze.setColour (juce::TextButton::buttonOnColourId, accent());
        freeze.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        freeze.setTooltip ("Hold the spectrum and the spectrogram");
        addAndMakeVisible (freeze);
        setOrder ((int) processor.apvts.state.getProperty ("fourierOrder", 12));
        startTimerHz (30);
    }

    void setOrder (int order)
    {
        analyser.setOrder (order);
        processor.apvts.state.setProperty ("fourierOrder", analyser.getOrder(), nullptr);
        for (int i = 0; i < 4; ++i)
            sizeButtons[(size_t) i].setToggleState (Fourier::minOrder + i == analyser.getOrder(), juce::dontSendNotification);
        samples.assign ((size_t) analyser.getSize(), 0.0f);
    }
    int getOrder() const { return analyser.getOrder(); }

    // one frame: a new Fourier transform, a new spectrogram column (the timer calls this; the tests call it directly)
    void update()
    {
        if (freeze.getToggleState()) return;
        const int n = analyser.getSize();
        processor.getFourierRing().readLatest (samples.data(), n);
        analyser.analyse (samples.data());
        const double sr = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 44100.0;

        // the curve: rises at once, falls back gently (so it reads as a shape, not a flicker)
        const int points = (int) curve.size();
        std::vector<float> now ((size_t) points);
        analyser.toLogScale (now.data(), points, sr);
        for (int i = 0; i < points; ++i)
            curve[(size_t) i] = juce::jmax (now[(size_t) i], curve[(size_t) i] - 2.5f);

        // the loudest frequency, finely placed between bins (a parabola through the peak and its neighbours)
        const auto& db = analyser.getLevels();
        int best = 1;
        for (int k = 2; k < (int) db.size() - 1; ++k) if (db[(size_t) k] > db[(size_t) best]) best = k;
        peakDb = db[(size_t) best];
        const float a = db[(size_t) best - 1], b = db[(size_t) best], c = db[(size_t) best + 1];
        const float curv = a - 2.0f * b + c;
        const float shift = std::abs (curv) > 1.0e-6f ? 0.5f * (a - c) / curv : 0.0f;
        peakHz = (float) ((best + juce::jlimit (-0.5f, 0.5f, shift)) * sr / n);

        // the spectrogram: everything moves one pixel to the left, the new column goes on the right
        if (spectrogram.isValid())
        {
            const int w = spectrogram.getWidth(), h = spectrogram.getHeight();
            spectrogram.moveImageSection (0, 0, 1, 0, w - 1, h);
            std::vector<float> column ((size_t) h);
            std::vector<float> logged ((size_t) h);
            analyser.toLogScale (logged.data(), h, sr);
            juce::Image::BitmapData px (spectrogram, w - 1, 0, 1, h, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)   // low frequencies at the bottom
            {
                const float v = (logged[(size_t) (h - 1 - y)] - Fourier::floorDb) / (Fourier::topDb - Fourier::floorDb);
                px.setPixelColour (0, y, Fourier::heat (v));
            }
        }
        repaint();
    }

    float getPeakHz() const { return peakHz; }
    float getPeakDb() const { return peakDb; }
    const juce::Image& getSpectrogram() const { return spectrogram; }

    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (20);
        freeze.setBounds (top.removeFromRight (62));
        top.removeFromRight (6);
        const int bw = juce::jmin (34, top.getWidth() / 4);
        for (auto& b : sizeButtons) b.setBounds (top.removeFromLeft (bw));
        r.removeFromTop (5);
        const int specH = (r.getHeight() - 5) * 45 / 100;
        spectrumArea = r.removeFromTop (specH);
        r.removeFromTop (5);
        spectrogramArea = r;
        curve.assign ((size_t) juce::jmax (2, spectrumArea.getWidth() - 2), Fourier::floorDb);
        const auto inner = spectrogramArea.reduced (1);
        if (! spectrogram.isValid() || spectrogram.getWidth() != inner.getWidth() || spectrogram.getHeight() != inner.getHeight())
        {
            spectrogram = juce::Image (juce::Image::RGB, juce::jmax (1, inner.getWidth()), juce::jmax (1, inner.getHeight()), true);
            juce::Graphics (spectrogram).fillAll (Fourier::heat (0.0f));
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto colour = accent();
        // ---- the Fourier transform: the spectrum now
        {
            const auto r = spectrumArea.toFloat();
            g.setColour (juce::Colour (0xff17181b));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (colour.withAlpha (0.5f));
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
            const auto plot = r.reduced (1.0f, 2.0f);
            const float decades[] = { 100.0f, 1000.0f, 10000.0f };
            for (float hz : decades)
            {
                g.setColour (juce::Colour (0xff2a2c31));
                g.drawVerticalLine ((int) (plot.getX() + plot.getWidth() * Fourier::Analyser::xOf (hz)), plot.getY(), plot.getBottom());
            }
            for (float d : { -24.0f, -48.0f, -72.0f })
            {
                g.setColour (juce::Colour (0xff222428));
                g.drawHorizontalLine ((int) yOf (d, plot), plot.getX(), plot.getRight());
            }
            juce::Path line, fill;
            const int points = (int) curve.size();
            for (int i = 0; i < points; ++i)
            {
                const float x = plot.getX() + plot.getWidth() * (float) i / (float) (points - 1);
                const float y = yOf (curve[(size_t) i], plot);
                i == 0 ? line.startNewSubPath (x, y) : line.lineTo (x, y);
            }
            fill = line;
            fill.lineTo (plot.getRight(), plot.getBottom());
            fill.lineTo (plot.getX(), plot.getBottom());
            fill.closeSubPath();
            g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.35f), 0.0f, plot.getY(), colour.withAlpha (0.03f), 0.0f, plot.getBottom(), false));
            g.fillPath (fill);
            g.setColour (colour);
            g.strokePath (line, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setFont (juce::FontOptions (9.0f));   // the frequency labels, over the curve
            for (float hz : decades)
            {
                const float x = plot.getX() + plot.getWidth() * Fourier::Analyser::xOf (hz);
                g.setColour (VoidColours::textDim.withAlpha (0.8f));
                g.drawText (hz >= 1000.0f ? juce::String ((int) hz / 1000) + "k" : juce::String ((int) hz),
                            juce::Rectangle<float> (x + 2.0f, plot.getBottom() - 11.0f, 24.0f, 10.0f), juce::Justification::left, false);
            }

            // the loudest frequency, and its note
            auto label = r.reduced (6.0f, 2.0f).removeFromTop (14.0f);
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.setColour (colour);
            g.drawText ("FFT", label, juce::Justification::centredLeft, false);
            if (peakDb > -80.0f && peakHz > Fourier::lowHz)
            {
                const int note = juce::roundToInt (69.0 + 12.0 * std::log2 (peakHz / 440.0));
                const juce::String hz = peakHz >= 1000.0f ? juce::String (peakHz / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (peakHz)) + " Hz";
                g.setColour (VoidColours::text);
                g.setFont (juce::FontOptions (10.0f));
                g.drawText (hz + "  " + juce::MidiMessage::getMidiNoteName (note, true, true, 4), label, juce::Justification::centredRight, false);
            }
        }
        // ---- the spectrogram: the spectrum over time
        {
            const auto r = spectrogramArea.toFloat();
            g.setColour (juce::Colour (0xff17181b));
            g.fillRoundedRectangle (r, 4.0f);
            if (spectrogram.isValid())
                g.drawImageAt (spectrogram, spectrogramArea.getX() + 1, spectrogramArea.getY() + 1);
            g.setColour (colour.withAlpha (0.5f));
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawText ("SPECTROGRAM", r.reduced (6.0f, 3.0f), juce::Justification::topLeft, false);
            if (freeze.getToggleState())
                g.drawText ("FROZEN", r.reduced (6.0f, 3.0f), juce::Justification::topRight, false);
        }
    }

private:
    static float yOf (float db, juce::Rectangle<float> plot)
    {
        const float t = (db - Fourier::floorDb) / (Fourier::topDb - Fourier::floorDb);
        return plot.getBottom() - juce::jlimit (0.0f, 1.0f, t) * plot.getHeight();
    }

    void timerCallback() override
    {
        const auto written = processor.getFourierRing().totalWritten();
        if (written == lastWritten) return;   // nothing new played (the host is stopped): hold the picture
        lastWritten = written;
        update();
    }

    SynthProcessor& processor;
    Fourier::Analyser analyser;
    std::vector<float> samples, curve;
    std::array<juce::TextButton, 4> sizeButtons;
    juce::TextButton freeze;
    juce::Rectangle<int> spectrumArea, spectrogramArea;
    juce::Image spectrogram;
    float peakHz = 0.0f, peakDb = Fourier::floorDb;
    long long lastWritten = -1;
};

// The wind tunnel under the REYNOLDS panel (see Reynolds::Tunnel): smoke lines carried past a cylinder, drawn in the
// colour of the flow regime. Smooth in laminar flow, bursts of vortices in transitional, a chaotic wake in turbulent.
class WindTunnel : public juce::Component, private juce::Timer
{
public:
    explicit WindTunnel (SynthProcessor& p) : processor (p)
    {
        re = p.apvts.getRawParameterValue ("re_number");
        speed = p.apvts.getRawParameterValue ("re_speed");
        on = p.apvts.getRawParameterValue ("re_on");
        setInterceptsMouseClicks (false, false);
        startTimerHz (30);
    }

    // one frame (the timer calls this; the tests call it directly)
    void step() { tunnel.advance (1.0f / 30.0f, re->load(), processor.getFlow().getBurst(), speed->load()); repaint(); }
    const Reynolds::Tunnel& getTunnel() const { return tunnel; }

    void resized() override { tunnel.setLength ((float) getWidth() / (float) juce::jmax (1, getHeight())); }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto colour = FlowGraph::colourOf (Reynolds::regimeOf (re->load()));
        const float alpha = on->load() > 0.5f ? 1.0f : 0.4f;
        g.setColour (juce::Colour (0xff101114));
        g.fillRoundedRectangle (r, 4.0f);

        const float h = r.getHeight(), x0 = r.getX(), yMid = r.getCentreY();
        auto toScreen = [&] (float x, float y) { return juce::Point<float> (x0 + x * h, yMid - y * h); };
        {
            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (getLocalBounds().reduced (1));
            for (const auto& p : tunnel.getParticles())
            {
                juce::Path trail;
                const int n = juce::jmin (Reynolds::Tunnel::trail, p.age + 1);
                if (n < 2) continue;
                for (int k = 0; k < n; ++k)
                {
                    const auto q = toScreen (p.past[(size_t) k].x, p.past[(size_t) k].y);
                    k == 0 ? trail.startNewSubPath (q) : trail.lineTo (q);
                }
                const float fadeIn = juce::jmin (1.0f, p.x / 0.15f);   // smoke appears out of the inlet
                g.setColour (colour.withAlpha (alpha * 0.75f * fadeIn));
                g.strokePath (trail, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            // the cylinder
            const auto c = toScreen (Reynolds::Tunnel::cylinderX, 0.0f);
            const float rad = Reynolds::Tunnel::radius * h;
            g.setColour (juce::Colour (0xff3a3d44));
            g.fillEllipse (c.x - rad, c.y - rad, 2.0f * rad, 2.0f * rad);
            g.setColour (juce::Colour (0xff6b6f78));
            g.drawEllipse (c.x - rad, c.y - rad, 2.0f * rad, 2.0f * rad, 1.0f);
        }
        // the walls
        g.setColour (juce::Colour (0xff4a4d54));
        g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 3.0f, r.getRight() - 3.0f);
        g.drawHorizontalLine ((int) r.getBottom() - 2, r.getX() + 3.0f, r.getRight() - 3.0f);
        g.setColour (colour.withAlpha (0.5f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        if (alpha < 1.0f)
        {
            g.setColour (VoidColours::textDim.withAlpha (0.8f));
            g.setFont (juce::FontOptions (10.0f));
            g.drawText ("OFF", r.reduced (6.0f, 3.0f), juce::Justification::bottomRight, false);
        }
    }

private:
    void timerCallback() override { step(); }

    SynthProcessor& processor;
    std::atomic<float> *re = nullptr, *speed = nullptr, *on = nullptr;
    Reynolds::Tunnel tunnel;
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

    static constexpr int editorWidth = 1600, editorHeight = 860;

    // drop audio files or folders anywhere on the window to load them into the sampler
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    static juce::StringArray audioFilesIn (const juce::StringArray& filesOrFolders);
    void loadIntoSampler (const juce::StringArray& files);

    FourierView& getFourierView() { return *fourierView; }   // for the tests
    BoostView& getBoostView() { return *boostView; }
    WindTunnel& getWindTunnel() { return *windTunnel; }
    CymaticsView& getCymatics() { return *cymatics; }

    // the two pages: 1 = the synth, 2 = REYNOLDS (with the wind tunnel) and γ. Saved with the session.
    void setPage (int newPage);
    int getPage() const { return page; }

private:
    // the panels on screen, left to right, top to bottom
    enum PanelId { osc1, osc2, mix, voice, filter, filterEnv, ampEnv, lfo, sampler, drive, reynolds, tunnel, lorentz, fourier, god, master, numPanels };
    struct Panel { const char* title; juce::Colour colour; int numKnobs; juce::Rectangle<int> bounds; int cellW = 58; };   // cellW: the width of one knob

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
    std::unique_ptr<FourierView> fourierView;
    std::unique_ptr<BoostView> boostView;
    std::unique_ptr<WindTunnel> windTunnel;
    std::unique_ptr<CymaticsView> cymatics;
    juce::TextButton tune440, tune432;
    std::unique_ptr<juce::ParameterAttachment> tuneWatcher;
    juce::TextButton lorentzOn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lorentzOnAttachment;
    void setShift (Lorentz::Shift);
    void repaintPanel (int id);
    static int pageOf (int panelId);
    int page = 1;
    std::array<juce::TextButton, 2> pageTabs;
    bool sizeRestored = false;   // the saved size is applied first, then each resize is remembered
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
