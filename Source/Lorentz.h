#pragma once
#include <juce_core/juce_core.h>
#include <cmath>

// The γ section: a Lorentz boost. The whole instrument becomes a source moving at a fraction of the speed of light,
// and you hear it the way an observer at rest would: through the relativistic Doppler effect.
//
//   β (BETA)    the speed, as a fraction of the speed of light (0 .. 0.99 c)
//   θ (ANGLE)   the direction of motion against the line of sight: 0° = coming straight at you, 180° = going
//               straight away, 90° = passing across
//   TIME        how much of the source's clock is boosted too: 0% = only the pitch moves, 100% = everything is
//               heard at the Doppler rate (envelopes, LFO, glide and the REYNOLDS flow speed up or slow down with it)
//
//   γ = 1 / sqrt (1 - β²)                       the Lorentz factor
//   D = 1 / (γ (1 - β cos θ))                   the Doppler factor: every frequency is multiplied by D
//
// Coming towards you D > 1 (blueshift, higher); going away D < 1 (redshift, lower). Passing exactly across (90°),
// there is no classical Doppler shift at all, yet the pitch still drops by 1/γ: that is time dilation, the moving
// clock running slow. D = 1 at the angle where cos θ = (1 - 1/γ) / β.
namespace Lorentz
{
    constexpr float maxBeta = 0.99f;

    inline double gamma (double beta)
    {
        beta = juce::jlimit (0.0, (double) maxBeta, beta);
        return 1.0 / std::sqrt (1.0 - beta * beta);
    }

    inline double doppler (double beta, double angleDegrees)
    {
        beta = juce::jlimit (0.0, (double) maxBeta, beta);
        return 1.0 / (gamma (beta) * (1.0 - beta * std::cos (juce::degreesToRadians (angleDegrees))));
    }

    enum class Shift { blue, none, red };

    inline Shift shiftOf (double d) { return d > 1.0005 ? Shift::blue : d < 0.9995 ? Shift::red : Shift::none; }
    inline const char* shiftName (Shift s) { return s == Shift::blue ? "BLUESHIFT" : s == Shift::red ? "REDSHIFT" : "NO SHIFT"; }

    // The boost as the audio thread runs it: β, θ and on/off glide (in the log of D, so a sweep sounds even), and
    // switching the section on or off glides too, so nothing ever jumps.
    class Boost
    {
    public:
        void prepare (double sampleRate) { sr = sampleRate; primed = false; }

        // Advances by n samples; returns ln D (0 = no shift)
        float advance (int n, bool on, float beta, float angleDegrees)
        {
            const float target = on ? (float) std::log (doppler (beta, angleDegrees)) : 0.0f;
            const float k = 1.0f - std::exp (-(float) n / (0.06f * (float) sr));   // ~60 ms
            if (! primed) { logD = target; primed = true; }
            logD += (target - logD) * k;
            return logD;
        }

        float getLogDoppler() const { return logD; }

    private:
        double sr = 44100.0;
        bool primed = false;
        float logD = 0.0f;
    };
}
