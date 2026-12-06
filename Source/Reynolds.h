#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <array>
#include <cmath>
#include <vector>
#include <algorithm>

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
            shownBurst.store (burst, std::memory_order_relaxed);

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

        // how turbulent the flow is right now, 0 (calm) .. 1 (a burst / fully turbulent), for the wind tunnel
        float getBurst() const { return shownBurst.load (std::memory_order_relaxed); }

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
        std::atomic<float> shownBurst { 0.0f };
    };

    // The wind tunnel under the REYNOLDS panel: smoke carried by air past a cylinder, the way flow is shown in a
    // real wind tunnel. Laminar: the smoke lines bend smoothly round the cylinder and close up again behind it.
    // Transitional: during the flow's bursts, vortices peel off the cylinder in turn (a Kármán vortex street) and the
    // wake stirs. Turbulent: the vortex street never stops, and the wake is chaotic, more so as Re rises.
    // It is driven by the same flow as the sound (its bursts), so what you see is what you hear.
    // Units: the tunnel is 1 high (y from -0.5 to 0.5) and 'length' long; the air flows to the right.
    class Tunnel
    {
    public:
        static constexpr int lanes = 11, perLane = 22, numParticles = lanes * perLane, trail = 7;
        static constexpr float cylinderX = 0.42f, radius = 0.13f;

        struct Pt { float x = 0, y = 0; };
        struct Particle { float x = 0, y = 0, tu = 0, tv = 0; std::array<Pt, trail> past {}; int age = 0; int lane = 0; };
        struct Vortex { float x, y, strength; };

        explicit Tunnel (float tunnelLength = 2.0f) : length (tunnelLength)
        {
            for (int i = 0; i < numParticles; ++i)
            {
                auto& p = particles[(size_t) i];
                p.lane = i % lanes;
                respawn (p, random.nextFloat() * length);
            }
        }

        void setLength (float l) { length = juce::jmax (1.0f, l); }
        float getLength() const { return length; }

        // dt: seconds; burst: 0..1 from the flow; speed: the SPEED knob
        void advance (float dt, float re, float burst, float speed)
        {
            const float u0 = 0.45f * std::sqrt (juce::jlimit (0.1f, 10.0f, speed));   // air speed (tunnel heights per second)
            const float strength = re >= turbulentLimit ? turbulenceStrength (re) / 0.75f : 1.0f;
            const float agitation = burst * strength;                                 // 0 calm .. 2 at Re 100 000
            U = u0;

            // vortex shedding (Strouhal number 0.21), only while turbulent
            shedClock += dt * 0.21f * u0 / (2.0f * radius);
            if (shedClock >= 0.5f)
            {
                shedClock -= 0.5f;
                if (agitation > 0.05f && vortices.size() < 24)
                {
                    const float side = shedTop ? 1.0f : -1.0f;      // top: clockwise (negative), bottom: anticlockwise
                    vortices.push_back ({ cylinderX + radius * 1.3f, side * radius * 0.75f, -side * 3.2f * u0 * radius * juce::jmin (1.4f, agitation) });
                }
                shedTop = ! shedTop;
            }
            for (auto& v : vortices)
            {
                v.x += 0.8f * u0 * dt;
                v.y *= 1.0f - 0.15f * dt;
                v.strength *= std::exp (-dt / 2.0f);
            }
            vortices.erase (std::remove_if (vortices.begin(), vortices.end(), [this] (const Vortex& v) { return v.x > length + 0.3f; }), vortices.end());

            // the smoke
            const float sigma = 0.16f * u0 * agitation;
            for (auto& p : particles)
            {
                auto vel = velocity (p.x, p.y);
                // small eddies: a random, smoothly changing push, strongest in the wake behind the cylinder
                const float wake = 0.25f + 0.75f * juce::jlimit (0.0f, 1.0f, (p.x - cylinderX) / 0.4f);
                const float decay = std::exp (-dt * 2.5f);
                p.tu = p.tu * decay + sigma * wake * std::sqrt (dt) * 2.2f * gauss();
                p.tv = p.tv * decay + sigma * wake * std::sqrt (dt) * 2.2f * gauss();
                p.x += (vel.x + p.tu) * dt;
                p.y += (vel.y + p.tv) * dt;
                for (int k = trail - 1; k > 0; --k) p.past[(size_t) k] = p.past[(size_t) k - 1];
                p.past[0] = { p.x, p.y };
                ++p.age;
                const float dx = p.x - cylinderX;
                if (p.x > length + 0.05f || std::abs (p.y) > 0.5f || dx * dx + p.y * p.y < radius * radius * 0.9f)
                    respawn (p, 0.0f);
            }
        }

        // the air's velocity at a point: steady flow round the cylinder (potential flow) plus the shed vortices
        Pt velocity (float x, float y) const
        {
            const float dx = x - cylinderX, r2 = juce::jmax (radius * radius, dx * dx + y * y);
            const float k = radius * radius / (r2 * r2);
            float u = U * (1.0f - k * (dx * dx - y * y)), v = -U * 2.0f * k * dx * y;
            for (const auto& w : vortices)
            {
                const float rx = x - w.x, ry = y - w.y, rr = rx * rx + ry * ry + 1.0e-5f;
                const float f = w.strength / (juce::MathConstants<float>::twoPi * rr) * (1.0f - std::exp (-rr / (0.6f * radius * radius)));
                u -= f * ry;
                v += f * rx;
            }
            v *= 1.0f - std::pow (juce::jmin (1.0f, std::abs (y) / 0.5f), 6.0f);   // the walls
            return { u, v };
        }

        // how stirred the wake is: the average sideways speed of the smoke behind the cylinder, against the air speed
        float wakeAgitation() const
        {
            double sum = 0.0; int n = 0;
            for (const auto& p : particles)
                if (p.x > cylinderX + 2.0f * radius && p.age > trail)
                {
                    sum += std::abs (p.past[0].y - p.past[1].y);
                    ++n;
                }
            return n > 0 && U > 0.0f ? (float) (sum / n) / (U / 30.0f) : 0.0f;   // per frame at 30 frames a second
        }

        const std::array<Particle, numParticles>& getParticles() const { return particles; }
        const std::vector<Vortex>& getVortices() const { return vortices; }

    private:
        void respawn (Particle& p, float x)
        {
            p.x = x;
            p.y = -0.5f + (p.lane + 0.5f + 0.15f * (random.nextFloat() - 0.5f)) / (float) lanes;
            const float dx = p.x - cylinderX;
            if (dx * dx + p.y * p.y < radius * radius) p.x = 0.0f;
            p.tu = p.tv = 0.0f;
            p.past.fill ({ p.x, p.y });
            p.age = 0;
        }

        float gauss()
        {
            const float a = juce::jmax (1.0e-7f, random.nextFloat()), b = random.nextFloat();
            return std::sqrt (-2.0f * std::log (a)) * std::cos (juce::MathConstants<float>::twoPi * b);
        }

        float length, U = 0.45f, shedClock = 0.0f;
        bool shedTop = true;
        std::array<Particle, numParticles> particles {};
        std::vector<Vortex> vortices;
        juce::Random random { 4000 };
    };
}
