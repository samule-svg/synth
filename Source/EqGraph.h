#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <complex>
#include <functional>
#include "Equalizer.h"

// The spectral graph (shared with TAR PIT; in #07654 it shows the synth output):
//  - the live spectrum of the output (after the EQ), filled in the accent colour
//  - the EQ curve (all five bands together), drawn from the filters' exact response
//  - one node per band: drag it to set frequency (left/right) and gain (up/down),
//    scroll over it to change Q, double-click it to put the band back to 0 dB
class EqGraph : public juce::Component, private juce::Timer
{
public:
    // band colours, low to high
    static juce::Colour bandColour (int b)
    {
        static const juce::Colour c[VoidEq::numBands] = { juce::Colour (0xffe0735a), juce::Colour (0xffe0b25a), juce::Colour (0xff8fd19e),
                                                         juce::Colour (0xff6aaee6), juce::Colour (0xffb48ee0) };
        return c[juce::jlimit (0, VoidEq::numBands - 1, b)];
    }

    EqGraph (juce::AudioProcessorValueTreeState& state,
             std::function<int (float*, int)> readSamples,
             std::function<double()> getSampleRate)
        : read (std::move (readSamples)), sampleRate (std::move (getSampleRate))
    {
        for (int b = 0; b < VoidEq::numBands; ++b)
        {
            auto& band = bands[(size_t) b];
            band.freq = std::make_unique<juce::ParameterAttachment> (*state.getParameter (VoidEq::paramId (b, "freq")),
                                                                     [this, b] (float v) { bands[(size_t) b].f = v; repaint(); });
            band.gain = std::make_unique<juce::ParameterAttachment> (*state.getParameter (VoidEq::paramId (b, "gain")),
                                                                     [this, b] (float v) { bands[(size_t) b].g = v; repaint(); });
            band.q    = std::make_unique<juce::ParameterAttachment> (*state.getParameter (VoidEq::paramId (b, "q")),
                                                                     [this, b] (float v) { bands[(size_t) b].q_ = v; repaint(); });
            band.freq->sendInitialUpdate();
            band.gain->sendInitialUpdate();
            band.q->sendInitialUpdate();
        }
        onAttachment = std::make_unique<juce::ParameterAttachment> (*state.getParameter ("eq_on"),
                                                                    [this] (float v) { eqOn = v > 0.5f; repaint(); });
        onAttachment->sendInitialUpdate();

        spectrum.fill (-120.0f);
        startTimerHz (30);
    }

    ~EqGraph() override { stopTimer(); }

    std::function<void (int)> onBandSelected;   // the editor shows the selected band's knobs

    void setAccent (juce::Colour c) { accent = c; repaint(); }

    void selectBand (int b)
    {
        selected = juce::jlimit (0, VoidEq::numBands - 1, b);
        repaint();
        if (onBandSelected) onBandSelected (selected);
    }

    int getSelectedBand() const { return selected; }

    // ---- geometry: frequency <-> x, gain <-> y
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (1.0f).withTrimmedBottom (14.0f).withTrimmedLeft (26.0f); }

    float xForFreq (float f) const
    {
        const auto a = plotArea();
        return a.getX() + a.getWidth() * (std::log (f / VoidEq::minFreq) / std::log (VoidEq::maxFreq / VoidEq::minFreq));
    }
    float freqForX (float x) const
    {
        const auto a = plotArea();
        return VoidEq::minFreq * std::pow (VoidEq::maxFreq / VoidEq::minFreq, juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth()));
    }
    // the EQ axis spans +-24 dB so +-18 dB nodes stay inside the frame
    float yForGain (float db) const { const auto a = plotArea(); return a.getCentreY() - db / 24.0f * a.getHeight() * 0.5f; }
    float gainForY (float y) const  { const auto a = plotArea(); return (a.getCentreY() - y) / (a.getHeight() * 0.5f) * 24.0f; }
    // the spectrum uses its own scale: 0 dBFS at the top, -96 dB at the bottom
    float yForLevel (float db) const { const auto a = plotArea(); return a.getY() + a.getHeight() * juce::jlimit (0.0f, 1.0f, -db / 96.0f); }

    juce::Point<float> nodePosition (int b) const
    {
        const auto& band = bands[(size_t) b];
        return { xForFreq (band.f), yForGain (band.g) };
    }

    // total EQ response in dB at frequency f (as the audio hears it)
    float responseDb (float f) const
    {
        const double sr = currentRate();
        double mag = 1.0;
        for (int b = 0; b < VoidEq::numBands; ++b)
            mag *= bandMagnitude (b, f, sr);
        return (float) juce::Decibels::gainToDecibels (mag, -100.0);
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto a = plotArea();

        g.setColour (juce::Colour (0xff121315));
        g.fillRoundedRectangle (bounds, 6.0f);

        // ---- grid
        g.setFont (juce::FontOptions (10.0f));
        const int gridF[] = { 30, 40, 50, 60, 70, 80, 90, 100, 200, 300, 400, 500, 600, 700, 800, 900,
                                1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10000, 20000 };
        for (auto f : gridF)
        {
            const bool major = (f == 100 || f == 1000 || f == 10000);
            g.setColour (juce::Colour (major ? 0xff34363c : 0xff22242a));
            g.drawVerticalLine ((int) xForFreq ((float) f), a.getY(), a.getBottom());
        }
        g.setColour (juce::Colour (0xff7d818a));
        const std::pair<float, const char*> fl[] = { { 50, "50" }, { 100, "100" }, { 200, "200" }, { 500, "500" }, { 1000, "1k" },
                                                     { 2000, "2k" }, { 5000, "5k" }, { 10000, "10k" } };
        for (auto& [f, t] : fl)
            g.drawText (t, juce::Rectangle<float> (xForFreq (f) - 20.0f, a.getBottom() + 1.0f, 40.0f, 12.0f), juce::Justification::centred, false);
        for (int db = -18; db <= 18; db += 6)
        {
            g.setColour (juce::Colour (db == 0 ? 0xff3c3f46 : 0xff22242a));
            g.drawHorizontalLine ((int) yForGain ((float) db), a.getX(), a.getRight());
            g.setColour (juce::Colour (0xff7d818a));
            g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (bounds.getX() + 2.0f, yForGain ((float) db) - 6.0f, 22.0f, 12.0f),
                        juce::Justification::centredRight, false);
        }

        // ---- spectrum of the output
        {
            juce::Path spec;
            const int cols = juce::jmax (2, (int) a.getWidth() / 2);
            spec.startNewSubPath (a.getX(), a.getBottom());
            const float step = a.getWidth() / (float) cols;
            for (int i = 0; i <= cols; ++i)
            {
                const float x = a.getX() + step * (float) i;
                spec.lineTo (x, yForLevel (columnLevel (x, step)));
            }
            spec.lineTo (a.getRight(), a.getBottom());
            spec.closeSubPath();
            g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.45f), 0.0f, a.getY(), accent.withAlpha (0.08f), 0.0f, a.getBottom(), false));
            g.fillPath (spec);
            g.setColour (accent.withAlpha (0.7f));
            g.strokePath (spec, juce::PathStrokeType (1.0f));
        }

        // ---- the selected band on its own, faintly
        {
            const double sr = currentRate();
            juce::Path one;
            const int cols = juce::jmax (2, (int) a.getWidth() / 2);
            for (int i = 0; i <= cols; ++i)
            {
                const float x = a.getX() + a.getWidth() * (float) i / (float) cols;
                const float y = yForGain ((float) juce::Decibels::gainToDecibels (bandMagnitude (selected, freqForX (x), sr), -100.0));
                i == 0 ? one.startNewSubPath (x, y) : one.lineTo (x, y);
            }
            auto fill = one;
            fill.lineTo (a.getRight(), yForGain (0.0f));
            fill.lineTo (a.getX(), yForGain (0.0f));
            fill.closeSubPath();
            g.setColour (bandColour (selected).withAlpha (eqOn ? 0.16f : 0.06f));
            g.fillPath (fill);
        }

        // ---- the whole EQ curve
        {
            juce::Path curve;
            const int cols = juce::jmax (2, (int) a.getWidth() / 2);
            for (int i = 0; i <= cols; ++i)
            {
                const float x = a.getX() + a.getWidth() * (float) i / (float) cols;
                const float y = juce::jlimit (a.getY(), a.getBottom(), yForGain (responseDb (freqForX (x))));
                i == 0 ? curve.startNewSubPath (x, y) : curve.lineTo (x, y);
            }
            g.setColour (juce::Colour (0xfff4f4f6).withAlpha (eqOn ? 1.0f : 0.35f));
            g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // ---- nodes
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        for (int b = 0; b < VoidEq::numBands; ++b)
        {
            const auto p = nodePosition (b);
            const float r = b == selected ? 8.0f : 7.0f;
            g.setColour (bandColour (b).withAlpha (eqOn ? 1.0f : 0.4f));
            g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
            g.setColour (juce::Colour (0xff14161d));
            g.drawText (juce::String (b + 1), juce::Rectangle<float> (p.x - r, p.y - r, r * 2.0f, r * 2.0f), juce::Justification::centred, false);
            if (b == selected)
            {
                g.setColour (juce::Colours::white);
                g.drawEllipse (p.x - r - 2.0f, p.y - r - 2.0f, (r + 2.0f) * 2.0f, (r + 2.0f) * 2.0f, 1.5f);
            }
        }

        g.setColour (juce::Colour (0xff3a3d44));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (juce::Colour (0xff7d818a));
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (eqOn ? "OUTPUT EQ" : "OUTPUT EQ  (OFF)", a.reduced (6.0f, 4.0f), juce::Justification::topRight, false);
    }

    // ---- mouse
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = nodeAt (e.position);
        if (dragging < 0)
            return;
        selectBand (dragging);
        auto& band = bands[(size_t) dragging];
        band.freq->beginGesture();
        band.gain->beginGesture();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0)
            return;
        auto& band = bands[(size_t) dragging];
        band.freq->setValueAsPartOfGesture (juce::jlimit (VoidEq::minFreq, VoidEq::maxFreq, freqForX (e.position.x)));
        band.gain->setValueAsPartOfGesture (juce::jlimit (-VoidEq::maxGainDb, VoidEq::maxGainDb, gainForY (e.position.y)));
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging < 0)
            return;
        auto& band = bands[(size_t) dragging];
        band.freq->endGesture();
        band.gain->endGesture();
        dragging = -1;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int b = nodeAt (e.position);
        if (b >= 0)
            bands[(size_t) b].gain->setValueAsCompleteGesture (0.0f);
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        int b = nodeAt (e.position);
        if (b < 0) b = selected;
        auto& band = bands[(size_t) b];
        const float q = juce::jlimit (VoidEq::minQ, VoidEq::maxQ, band.q_ * std::pow (2.0f, w.deltaY * 1.5f));
        band.q->setValueAsCompleteGesture (q);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (nodeAt (e.position) >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }

    // nearest node within reach, or -1
    int nodeAt (juce::Point<float> p) const
    {
        int best = -1;
        float bestD = 14.0f;
        for (int b = 0; b < VoidEq::numBands; ++b)
        {
            const float d = nodePosition (b).getDistanceFrom (p);
            if (d < bestD) { bestD = d; best = b; }
        }
        return best;
    }

    // smoothed spectrum level (dB) at frequency f
    float spectrumAt (float f) const
    {
        const double sr = currentRate();
        const float bin = (float) (f / sr * fftSize);
        const int i = juce::jlimit (1, fftSize / 2 - 2, (int) bin);
        const float t = juce::jlimit (0.0f, 1.0f, bin - (float) i);
        return spectrum[(size_t) i] + (spectrum[(size_t) i + 1] - spectrum[(size_t) i]) * t;
    }

    // level to draw for the column at x, 'width' pixels wide: the loudest bin in that slice of the spectrum,
    // so narrow peaks at high frequencies (many bins per pixel) are never stepped over
    float columnLevel (float x, float width) const
    {
        const double sr = currentRate();
        const float lo = freqForX (x - width * 0.5f), hi = freqForX (x + width * 0.5f);
        const int b0 = (int) std::ceil (lo / sr * fftSize), b1 = (int) std::floor (hi / sr * fftSize);
        float level = spectrumAt (freqForX (x));   // low end: fewer bins than pixels, so interpolate
        for (int b = juce::jmax (1, b0); b <= juce::jmin (fftSize / 2 - 1, b1); ++b)
            level = juce::jmax (level, spectrum[(size_t) b]);
        return level;
    }

    // run the analyser once on whatever has arrived (the timer calls this; tests call it directly)
    void updateSpectrum()
    {
        float incoming[4096];
        bool got = false;
        for (;;)
        {
            const int n = read ? read (incoming, 4096) : 0;
            if (n <= 0) break;
            got = true;
            for (int i = 0; i < n; ++i)
            {
                history[(size_t) writePos] = incoming[i];
                writePos = (writePos + 1) % fftSize;
            }
        }

        // windowed FFT of the latest block
        std::array<std::complex<float>, fftSize> buf;
        for (int i = 0; i < fftSize; ++i)
        {
            const float w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (fftSize - 1));
            buf[(size_t) i] = { history[(size_t) ((writePos + i) % fftSize)] * w, 0.0f };
        }
        fft (buf);

        // dB per bin (a full-scale sine reads 0 dB), fast rise, slow fall
        const float norm = 4.0f / (float) fftSize;   // 2/N for the one-sided spectrum, x2 for the Hann window
        for (int i = 0; i < fftSize / 2; ++i)
        {
            const float level = juce::Decibels::gainToDecibels (std::abs (buf[(size_t) i]) * norm, -120.0f);
            auto& s = spectrum[(size_t) i];
            s = level > s ? s + (level - s) * 0.6f : s + (level - s) * (got ? 0.12f : 0.25f);
        }
        repaint();
    }

private:
    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder;   // 4096 points

    struct Band
    {
        std::unique_ptr<juce::ParameterAttachment> freq, gain, q;
        float f = 1000.0f, g = 0.0f, q_ = 1.0f;
    };

    double currentRate() const
    {
        const double sr = sampleRate ? sampleRate() : 0.0;
        return sr > 1000.0 ? sr : 48000.0;
    }

    double bandMagnitude (int b, float f, double sr) const
    {
        const auto& band = bands[(size_t) b];
        const auto c = VoidEq::design (VoidEq::bandType[b], band.f, eqOn ? band.g : 0.0f, band.q_, sr);
        return VoidEq::magnitude (c, f, sr);
    }

    // in-place radix-2 FFT
    static void fft (std::array<std::complex<float>, fftSize>& a)
    {
        for (int i = 1, j = 0; i < fftSize; ++i)
        {
            int bit = fftSize >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[(size_t) i], a[(size_t) j]);
        }
        for (int len = 2; len <= fftSize; len <<= 1)
        {
            const float ang = -juce::MathConstants<float>::twoPi / (float) len;
            const std::complex<float> wl (std::cos (ang), std::sin (ang));
            for (int i = 0; i < fftSize; i += len)
            {
                std::complex<float> w (1.0f, 0.0f);
                for (int k = 0; k < len / 2; ++k)
                {
                    const auto u = a[(size_t) (i + k)];
                    const auto v = a[(size_t) (i + k + len / 2)] * w;
                    a[(size_t) (i + k)] = u + v;
                    a[(size_t) (i + k + len / 2)] = u - v;
                    w *= wl;
                }
            }
        }
    }

    void timerCallback() override { updateSpectrum(); }

    std::function<int (float*, int)> read;
    std::function<double()> sampleRate;
    std::array<Band, VoidEq::numBands> bands;
    std::unique_ptr<juce::ParameterAttachment> onAttachment;
    bool eqOn = true;
    int selected = 1, dragging = -1;
    juce::Colour accent { 0xfff2e2a6 };

    std::array<float, fftSize> history {};
    int writePos = 0;
    std::array<float, fftSize / 2> spectrum {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EqGraph)
};
