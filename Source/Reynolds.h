#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <array>
#include <cmath>

// The REYNOLDS section: how chaotic the pitch is, modelled on the three regimes of fluid flow.
//
//   LAMINAR       Re < 2300         the pitch drifts smoothly, slowly and predictably
//   TRANSITIONAL  2300 <= Re < 4000 mostly calm, with bursts of turbulence ("puffs") that come more often
//                                   as Re rises: the share of time spent turbulent (the intermittency) goes
//                                   from 0 to 1 across the range, as it does in a real pipe
//   TURBULENT     Re >= 4000        fully chaotic: a Lorenz attractor (the classic chaotic system, never
//                                   repeating) plus a cascade of eddies at six speeds, each an octave apart,
//                                   with Kolmogorov's -5/3 energy spectrum (big slow eddies carry the most
//                                   energy, small fast ones less); it grows stronger as Re rises
//
// One flow for the whole instrument: every note follows the same "current", and the editor draws it.
namespace Reynolds
{
    constexpr float laminarLimit = 2300.0f, turbulentLimit = 4000.0f;
    constexpr float minRe = 100.0f, maxRe = 100000.0f;

    enum class Regime { laminar, transitional, turbulent };

    inline Regime regimeOf (float re)
    {
        return re < laminarLimit ? Regime::laminar : re < turbulentLimit ? Regime::transitional : Regime::turbulent;
    }

    inline const char* regimeName (Regime r)
    {
        return r == Regime::laminar ? "LAMINAR" : r == Regime::transitional ? "TRANSITIONAL" : "TURBULENT";
    }

    // 0 below 2300, 1 at 4000 and above, smooth in between (on a log scale)
    inline float intermittency (float re)
    {
        const float t = juce::jlimit (0.0f, 1.0f, std::log (re / laminarLimit) / std::log (turbulentLimit / laminarLimit));
        return t * t * (3.0f - 2.0f * t);
    }

    // how strong fully developed turbulence is: 0.75 at Re 4000, 1.5 at Re 100000
    inline float turbulenceStrength (float re)
    {
        const float t = juce::jlimit (0.0f, 1.0f, std::log (re / turbulentLimit) / std::log (maxRe / turbulentLimit));
        return 0.75f + 0.75f * t;
    }

    class Flow
    {
    public:
        static constexpr int historySize = 512;    // what the editor's graph shows
        static constexpr double historyRate = 200.0; // values per second (so about 2.5 s on show)

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            x = 1.0; y = 1.0; z = 20.0;
            for (auto& o : octaves) o = {};
            burst = 0.0f; burstOn = false; phase = 0.0;
            reNow = -1.0f;
            historyClock = 0.0;
        }

        // Advances the flow by n samples and returns the pitch offset in semitones.
        // re: Reynolds number; depthCents: the largest offset; speed: flow velocity (1 = normal)
        float advance (int n, float re, float depthCents, float speed)
        {
            const double dt = (double) n / sr * (double) speed;
            const float k = 1.0f - std::exp (-(float) n / (0.05f * (float) sr));   // Re glides over ~50 ms (on a log scale)
            const float logRe = std::log (juce::jlimit (minRe, maxRe, re));
            if (reNow < 0.0f) reNow = logRe;
            reNow += (logRe - reNow) * k;
            const float r = std::exp (reNow);

            // ---- laminar: one smooth, slow, orderly wave (gets a little livelier as Re approaches the transition)
            phase += dt * (0.25 + 0.35 * juce::jlimit (0.0, 1.0, (double) r / laminarLimit));
            phase -= std::floor (phase);
            const float laminar = 0.22f * (float) std::sin (juce::MathConstants<double>::twoPi * phase);

            // ---- turbulence: Lorenz attractor (chaotic) + an eddy cascade with Kolmogorov's -5/3 spectrum
            const int steps = juce::jmax (1, (int) std::ceil (dt / 0.004));
            const double h = dt * 1.6 / steps;   // ~1.6 "Lorenz seconds" per second of flow: motions of about a second
            for (int s = 0; s < steps; ++s)
            {
                const double dx = 10.0 * (y - x), dy = x * (28.0 - z) - y, dz = x * y - 8.0 / 3.0 * z;
                x += dx * h; y += dy * h; z += dz * h;
            }
            float eddies = 0.0f;
            for (int o = 0; o < numOctaves; ++o)
            {
                auto& e = octaves[(size_t) o];
                const double f = 0.6 * std::pow (2.0, o);              // eddy turnover rate, Hz
                e.clock += dt * f;
                if (e.clock >= 1.0) { e.clock -= std::floor (e.clock); e.target = random.nextFloat() * 2.0f - 1.0f; }
                const float a = 1.0f - (float) std::exp (-dt * f * 6.0);
                e.mid += (e.target - e.mid) * a;
                e.value += (e.mid - e.value) * a;                     // two smoothing stages: no corners
                eddies += e.value * std::pow (2.0f, -(float) o / 3.0f);   // amplitude per octave ~ f^(-1/3): energy ~ f^(-5/3)
            }
            const float turbulence = 0.55f * (float) (x / 18.0) + 0.6f * eddies;

            // ---- intermittency: turbulence comes in bursts, as often as the transition has progressed
            const float g = intermittency (r);
            const double onRate = g * 3.0, offRate = (1.0 - g) * 3.0;  // switches per second
            if (! burstOn && random.nextDouble() < onRate * dt) burstOn = true;
            else if (burstOn && random.nextDouble() < offRate * dt) burstOn = false;
            if (g >= 0.999f) burstOn = true;
            if (g <= 0.001f) burstOn = false;
            const float bk = 1.0f - (float) std::exp (-dt / 0.08);
            burst += ((burstOn ? 1.0f : 0.0f) - burst) * bk;

            const float strength = r >= turbulentLimit ? turbulenceStrength (r) : 0.75f;   // the bursts of the transition are already full turbulence
            float m = laminar * (1.0f - 0.6f * burst) + strength * burst * turbulence;
            m = std::tanh (m);                                        // never beyond the depth
            const float cents = m * depthCents;

            // ---- for the editor's graph (lock-free: the audio thread writes, the editor reads)
            historyClock += (double) n / sr;
            while (historyClock >= 1.0 / historyRate)
            {
                historyClock -= 1.0 / historyRate;
                const int w = writeIndex.load (std::memory_order_relaxed);
                history[(size_t) w].store (cents, std::memory_order_relaxed);
                writeIndex.store ((w + 1) % historySize, std::memory_order_release);
            }
            return cents * 0.01f;
        }

        // the last 'count' values (oldest first), in cents
        void readHistory (float* dest, int count) const
        {
            const int w = writeIndex.load (std::memory_order_acquire);
            for (int i = 0; i < count; ++i)
                dest[i] = history[(size_t) ((w - count + i + historySize * 2) % historySize)].load (std::memory_order_relaxed);
        }

    private:
        static constexpr int numOctaves = 6;
        struct Eddy { double clock = 0.0; float target = 0.0f, mid = 0.0f, value = 0.0f; };

        double sr = 44100.0;
        double x = 1.0, y = 1.0, z = 20.0, phase = 0.0, historyClock = 0.0;
        std::array<Eddy, numOctaves> octaves {};
        float burst = 0.0f, reNow = -1.0f;
        bool burstOn = false;
        juce::Random random { 2300 };
        std::array<std::atomic<float>, historySize> history {};
        std::atomic<int> writeIndex { 0 };
    };
}
