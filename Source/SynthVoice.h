#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <cstdint>
#include "Sampler.h"

// #07654 sound engine: the building blocks (oscillators, envelopes, filter) and one voice.
// The processor (PluginProcessor.cpp) reads the parameters, smooths them, and hands every voice a
// TickParams once per control tick (at most 16 samples); the voices do the per-sample work.
namespace Synth
{
    constexpr int maxUnison      = 8;
    constexpr int maxPolyphony   = 16;
    constexpr int numVoiceSlots  = maxPolyphony + 8;   // spare slots let stolen voices fade out instead of clicking
    constexpr int controlInterval = 16;                // samples per control tick (filter, pitch, LFO updates)

    enum class Wave       { sine, triangle, saw, square };
    enum class FilterType { lp24, lp12, hp12, bp12 };
    enum class LfoWave    { sine, triangle, saw, square, sampleHold };
    enum class VoiceMode  { poly, mono, legato };

    // ---------------- oscillators ----------------

    // 2048-point sine table, shared by every voice (std::sin per sample would cost far more)
    struct SineTable
    {
        static constexpr int size = 2048;
        std::array<float, size + 1> t {};
        SineTable()
        {
            for (int i = 0; i <= size; ++i)
                t[(size_t) i] = (float) std::sin (juce::MathConstants<double>::twoPi * i / size);
        }
        static const SineTable& get() { static const SineTable s; return s; }
        inline float at (float phase) const   // phase 0..1
        {
            const float x = phase * (float) size;
            const int i = juce::jlimit (0, size - 1, (int) x);
            const float f = x - (float) i;
            return t[(size_t) i] + f * (t[(size_t) i + 1] - t[(size_t) i]);
        }
    };

    // PolyBLEP: smooths the jump in a saw or square so it does not alias (fold back as harsh tones)
    inline float polyBlep (float t, float dt)
    {
        if (t < dt)        { t /= dt;          return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    inline float waveSample (Wave w, float phase, float dt, float pw)
    {
        switch (w)
        {
            case Wave::sine:     return SineTable::get().at (phase);
            case Wave::triangle: return 4.0f * std::abs (phase - 0.5f) - 1.0f;   // harmonics fall fast: no BLEP needed
            case Wave::saw:      return 2.0f * phase - 1.0f - polyBlep (phase, dt);
            case Wave::square:
            {
                float t2 = phase + 1.0f - pw;
                if (t2 >= 1.0f) t2 -= 1.0f;
                const float naive = phase < pw ? 1.0f : -1.0f;
                return naive + polyBlep (phase, dt) - polyBlep (t2, dt) - (2.0f * pw - 1.0f);   // minus the DC a narrow pulse has
            }
        }
        return 0.0f;
    }

    // ---------------- envelope ----------------

    struct EnvCoeffs
    {
        float attackK = 1.0f, decayK = 1.0f, sustain = 1.0f, releaseK = 1.0f;

        // times in seconds. Attack aims past 1.0 (like an analogue envelope) so it reaches the top in 'a' seconds;
        // decay and release are exponential: release reaches -60 dB after 'r' seconds.
        static EnvCoeffs make (float a, float d, float s, float r, double sr)
        {
            auto k = [sr] (double tau) { return (float) (1.0 - std::exp (-1.0 / (juce::jmax (1.0e-6, tau) * sr))); };
            EnvCoeffs c;
            c.attackK  = k (juce::jmax (0.0005f, a) / std::log (1.3 / 0.3));
            c.decayK   = k (juce::jmax (0.001f, d) / 4.6);
            c.sustain  = juce::jlimit (0.0f, 1.0f, s);
            c.releaseK = k (juce::jmax (0.002f, r) / 6.9);
            return c;
        }
    };

    struct Envelope
    {
        enum class Stage { idle, attack, decay, release };
        Stage stage = Stage::idle;
        float level = 0.0f;

        void noteOn()  { stage = Stage::attack; }                 // starts from the current level: never clicks
        void noteOff() { if (stage != Stage::idle) stage = Stage::release; }
        void reset()   { stage = Stage::idle; level = 0.0f; }
        bool isActive() const { return stage != Stage::idle; }

        inline float next (const EnvCoeffs& c)
        {
            switch (stage)
            {
                case Stage::attack:
                    level += (1.3f - level) * c.attackK;
                    if (level >= 1.0f) { level = 1.0f; stage = Stage::decay; }
                    break;
                case Stage::decay:   // decay, then sustain: it keeps following the Sustain knob while the key is held
                    level += (c.sustain - level) * c.decayK;
                    break;
                case Stage::release:
                    level -= level * c.releaseK;
                    if (level < 1.0e-4f) reset();   // -80 dB: done
                    break;
                case Stage::idle:
                    break;
            }
            return level;
        }
    };

    // ---------------- filter ----------------

    // Trapezoidal state-variable filter (Simper): stays stable and clean while the cutoff sweeps quickly
    struct SvfCoeffs { float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, k = 1.4142f; };

    inline SvfCoeffs svfDesign (float cutoff, float q, float sampleRate)
    {
        SvfCoeffs c;
        const float g = std::tan (juce::MathConstants<float>::pi * cutoff / sampleRate);
        c.k  = 1.0f / q;
        c.a1 = 1.0f / (1.0f + g * (g + c.k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        return c;
    }

    struct Svf
    {
        float ic1 = 0.0f, ic2 = 0.0f;
        void reset() { ic1 = ic2 = 0.0f; }

        // returns the low-pass; band-pass and high-pass come out through the references
        inline float process (float v0, const SvfCoeffs& c, float& bp, float& hp)
        {
            const float v3 = v0 - ic2;
            const float v1 = c.a1 * ic1 + c.a2 * v3;
            const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            bp = v1;
            hp = v0 - c.k * v1 - v2;
            return v2;
        }
    };

    // ---------------- sampler playback ----------------

    enum class LoopMode { off, forward, pingPong };

    // 4-point Hermite interpolation: much cleaner than linear when a sample is played at another pitch
    inline float hermite (const float* d, int len, double pos)
    {
        const int i = (int) pos;
        const float t = (float) (pos - (double) i);
        float xm1, x0, x1, x2;
        if (i >= 1 && i + 2 < len) { xm1 = d[i - 1]; x0 = d[i]; x1 = d[i + 1]; x2 = d[i + 2]; }
        else
        {
            auto at = [d, len] (int k) { return d[juce::jlimit (0, len - 1, k)]; };
            xm1 = at (i - 1); x0 = at (i); x1 = at (i + 1); x2 = at (i + 2);
        }
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    struct SamplerSettings
    {
        bool on = false, keyTrack = true;
        float level = 0.8f;
        float tune = 0.0f;             // semitones (+ cents / 100)
        int defaultRoot = 60;          // for samples without a root note of their own
        float start = 0.0f;            // 0..1 of the sample
        LoopMode loop = LoopMode::off;
        float loopStart = 0.0f, loopEnd = 1.0f;   // 0..1 of the sample
        float crossfade = 0.0f;        // 0..1 of the loop length (forward loops)
    };

    // ---------------- what a voice needs for one control tick ----------------

    struct OscSettings
    {
        bool on = true;
        Wave wave = Wave::saw;
        float pitch = 0.0f;   // octave*12 + semitones + cents/100
        float pw = 0.5f, level = 0.8f;
    };

    struct TickParams
    {
        double sampleRate = 44100.0;
        OscSettings osc[2];
        int unison = 1;
        float detune = 0.0f;           // outermost unison voice, in semitones
        float spread = 0.0f;           // 0 = all centred, 1 = hard left/right
        float subLevel = 0.0f, noiseLevel = 0.0f;

        FilterType filterType = FilterType::lp24;
        float cutoff = 2000.0f, q = 0.707f, drive = 0.0f;
        float envAmount = 0.0f;        // -1..1 (+-7 octaves)
        float keyTrack = 0.5f;         // 0..1 (1 = cutoff follows the keyboard exactly)
        float velToCutoff = 0.0f;      // 0..1 (up to 3 octaves darker at the softest velocity)
        EnvCoeffs ampEnv, filterEnv;
        float ampVelocity = 0.5f;

        float pitchMod = 0.0f;         // semitones: pitch bend + vibrato
        float cutoffModOct = 0.0f;     // octaves: LFO to cutoff
        float ampMod = 1.0f;           // gain: LFO tremolo
        float glideK = 1.0f;           // portamento step for this tick (1 = jump)
        SamplerSettings smp;
    };

    // ---------------- one voice ----------------

    class Voice
    {
    public:
        int note = -1;
        float velocity = 1.0f;
        bool held = false;             // the key is down
        bool sustained = false;        // the key is up but the sustain pedal keeps it sounding
        bool killing = false;          // stolen: fading out over a few milliseconds
        uint32_t age = 0;              // higher = started later

        bool isActive() const  { return ampEnv.isActive(); }
        bool isPlaying() const { return isActive() && ! killing; }
        float level() const    { return ampEnv.level * killGain; }
        float getPitch() const { return pitch; }   // where the pitch is right now (mid-glide too)

        void prepare (double sr)
        {
            killStep = (float) (1.0 / (0.004 * sr));   // 4 ms fade when stolen
            hardReset();
        }

        void hardReset()
        {
            sampleSet = nullptr;   // (never the last reference: the processor keeps every set alive until the message thread frees it)
            zone = nullptr;
            ampEnv.reset();
            filterEnv.reset();
            for (auto& ch : filters) for (auto& s : ch) s.reset();
            note = -1; held = sustained = killing = false; killGain = 1.0f;
        }

        // Start (or restart) a note. 'fromPitch' is where the pitch glides from (the note itself = no glide).
        void start (int newNote, float vel, bool retrigger, float fromPitch, uint32_t newAge, uint32_t seed,
                    const Sampler::SampleSet::Ptr& samples = {})
        {
            if (! isActive() || killing)
            {
                hardReset();
                // unison voice 0 starts at phase 0 (a consistent attack); the others start at random
                // places so stacked voices never line up into one loud, phasey click
                noise = seed | 1u;
                for (auto& o : phase)
                    for (size_t u = 0; u < o.size(); ++u)
                        o[u] = u == 0 ? 0.0f : nextRandom01();
                subPhase = 0.0f;
                pitch = fromPitch;
                retrigger = true;
            }
            else if (retrigger)
            {
                pitch = fromPitch;
            }

            note = newNote;
            targetPitch = (float) newNote;
            velocity = vel;
            held = true;
            sustained = false;
            age = newAge;
            if (retrigger)
            {
                ampEnv.noteOn();
                filterEnv.noteOn();
                // the sampler starts again, with the sample for this key and velocity
                sampleSet = samples;
                zone = samples != nullptr ? samples->find (newNote, juce::jlimit (0, 127, juce::roundToInt (vel * 127.0f))) : nullptr;
                smpStarted = false;
                smpDone = zone == nullptr;
            }
        }

        // Legato: move to a new note without restarting the envelopes
        void glideTo (int newNote, bool glide)
        {
            note = newNote;
            targetPitch = (float) newNote;
            if (! glide) pitch = targetPitch;
        }

        void release()
        {
            held = sustained = false;
            ampEnv.noteOff();
            filterEnv.noteOff();
        }

        void kill() { if (isActive()) killing = true; }

        // Adds n samples (n <= controlInterval) of this voice into outL / outR
        void render (float* outL, float* outR, int n, const TickParams& tp)
        {
            if (! isActive()) return;
            const float sr = (float) tp.sampleRate;

            // ---- control rate: pitch, unison, filter
            pitch += (targetPitch - pitch) * tp.glideK;
            const float basePitch = pitch + tp.pitchMod;
            const int uni = juce::jlimit (1, maxUnison, tp.unison);
            const float uniNorm = 1.0f / std::sqrt ((float) uni);

            float inc[2][maxUnison] {}, gl[maxUnison] {}, gr[maxUnison] {};
            for (int u = 0; u < uni; ++u)
            {
                const float pos = uni > 1 ? (float) u / (float) (uni - 1) * 2.0f - 1.0f : 0.0f;   // -1 .. +1
                const float p = pos * tp.spread;
                gl[u] = std::sqrt (1.0f - p) * uniNorm;   // equal power, centre = 1
                gr[u] = std::sqrt (1.0f + p) * uniNorm;
                for (int o = 0; o < 2; ++o)
                {
                    const float semis = basePitch + tp.osc[o].pitch + pos * tp.detune - 69.0f;
                    inc[o][u] = juce::jmin (0.45f, 440.0f * std::exp2 (semis / 12.0f) / sr);
                }
            }
            const float subInc = juce::jmin (0.45f, 440.0f * std::exp2 ((basePitch + tp.osc[0].pitch - 12.0f - 69.0f) / 12.0f) / sr);

            const float fe = filterEnv.level;
            const float cutoffSemis = tp.envAmount * fe * 84.0f
                                    + tp.keyTrack * (pitch - 60.0f)
                                    + tp.velToCutoff * (velocity - 1.0f) * 36.0f;
            const float cutoff = juce::jlimit (16.0f, sr * 0.45f, tp.cutoff * std::exp2 (cutoffSemis / 12.0f + tp.cutoffModOct));
            const auto c1 = svfDesign (cutoff, tp.q, sr);
            const auto c2 = svfDesign (cutoff, 0.5412f, sr);   // second stage of the 24 dB filter
            // a resonant filter rings louder; pull the input down a little so the level stays even
            const float resComp = 1.0f / (1.0f + 0.25f * std::log2 (juce::jmax (1.0f, tp.q)));
            const float driveGain = 1.0f + tp.drive * 6.0f;
            const float driveMix = juce::jmin (1.0f, tp.drive * 4.0f);
            const float driveNorm = 1.0f / std::sqrt (driveGain);
            const float velGain = 1.0f - tp.ampVelocity * (1.0f - velocity);

            // ---- oscillators into a small stereo buffer
            float bufL[controlInterval] {}, bufR[controlInterval] {};
            for (int o = 0; o < 2; ++o)
            {
                const auto& os = tp.osc[o];
                if (! os.on || os.level <= 0.0f) continue;
                for (int u = 0; u < uni; ++u)
                {
                    float ph = phase[(size_t) o][(size_t) u];
                    const float dt = inc[o][u];
                    const float a = gl[u] * os.level, b = gr[u] * os.level;
                    for (int i = 0; i < n; ++i)
                    {
                        const float s = waveSample (os.wave, ph, dt, os.pw);
                        bufL[i] += s * a;
                        bufR[i] += s * b;
                        ph += dt;
                        if (ph >= 1.0f) ph -= 1.0f;
                    }
                    phase[(size_t) o][(size_t) u] = ph;
                }
            }
            if (tp.smp.on && zone != nullptr && ! smpDone)
                renderSample (bufL, bufR, n, tp, pitch + tp.pitchMod);

            if (tp.subLevel > 0.0f || tp.noiseLevel > 0.0f)
            {
                for (int i = 0; i < n; ++i)
                {
                    const float s = SineTable::get().at (subPhase) * tp.subLevel + (nextRandom01() * 2.0f - 1.0f) * tp.noiseLevel;
                    subPhase += subInc;
                    if (subPhase >= 1.0f) subPhase -= 1.0f;
                    bufL[i] += s;
                    bufR[i] += s;
                }
            }
            else
            {
                subPhase += subInc * (float) n;   // keep the sub running so turning it up is in phase
                subPhase -= std::floor (subPhase);
            }

            // ---- drive, filter, amp
            float* bufs[2] = { bufL, bufR };
            float* outs[2] = { outL, outR };
            float gains[controlInterval];
            for (int i = 0; i < n; ++i)
            {
                filterEnv.next (tp.filterEnv);
                float g = ampEnv.next (tp.ampEnv) * velGain * tp.ampMod * outputScale;
                if (killing)
                {
                    killGain -= killStep;
                    if (killGain <= 0.0f) { killGain = 0.0f; }
                    g *= killGain;
                }
                gains[i] = g;
            }

            for (int ch = 0; ch < 2; ++ch)
            {
                auto& f = filters[(size_t) ch];
                for (int i = 0; i < n; ++i)
                {
                    float x = bufs[ch][i] * resComp;
                    if (driveMix > 0.0f)
                        x += driveMix * (std::tanh (x * driveGain) * driveNorm - x);
                    float bp, hp, y;
                    const float lp = f[0].process (x, c1, bp, hp);
                    switch (tp.filterType)
                    {
                        case FilterType::lp24: { float b2, h2; y = f[1].process (lp, c2, b2, h2); break; }
                        case FilterType::lp12: y = lp; break;
                        case FilterType::hp12: y = hp; break;
                        case FilterType::bp12: y = bp * 1.5f; break;
                        default:               y = lp; break;   // (all types are handled above)
                    }
                    outs[ch][i] += y * gains[i];
                }
            }

            if ((killing && killGain <= 0.0f) || ! ampEnv.isActive())
                hardReset();   // finished: the slot is free again
        }

    private:
        // Adds n samples of the sampler into the voice's buffers (before the filter, like the oscillators)
        void renderSample (float* bufL, float* bufR, int n, const TickParams& tp, float playPitch)
        {
            const auto& z = *zone;
            const int len = z.audio.getNumSamples();
            const float* d0 = z.audio.getReadPointer (0);
            const float* d1 = z.audio.getReadPointer (z.audio.getNumChannels() > 1 ? 1 : 0);
            const double sr = tp.sampleRate;
            const auto& st = tp.smp;

            if (! smpStarted)
            {
                smpPos = juce::jlimit (0.0, (double) (len - 2), (double) st.start * (len - 1));
                smpDir = 1;
                smpFadeIn = smpPos > 0.0 ? 0.0f : 1.0f;   // starting mid-sample: a 2 ms fade-in so it does not click
                smpStarted = true;
            }

            const int root = z.root >= 0 ? z.root : st.defaultRoot;
            const float semis = (st.keyTrack ? playPitch : (float) root + (playPitch - pitch)) + st.tune - (float) root;
            const double ratio = juce::jlimit (0.0, 64.0, std::exp2 ((double) semis / 12.0) * z.sampleRate / sr);

            auto mode = st.loop;
            const double ls = juce::jlimit (0.0, (double) (len - 1), (double) st.loopStart * (len - 1));
            const double le = juce::jlimit (0.0, (double) (len - 1), (double) st.loopEnd * (len - 1));
            if (le - ls < 32.0) mode = LoopMode::off;   // a loop too short to make sense plays as no loop
            const double loopLen = le - ls;
            const double xf = mode == LoopMode::forward ? juce::jmin ((double) st.crossfade * loopLen, ls, loopLen * 0.5) : 0.0;
            const float fadeInStep = (float) (1.0 / (0.002 * sr));
            const double endFade = 0.002 * sr * ratio;   // the last 2 ms of an unlooped sample fade out (no click at the end)

            for (int i = 0; i < n; ++i)
            {
                float l = hermite (d0, len, smpPos), r = hermite (d1, len, smpPos);
                if (xf > 1.0 && smpPos > le - xf)   // forward loop: blend into the audio before the loop start
                {
                    const float t = (float) ((smpPos - (le - xf)) / xf);
                    const double q = smpPos - loopLen;
                    const float a = std::sqrt (1.0f - t), b = std::sqrt (t);   // equal power
                    l = l * a + hermite (d0, len, q) * b;
                    r = r * a + hermite (d1, len, q) * b;
                }
                float g = st.level;
                if (smpFadeIn < 1.0f) { g *= smpFadeIn; smpFadeIn = juce::jmin (1.0f, smpFadeIn + fadeInStep); }
                if (mode == LoopMode::off)
                {
                    const double left = (double) (len - 1) - smpPos;
                    if (left < endFade) g *= (float) juce::jmax (0.0, left / endFade);
                }
                bufL[i] += l * g;
                bufR[i] += r * g;

                smpPos += ratio * smpDir;
                if (mode == LoopMode::forward)
                {
                    while (smpPos >= le) smpPos -= loopLen;
                }
                else if (mode == LoopMode::pingPong)
                {
                    if (smpDir > 0 && smpPos >= le) { smpPos = 2.0 * le - smpPos; smpDir = -1; }
                    else if (smpDir < 0 && smpPos <= ls) { smpPos = 2.0 * ls - smpPos; smpDir = 1; }
                    smpPos = juce::jlimit (ls, le, smpPos);
                }
                else if (smpPos >= (double) (len - 1))
                {
                    smpDone = true;   // played to the end
                    break;
                }
            }
        }

        inline float nextRandom01()
        {
            noise ^= noise << 13; noise ^= noise >> 17; noise ^= noise << 5;   // xorshift32
            return (float) (noise >> 8) * (1.0f / 16777216.0f);
        }

        static constexpr float outputScale = 0.25f;   // one voice at full level sits well below 0 dB

        Envelope ampEnv, filterEnv;
        float pitch = 60.0f, targetPitch = 60.0f;
        float killGain = 1.0f, killStep = 0.01f;
        std::array<std::array<float, maxUnison>, 2> phase {};
        float subPhase = 0.0f;
        std::array<std::array<Svf, 2>, 2> filters {};   // [channel][stage]
        uint32_t noise = 0x12345678u;

        // sampler
        Sampler::SampleSet::Ptr sampleSet;
        const Sampler::Zone* zone = nullptr;
        double smpPos = 0.0;
        int smpDir = 1;
        float smpFadeIn = 1.0f;
        bool smpStarted = false, smpDone = true;
    };
}
