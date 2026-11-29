#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <complex>

// V/O/I/D EQ (TAR PIT uses the same filters with five bands). In #07654 it has ten bands on the synth output.
//   band 1: low shelf   bands 2-9: bells   band 10: high shelf
// Each band is a trapezoidal state-variable filter (Simper), which stays clean while its
// frequency, gain and Q glide, so dragging a node on the graph never clicks.
namespace VoidEq
{
    constexpr int numBands = 10;
    enum class Type { lowShelf, bell, highShelf };

    inline constexpr Type  bandType[numBands]    = { Type::lowShelf, Type::bell, Type::bell, Type::bell, Type::bell,
                                                     Type::bell, Type::bell, Type::bell, Type::bell, Type::highShelf };
    // spread evenly on a log scale, about one octave apart
    inline constexpr float defaultFreq[numBands] = { 40.0f, 90.0f, 180.0f, 350.0f, 700.0f, 1400.0f, 2800.0f, 5000.0f, 8500.0f, 14000.0f };
    inline constexpr float defaultQ[numBands]    = { 0.71f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.71f };
    inline const char* const typeName[3]         = { "LOW SHELF", "BELL", "HIGH SHELF" };

    constexpr float minFreq = 20.0f, maxFreq = 20000.0f;
    constexpr float maxGainDb = 18.0f;
    constexpr float minQ = 0.3f, maxQ = 6.0f;

    // parameter IDs: eq1_freq, eq1_gain, eq1_q ... eq10_q, and eq_on
    inline juce::String paramId (int band, const char* key) { return "eq" + juce::String (band + 1) + "_" + key; }

    struct Coeffs
    {
        double g = 0.0, k = 1.0, a1 = 1.0, a2 = 0.0, a3 = 0.0, m0 = 1.0, m1 = 0.0, m2 = 0.0;
    };

    inline Coeffs design (Type type, double freq, double gainDb, double q, double sampleRate)
    {
        freq = juce::jlimit (10.0, sampleRate * 0.49, freq);
        q = juce::jmax (0.05, q);
        const double A = std::pow (10.0, gainDb / 40.0);
        double g = std::tan (juce::MathConstants<double>::pi * freq / sampleRate);

        Coeffs c;
        switch (type)
        {
            case Type::bell:
                c.k = 1.0 / (q * A);
                c.m0 = 1.0;  c.m1 = c.k * (A * A - 1.0);  c.m2 = 0.0;
                break;
            case Type::lowShelf:
                g /= std::sqrt (A);
                c.k = 1.0 / q;
                c.m0 = 1.0;  c.m1 = c.k * (A - 1.0);  c.m2 = A * A - 1.0;
                break;
            case Type::highShelf:
                g *= std::sqrt (A);
                c.k = 1.0 / q;
                c.m0 = A * A;  c.m1 = c.k * (1.0 - A) * A;  c.m2 = 1.0 - A * A;
                break;
        }
        c.g = g;
        c.a1 = 1.0 / (1.0 + g * (g + c.k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        return c;
    }

    // exact response of the digital filter at frequency f (used to draw the curve)
    inline double magnitude (const Coeffs& c, double f, double sampleRate)
    {
        const double w = std::tan (juce::MathConstants<double>::pi * juce::jmin (f, sampleRate * 0.4999) / sampleRate);
        const std::complex<double> s (0.0, w / c.g);
        const auto den = s * s + c.k * s + 1.0;
        return std::abs (c.m0 + c.m1 * s / den + c.m2 / den);
    }

    // one band, stereo
    struct Svf
    {
        double ic1[2] {}, ic2[2] {};

        void reset() { ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0.0; }

        inline float process (int ch, float in, const Coeffs& c)
        {
            const double v0 = in;
            const double v3 = v0 - ic2[ch];
            const double v1 = c.a1 * ic1[ch] + c.a2 * v3;
            const double v2 = ic2[ch] + c.a2 * ic1[ch] + c.a3 * v3;
            ic1[ch] = 2.0 * v1 - ic1[ch];
            ic2[ch] = 2.0 * v2 - ic2[ch];
            return (float) (c.m0 * v0 + c.m1 * v1 + c.m2 * v2);
        }
    };

    struct BandSettings
    {
        float freq = 1000.0f, gainDb = 0.0f, q = 1.0f;
    };

    // The bands with smoothing. Turning the EQ off glides every gain to 0 dB (flat),
    // then stops processing, so switching it never clicks.
    class Equalizer
    {
    public:
        void prepare (double newSampleRate)
        {
            sampleRate = newSampleRate;
            // two-stage glide (two one-poles in a row), applied every 'updateEvery' samples: it starts gently
            // instead of jumping, which is what keeps big gain and Q moves from clicking (about 60 ms to settle)
            glide = (float) (1.0 - std::exp (-(double) updateEvery / (0.02 * sampleRate)));
            primed = false;
            for (auto& b : bands) b.reset();
        }

        void setTargets (bool on, const std::array<BandSettings, numBands>& settings)
        {
            for (int b = 0; b < numBands; ++b)
            {
                target[(size_t) b].logFreq = std::log2 (juce::jlimit (minFreq, maxFreq, settings[(size_t) b].freq));
                target[(size_t) b].gainDb  = on ? juce::jlimit (-maxGainDb, maxGainDb, settings[(size_t) b].gainDb) : 0.0f;
                target[(size_t) b].logQ    = std::log2 (juce::jlimit (minQ, maxQ, settings[(size_t) b].q));   // Q glides evenly on a log scale
            }
            if (! primed)
            {
                now = mid = target;
                primed = true;
                countdown = 0;
            }
        }

        void process (float* left, float* right, int n)
        {
            if (isFlat())
            {
                // nothing to do; keep the filters empty so they start cleanly next time
                if (! idle) { for (auto& b : bands) b.reset(); idle = true; }
                now = mid = target;
                return;
            }
            if (idle) countdown = 0;   // waking up: work out the filters straight away
            idle = false;

            for (int i = 0; i < n; ++i)
            {
                if (--countdown <= 0)
                {
                    countdown = updateEvery;
                    for (int b = 0; b < numBands; ++b)
                    {
                        auto& m = mid[(size_t) b];
                        auto& s = now[(size_t) b];
                        const auto& t = target[(size_t) b];
                        m.logFreq += (t.logFreq - m.logFreq) * glide;   s.logFreq += (m.logFreq - s.logFreq) * glide;
                        m.gainDb  += (t.gainDb  - m.gainDb)  * glide;   s.gainDb  += (m.gainDb  - s.gainDb)  * glide;
                        m.logQ    += (t.logQ    - m.logQ)    * glide;   s.logQ    += (m.logQ    - s.logQ)    * glide;
                        coeffs[(size_t) b] = design (bandType[b], std::exp2 ((double) s.logFreq), s.gainDb, std::exp2 ((double) s.logQ), sampleRate);
                    }
                }

                float l = left[i];
                float r = right != nullptr ? right[i] : 0.0f;
                for (int b = 0; b < numBands; ++b)
                {
                    l = bands[(size_t) b].process (0, l, coeffs[(size_t) b]);
                    if (right != nullptr)
                        r = bands[(size_t) b].process (1, r, coeffs[(size_t) b]);
                }
                left[i] = l;
                if (right != nullptr) right[i] = r;
            }
        }

    private:
        struct State { float logFreq = 10.0f, gainDb = 0.0f, logQ = 0.0f; };

        bool isFlat() const
        {
            for (int b = 0; b < numBands; ++b)
                if (std::abs (now[(size_t) b].gainDb) > 0.005f || std::abs (mid[(size_t) b].gainDb) > 0.005f || std::abs (target[(size_t) b].gainDb) > 0.0f)
                    return false;
            return true;
        }

        static constexpr int updateEvery = 8;
        double sampleRate = 44100.0;
        float glide = 0.1f;
        int countdown = 0;
        bool primed = false, idle = true;
        std::array<State, numBands> now {}, mid {}, target {};
        std::array<Coeffs, numBands> coeffs {};
        std::array<Svf, numBands> bands {};
    };
}
