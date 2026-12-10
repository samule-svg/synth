#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

// The STRING THEORY section: every note also plucks a closed string that lives in a spacetime with some of its
// dimensions curled up small. What you hear is the string's mass spectrum, played as partials over the note.
//
// A closed string on a circle of radius R (string units, α' = 1) has, for each curled-up dimension i, a momentum
// number n_i (how many waves of motion fit round the circle) and a winding number w_i (how many times the string
// is wrapped round it), plus its own vibration level N. Its mass is (schematically)
//
//     M² = N + Σ_i [ (n_i / R)² + (w_i R)² ]
//
// so momentum states get heavier as the circle shrinks and winding states get lighter, and the whole spectrum is
// unchanged when R is swapped for 1/R with n and w swapped: T-duality. R = 1 is the self-dual radius.
//
//   RADIUS     R, from 0.25 to 4 (1 = self-dual; 0.5 and 2 sound the same, and so on)
//   DIMS       how many dimensions are curled up, 1 to 6 (6: the six of superstring theory's Calabi-Yau space)
//   TENSION    the string tension: brighter (high partials louder) as it rises
//   COUPLING   the string coupling g_s: interactions split each degenerate level into two, so the partials beat
//              and spread in stereo
//   DECAY      how long the string rings (seconds, for the lowest partial; higher ones die sooner)
//   MIX        how loud the string is against the synth
//
// The partials are the 16 lightest distinct masses above zero (massless states are left out: they would not
// sound), relative to the lightest one, which sits at the note's pitch. A level's loudness grows with how many
// states share it (its degeneracy) and falls with its mass, more steeply at low tension.
namespace Strings
{
    constexpr int maxModes = 16;
    constexpr float minRadius = 0.25f, maxRadius = 4.0f;
    constexpr int maxDims = 6, maxN = 4, maxQuantum = 3;

    struct Mode
    {
        float mass2 = 0.0f;     // M²
        float ratio = 1.0f;     // M / M_lightest: the partial's frequency over the note's
        float amp = 0.0f;       // loudness (all of them add up to 1)
        float degeneracy = 1.0f;
        int n = 0, w = 0, N = 0;  // one state of this level (for the labels): momentum and winding on one circle, vibration level
    };

    struct Spectrum
    {
        std::array<Mode, maxModes> modes {};
        int count = 0;
    };

    // The spectrum for a radius, number of curled-up dimensions and tension. No memory is allocated (the audio
    // thread calls it), and it is the same function the editor uses for its graphs.
    inline void compute (float radius, int dims, float tension, Spectrum& out)
    {
        radius = juce::jlimit (minRadius, maxRadius, radius);
        dims = juce::jlimit (1, maxDims, dims);
        struct Level { float m2; float deg; int n, w; };
        constexpr int keep = 48;                                        // the lightest levels kept at each step
        constexpr int circleMax = (2 * maxQuantum + 1) * (2 * maxQuantum + 1);
        auto same = [] (float a, float b) { return std::abs (a - b) <= 1.0e-4f * (1.0f + a); };

        // sorts candidates by mass, merges equal masses (adding up their degeneracy), keeps the lightest 'limit'
        auto settle = [same] (Level* c, int num, Level* dest, int limit)
        {
            std::sort (c, c + num, [] (const Level& x, const Level& y) { return x.m2 < y.m2; });
            int kept = 0;
            for (int i = 0; i < num; ++i)
            {
                if (kept > 0 && same (dest[kept - 1].m2, c[i].m2)) { dest[kept - 1].deg = juce::jmin (1.0e9f, dest[kept - 1].deg + c[i].deg); continue; }
                if (kept == limit) break;
                dest[kept++] = c[i];
            }
            return kept;
        };

        // one circle: every (n, w) with |n|, |w| <= 3
        std::array<Level, circleMax> raw {}, circle {};
        int rawCount = 0;
        for (int n = -maxQuantum; n <= maxQuantum; ++n)
            for (int w = -maxQuantum; w <= maxQuantum; ++w)
            {
                const float a = (float) n / radius, b = (float) w * radius;
                raw[(size_t) rawCount++] = { a * a + b * b, 1.0f, n, w };
            }
        const int circleCount = settle (raw.data(), rawCount, circle.data(), circleMax);

        // all the circles together: masses add, and each extra dimension multiplies the ways to make a level
        std::array<Level, keep * circleMax> cand {};
        std::array<Level, keep> levels {};
        levels[0] = { 0.0f, 1.0f, 0, 0 };
        int count = 1;
        for (int d = 0; d < dims; ++d)
        {
            int num = 0;
            for (int a = 0; a < count; ++a)
                for (int b = 0; b < circleCount; ++b)
                {
                    // the label keeps one circle's (n, w): the first one that is not at rest
                    const bool restSoFar = levels[(size_t) a].n == 0 && levels[(size_t) a].w == 0;
                    cand[(size_t) num++] = { levels[(size_t) a].m2 + circle[(size_t) b].m2, levels[(size_t) a].deg * circle[(size_t) b].deg,
                                             restSoFar ? circle[(size_t) b].n : levels[(size_t) a].n, restSoFar ? circle[(size_t) b].w : levels[(size_t) a].w };
                }
            count = settle (cand.data(), num, levels.data(), keep);
        }

        // and the string's own vibration level N (0..4); massless states do not sound
        int num = 0;
        for (int N = 0; N <= maxN; ++N)
            for (int i = 0; i < count; ++i)
            {
                const float m2 = levels[(size_t) i].m2 + (float) N;
                if (m2 > 1.0e-6f) cand[(size_t) num++] = { m2, levels[(size_t) i].deg, levels[(size_t) i].n, levels[(size_t) i].w };
            }
        std::array<Level, maxModes> all {};
        const int total = settle (cand.data(), num, all.data(), maxModes);

        out.count = total;
        if (total == 0) return;
        const float lightest = std::sqrt (all[0].m2);
        const float tilt = 2.2f - 1.8f * juce::jlimit (0.0f, 1.0f, tension);   // low tension: dark, high: bright
        float sum = 0.0f;
        for (int i = 0; i < total; ++i)
        {
            auto& m = out.modes[(size_t) i];
            const auto& l = all[(size_t) i];
            m.mass2 = l.m2;
            m.ratio = std::sqrt (l.m2) / lightest;
            m.degeneracy = l.deg;
            m.n = l.n; m.w = l.w;
            const float a = (float) l.n / radius, b = (float) l.w * radius;
            m.N = juce::jmax (0, juce::roundToInt (l.m2 - (a * a + b * b)));   // roughly: what the first circle does not explain
            m.amp = (1.0f + 0.5f * std::log (l.deg)) / std::pow (m.ratio, tilt);
            sum += m.amp;
        }
        for (int i = 0; i < total; ++i) out.modes[(size_t) i].amp /= sum;
    }

    struct Settings
    {
        bool on = false;
        float radius = 1.0f, tension = 0.5f, coupling = 0.2f, decay = 2.0f, mix = 0.5f;
        int dims = 1;
    };

    // The strings, one per note (up to 16 at once): each partial is a sine (two when the coupling splits it)
    // whose loudness rings down from the pluck.
    class Bank
    {
    public:
        static constexpr int numSlots = 16;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& s : slots) s = {};
            fade = 0.0f;
            lastRadius = -1.0f; lastDims = -1; lastTension = -1.0f;
        }

        void noteOn (int note, float velocity)
        {
            int slot = -1;
            for (int i = 0; i < numSlots; ++i) if (! slots[(size_t) i].active) { slot = i; break; }
            if (slot < 0)   // all busy: take the quietest
            {
                slot = 0;
                for (int i = 1; i < numSlots; ++i) if (slots[(size_t) i].loudness() < slots[(size_t) slot].loudness()) slot = i;
            }
            auto& s = slots[(size_t) slot];
            s.active = true; s.held = true; s.sustained = false;
            s.note = note; s.velocity = velocity; s.age = ++clock;
            for (auto& p : s.partials) { p = {}; p.env = 1.0f; p.y[0] = p.y[1] = 0.0f; p.x[0] = p.x[1] = 1.0f; }
        }

        void noteOff (int note, bool sustainPedal)
        {
            for (auto& s : slots)
                if (s.active && s.held && s.note == note)
                {
                    s.held = false;
                    s.sustained = sustainPedal;
                }
        }

        void pedalUp() { for (auto& s : slots) s.sustained = false; }
        void allOff (bool hard) { for (auto& s : slots) { s.held = s.sustained = false; if (hard) s.active = false; } }

        const Spectrum& getSpectrum() const { return spectrum; }

        // how loud each partial is right now (for the editor's spectrum graph, any thread)
        float partialLevel (int i) const { return shown[(size_t) juce::jlimit (0, maxModes - 1, i)].load (std::memory_order_relaxed); }
        int soundingStrings() const { return sounding.load (std::memory_order_relaxed); }

        // adds the strings to left/right for n samples (one control tick); pitchSemis: the instrument's pitch
        // offset right now (bend, vibrato, tuning, REYNOLDS, γ)
        void process (float* left, float* right, int n, const Settings& st, float pitchSemis)
        {
            // a new spectrum when the knobs move (at most every 4th tick while they do: it takes a moment to work out)
            ++ticksSince;
            if ((std::abs (st.radius - lastRadius) > 1.0e-4f || st.dims != lastDims || std::abs (st.tension - lastTension) > 1.0e-4f)
                && (ticksSince >= 4 || lastDims < 0))
            {
                ticksSince = 0;
                compute (st.radius, st.dims, st.tension, spectrum);
                lastRadius = st.radius; lastDims = st.dims; lastTension = st.tension;
            }
            // the whole section fades in and out over 20 ms when switched
            const float fadeTarget = st.on ? 1.0f : 0.0f;
            int active = 0;
            for (auto& s : slots) active += s.active ? 1 : 0;
            if (fade <= 0.0f && fadeTarget <= 0.0f)
            {
                if (active > 0) for (auto& s : slots) s.active = false;   // off: nothing rings on in the background
                publish (0);
                return;
            }
            const float fadeStep = (float) n / (float) (0.02 * sr);
            const float fade0 = fade;
            fade = fadeTarget > fade ? juce::jmin (1.0f, fade + fadeStep) : juce::jmax (0.0f, fade - fadeStep);
            const float gain = st.mix * 0.5f;

            const float dt = (float) n / (float) sr;
            const float pitchFactor = std::exp2 (pitchSemis / 12.0f);
            const float split = st.coupling * 0.012f;   // up to ±1.2 % per unit of mass: the degenerate level splits
            std::array<float, maxModes> levelNow {};
            int count = 0;
            for (auto& s : slots)
            {
                if (! s.active) continue;
                ++count;
                const float f0 = 440.0f * std::exp2 (((float) s.note - 69.0f) / 12.0f) * pitchFactor;
                const bool ringing = s.held || s.sustained;
                float peak = 0.0f;
                for (int k = 0; k < spectrum.count; ++k)
                {
                    const auto& m = spectrum.modes[(size_t) k];
                    auto& p = s.partials[(size_t) k];
                    const float t60 = ringing ? st.decay / std::sqrt (m.ratio) : juce::jmin (0.25f, st.decay / std::sqrt (m.ratio));
                    const float drop = std::exp (-6.9f * dt / juce::jmax (0.01f, t60));
                    const float a0 = p.env, a1 = p.env * drop;
                    p.env = a1;
                    const float amp = m.amp * s.velocity * gain;
                    peak = juce::jmax (peak, p.env);
                    if (p.env * amp < 1.0e-6f) continue;
                    levelNow[(size_t) k] += p.env * amp;
                    for (int c = 0; c < 2; ++c)   // the two halves of the split level, one leaning left, one right
                    {
                        const float detune = 1.0f + (c == 0 ? split : -split) * std::sqrt (m.mass2);
                        const float hz = f0 * m.ratio * detune;
                        if (hz >= 0.45f * (float) sr) continue;
                        const float w = juce::MathConstants<float>::twoPi * hz / (float) sr;
                        const float cw = std::cos (w), sw = std::sin (w);
                        float x = p.x[c], y = p.y[c];
                        const float panL = c == 0 ? 0.5f + 0.5f * st.coupling : 0.5f - 0.5f * st.coupling;
                        const float lG = amp * 0.5f * (1.0f + (panL - 0.5f)), rG = amp * 0.5f * (1.0f - (panL - 0.5f));
                        for (int i = 0; i < n; ++i)
                        {
                            const float env = a0 + (a1 - a0) * (float) (i + 1) / (float) n;
                            const float fd = fade0 + (fade - fade0) * (float) (i + 1) / (float) n;
                            const float nx = x * cw - y * sw;
                            y = x * sw + y * cw;
                            x = nx;
                            const float v = y * env * fd;
                            left[i] += v * lG;
                            if (right != nullptr) right[i] += v * rG;
                        }
                        const float norm = 1.0f / std::sqrt (x * x + y * y);   // keep the phasor on the unit circle
                        p.x[c] = x * norm; p.y[c] = y * norm;
                    }
                }
                if (peak < 1.0e-5f) s.active = false;   // rung out
            }
            for (int k = 0; k < maxModes; ++k) shown[(size_t) k].store (k < spectrum.count ? levelNow[(size_t) k] : 0.0f, std::memory_order_relaxed);
            sounding.store (count, std::memory_order_relaxed);
        }

    private:
        void publish (int count)
        {
            for (auto& v : shown) v.store (0.0f, std::memory_order_relaxed);
            sounding.store (count, std::memory_order_relaxed);
        }

        struct Partial { float env = 0.0f; float x[2] { 1.0f, 1.0f }; float y[2] { 0.0f, 0.0f }; };
        struct Slot
        {
            bool active = false, held = false, sustained = false;
            int note = 60; float velocity = 1.0f; uint32_t age = 0;
            std::array<Partial, maxModes> partials {};
            float loudness() const { float m = 0.0f; for (const auto& p : partials) m = juce::jmax (m, p.env); return active ? m : -1.0f; }
        };

        double sr = 44100.0;
        std::array<Slot, numSlots> slots {};
        Spectrum spectrum;
        float lastRadius = -1.0f, lastTension = -1.0f, fade = 0.0f;
        int lastDims = -1, ticksSince = 0;
        uint32_t clock = 0;
        std::array<std::atomic<float>, maxModes> shown {};
        std::atomic<int> sounding { 0 };
    };
}
