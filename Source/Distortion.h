#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <vector>

// The DRIVE section: distortion on the whole synth, after the voices and before the master volume and EQ.
//
//   input -> [ 4x oversampled: emphasis (AGGRO) -> DRIVE gain -> shaper -> (INFERNO) -> GRIT (bits + rate) -> TONE -> MIX with dry ]
//         -> back to the host rate -> OUTPUT
//
// INFERNO stacks a second stage after the shaper, like a high-gain amp: +12 dB more gain, the lows split off first
// (so chords and bass do not turn to mush; the clean lows are added back after), and part of the signal is
// rectified, which adds an octave-up fuzz and strong even harmonics. Its level is compensated and it crossfades
// in and out.
//
// Everything that distorts runs at four times the sample rate, so the new harmonics do not fold back as
// out-of-tune whistles. The dry signal is mixed in inside the oversampled stage, so it passes the same
// filters as the distorted one and MIX never sounds hollow (no comb filtering).
namespace Drive
{
    enum class Type { soft, hard, tube, fold };

    struct Settings
    {
        bool on = false;
        Type type = Type::soft;
        float drive = 0.3f;        // 0..1 -> 0..+36 dB into the shaper
        float aggression = 0.0f;   // 0..1: brighter into the shaper (highs distort first) and lopsided (even harmonics)
        float grit = 0.0f;         // 0..1: fewer bits (16 -> 4) and a lower sample rate (1/1 -> 1/16)
        float tone = 20000.0f;     // Hz, low-pass after the shaper
        float mix = 1.0f;          // 0 = clean, 1 = all distortion
        float outputDb = 0.0f;
        bool inferno = false;      // INFERNO: a second, rectifying stage after the first (see below)
    };

    inline float shape (Type t, float x)
    {
        switch (t)
        {
            case Type::soft: return std::tanh (x);
            case Type::hard: return juce::jlimit (-1.0f, 1.0f, x);
            case Type::tube: return x >= 0.0f ? std::tanh (x) : 0.6f * std::tanh (x / 0.6f);   // squashes the negative side harder
            case Type::fold: return std::sin (x);                                                  // folds back over and over as it is pushed
        }
        return x;
    }

    class Processor
    {
    public:
        static constexpr int osOrder = 2;   // 2^2 = 4x oversampling

        void prepare (double newSampleRate, int maxBlock)
        {
            sr = newSampleRate;
            os.initProcessing ((size_t) maxBlock);
            os.reset();
            const double osr = sr * (1 << osOrder);
            emphasisA = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 1500.0 / osr));
            dcA = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 10.0 / osr));
            smoothK = (float) (1.0 - std::exp (-1.0 / (0.02 * osr)));   // knobs glide over ~20 ms
            fadeStep = (float) (1.0 / (0.02 * sr));                     // on/off fades over 20 ms
            typeStep = (float) (1.0 / (0.01 * osr));                    // a new type crossfades in over 10 ms
            infernoStep = (float) (1.0 / (0.03 * osr));                 // INFERNO crossfades over 30 ms
            infernoLowA = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 180.0 / osr));
            infernoAmount = 0.0f;
            for (auto& c : ch) c = {};
            primed = false;
            onAmount = 0.0f;
            dryL.assign ((size_t) maxBlock, 0.0f);   // sized here, never on the audio thread
            dryR.assign ((size_t) maxBlock, 0.0f);
        }

        bool isActive() const { return onAmount > 0.0f; }

        // Processes left/right in place (n <= maxBlock given to prepare)
        void process (float* left, float* right, int n, const Settings& s)
        {
            const float onTarget = s.on ? 1.0f : 0.0f;
            if (! s.on && onAmount <= 0.0f)
            {
                primed = false;   // switched off: nothing to do, and start fresh next time
                return;
            }

            // knob targets (glided per oversampled sample below)
            Target t;
            t.gain = std::pow (10.0f, s.drive * 36.0f / 20.0f);
            t.comp = 1.0f / std::sqrt (t.gain);                       // keeps the loudness roughly steady as DRIVE goes up
            t.emphasis = s.aggression * 3.0f;                         // up to +12 dB of highs into the shaper
            t.bias = s.aggression * 0.5f;
            t.mix = s.mix;
            t.grit = s.grit;
            t.toneG = std::tan (juce::MathConstants<float>::pi * juce::jlimit (200.0f, 20000.0f, s.tone) / (float) (sr * (1 << osOrder)));
            if (! primed)
            {
                now = t; primed = true; for (auto& c : ch) c = {}; os.reset();
                type = previousType = s.type; typeFade = 1.0f;
                infernoAmount = s.inferno ? 1.0f : 0.0f;
            }
            if (s.type != type) { previousType = type; type = s.type; typeFade = 0.0f; }   // switching type: blend, never jump

            n = juce::jmin (n, (int) dryL.size());
            std::copy (left, left + n, dryL.begin());     // the clean input, for the on/off fade
            std::copy (right, right + n, dryR.begin());

            float* chans[2] = { left, right };
            juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);
            auto up = os.processSamplesUp (block);
            const int m = (int) up.getNumSamples();
            float* u[2] = { up.getChannelPointer (0), up.getChannelPointer (1) };

            for (int i = 0; i < m; ++i)
            {
                now.gain     += (t.gain - now.gain) * smoothK;
                now.comp     += (t.comp - now.comp) * smoothK;
                now.emphasis += (t.emphasis - now.emphasis) * smoothK;
                now.bias     += (t.bias - now.bias) * smoothK;
                now.mix      += (t.mix - now.mix) * smoothK;
                now.grit     += (t.grit - now.grit) * smoothK;
                now.toneG    += (t.toneG - now.toneG) * smoothK;

                const float bits = 16.0f - 12.0f * now.grit;
                const float step = std::exp2 (1.0f - bits);   // quantiser step for that many bits
                const int hold = (1 + (int) (now.grit * now.grit * 15.0f)) << osOrder;
                const float biasOut = shape (type, now.bias), biasOutPrev = shape (previousType, now.bias);
                const float fade = typeFade;
                typeFade = juce::jmin (1.0f, typeFade + typeStep);
                const float a1 = 1.0f / (1.0f + now.toneG * (now.toneG + 1.4142f)), a2 = now.toneG * a1, a3 = now.toneG * a2;
                const float infernoTarget = s.inferno ? 1.0f : 0.0f;
                infernoAmount = infernoTarget > infernoAmount ? juce::jmin (1.0f, infernoAmount + infernoStep)
                                                              : juce::jmax (0.0f, infernoAmount - infernoStep);

                for (int c = 0; c < 2; ++c)
                {
                    auto& st = ch[c];
                    const float dry = u[c][i];

                    // AGGRO: boost the highs going in, so they break up first and harder
                    st.emph += emphasisA * (dry - st.emph);
                    float x = dry + now.emphasis * (dry - st.emph);

                    // DRIVE and the shaper (the bias makes it lopsided; its own offset is taken off again)
                    const float in = x * now.gain + now.bias;
                    float y = shape (type, in) - biasOut;
                    if (fade < 1.0f)
                        y = (shape (previousType, in) - biasOutPrev) + fade * (y - (shape (previousType, in) - biasOutPrev));
                    y *= now.comp;

                    // INFERNO: split off the lows, push the rest through a rectifying second stage, add the lows back
                    if (infernoAmount > 0.0f)
                    {
                        st.infLow += infernoLowA * (y - st.infLow);
                        const float highs = y - st.infLow;
                        const float pushed = highs * 4.0f;                                    // +12 dB into the second stage
                        const float fire = std::tanh (2.5f * (pushed + 0.6f * std::abs (pushed))) * 0.3f;    // |x|: octave-up fuzz
                        const float hot = st.infLow * 0.5f + fire;
                        y += infernoAmount * (hot - y);
                    }

                    // GRIT: hold each value for a while (lower sample rate), then round to fewer bits
                    if (now.grit > 0.001f)
                    {
                        if (--st.holdCount <= 0) { st.held = y; st.holdCount = hold; }
                        y = std::round (st.held / step) * step;
                    }

                    // any DC the lopsided shaping leaves behind
                    st.dc += dcA * (y - st.dc);
                    y -= st.dc;

                    // TONE: 2-pole low-pass (state-variable filter)
                    const float v3 = y - st.ic2;
                    const float v1 = a1 * st.ic1 + a2 * v3;
                    const float v2 = st.ic2 + a2 * st.ic1 + a3 * v3;
                    st.ic1 = 2.0f * v1 - st.ic1;
                    st.ic2 = 2.0f * v2 - st.ic2;
                    y = v2;

                    u[c][i] = dry + now.mix * (y - dry);
                }
            }

            os.processSamplesDown (block);

            // OUTPUT, and the fade when the section is switched on or off
            const float outGain = juce::Decibels::decibelsToGain (s.outputDb);
            for (int i = 0; i < n; ++i)
            {
                onAmount = onTarget > onAmount ? juce::jmin (onTarget, onAmount + fadeStep) : juce::jmax (onTarget, onAmount - fadeStep);
                outNow += (outGain - outNow) * fadeStep * 2.0f;
                for (int c = 0; c < 2; ++c)
                {
                    float& v = chans[c][i];
                    const float processed = v * outNow;
                    v = dryCopy (c, i) + onAmount * (processed - dryCopy (c, i));
                }
            }
        }

    private:
        float dryCopy (int c, int i) const { return c == 0 ? dryL[(size_t) i] : dryR[(size_t) i]; }

        struct Target { float gain = 1, comp = 1, emphasis = 0, bias = 0, mix = 1, grit = 0, toneG = 1; };
        struct Channel { float emph = 0, held = 0, dc = 0, ic1 = 0, ic2 = 0, infLow = 0; int holdCount = 0; };

        juce::dsp::Oversampling<float> os { 2, (size_t) osOrder, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false };
        double sr = 44100.0;
        float emphasisA = 0.1f, dcA = 0.001f, smoothK = 0.01f, fadeStep = 0.001f;
        float onAmount = 0.0f, outNow = 1.0f, typeFade = 1.0f, typeStep = 0.01f;
        float infernoAmount = 0.0f, infernoStep = 0.001f, infernoLowA = 0.01f;
        Type type = Type::soft, previousType = Type::soft;
        bool primed = false;
        Target now;
        Channel ch[2];
        std::vector<float> dryL, dryR;
    };
}
