#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include <cmath>
#include <vector>

// The FOURIER section: what the synth is playing, taken apart into its frequencies.
//
//   the Fourier transform    the spectrum right now: how loud every frequency is (low on the left, high on
//                            the right, on a log scale like a keyboard; 0 dB at the top = a full-scale sine)
//   the spectrogram          the same spectrum over time: one column per frame, scrolling to the left, the
//                            colour is the loudness (dark = quiet, then purple, red, orange, yellow, white)
//
// It only listens: nothing here changes the sound.
namespace Fourier
{
    constexpr int minOrder = 10, maxOrder = 13;   // FFT sizes 1024 .. 8192 (the SIZE buttons)
    constexpr float floorDb = -96.0f, topDb = 0.0f;
    constexpr float lowHz = 20.0f, highHz = 20000.0f;

    // The last few seconds of the output, for the editor. The audio thread writes; the editor reads the most
    // recent samples whenever it likes. Lock-free and never blocks: unlike a FIFO, nothing has to drain it.
    class Ring
    {
    public:
        static constexpr int size = 1 << 14;   // more than the largest FFT

        void push (const float* samples, int n)
        {
            int w = writeIndex.load (std::memory_order_relaxed);
            for (int i = 0; i < n; ++i)
            {
                data[(size_t) w].store (samples[i], std::memory_order_relaxed);
                w = (w + 1) & (size - 1);
            }
            writeIndex.store (w, std::memory_order_release);
            written.fetch_add (n, std::memory_order_relaxed);
        }

        // the last 'count' samples, oldest first
        void readLatest (float* dest, int count) const
        {
            const int w = writeIndex.load (std::memory_order_acquire);
            for (int i = 0; i < count; ++i)
                dest[i] = data[(size_t) ((w - count + i) & (size - 1))].load (std::memory_order_relaxed);
        }

        // how many samples have ever been written (the editor uses it to know when new sound arrived)
        long long totalWritten() const { return written.load (std::memory_order_relaxed); }

    private:
        std::array<std::atomic<float>, size> data {};
        std::atomic<int> writeIndex { 0 };
        std::atomic<long long> written { 0 };
    };

    // One Fourier transform at a time: a Hann window, then the magnitude of every frequency bin, in dB
    // (a full-scale sine reads 0 dB, whatever the size).
    class Analyser
    {
    public:
        Analyser() { setOrder (12); }

        void setOrder (int newOrder)
        {
            newOrder = juce::jlimit (minOrder, maxOrder, newOrder);
            if (fft != nullptr && newOrder == order) return;
            order = newOrder;
            fft = std::make_unique<juce::dsp::FFT> (order);
            const int n = getSize();
            window.resize ((size_t) n);
            for (int i = 0; i < n; ++i)
                window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) n);
            work.assign ((size_t) n * 2, 0.0f);
            db.assign ((size_t) n / 2 + 1, floorDb);
        }

        int getOrder() const { return order; }
        int getSize() const  { return 1 << order; }

        // samples: getSize() of them. Returns the level of each bin (getSize() / 2 + 1 of them), in dB.
        const std::vector<float>& analyse (const float* samples)
        {
            const int n = getSize();
            for (int i = 0; i < n; ++i) work[(size_t) i] = samples[i] * window[(size_t) i];
            std::fill (work.begin() + n, work.end(), 0.0f);
            fft->performFrequencyOnlyForwardTransform (work.data(), true);
            const float scale = 4.0f / (float) n;   // Hann window: a sine of amplitude A peaks at A * n / 4
            for (size_t k = 0; k < db.size(); ++k)
                db[k] = juce::jmax (floorDb, juce::Decibels::gainToDecibels (work[k] * scale, floorDb));
            return db;
        }

        const std::vector<float>& getLevels() const { return db; }

        // The spectrum on a log frequency axis, 'count' points from lowHz to highHz. Where a point covers several
        // bins it shows the loudest (so no peak is ever missed); where the bins are wider than a point it is
        // interpolated (so the low end is smooth, not a staircase).
        void toLogScale (float* out, int count, double sampleRate) const
        {
            const int n = getSize();
            const double binHz = sampleRate / n;
            const int lastBin = (int) db.size() - 1;
            auto fAt = [count] (double i) { return lowHz * std::pow ((double) highHz / lowHz, i / (count - 1)); };
            for (int i = 0; i < count; ++i)
            {
                const double b0 = fAt (i - 0.5) / binHz, b1 = fAt (i + 0.5) / binHz;
                const int k0 = (int) std::ceil (b0), k1 = (int) std::floor (b1);
                float v = floorDb;
                if (k1 >= k0)
                    for (int k = juce::jmax (0, k0); k <= juce::jmin (lastBin, k1); ++k) v = juce::jmax (v, db[(size_t) k]);
                else
                {
                    const double b = fAt (i) / binHz;
                    const int k = juce::jlimit (0, lastBin - 1, (int) b);
                    const float t = (float) (b - k);
                    v = db[(size_t) k] + t * (db[(size_t) k + 1] - db[(size_t) k]);
                }
                out[i] = v;
            }
        }

        // where a frequency sits on the log axis, 0..1
        static float xOf (float hz) { return std::log (hz / lowHz) / std::log (highHz / lowHz); }

    private:
        int order = 0;
        std::unique_ptr<juce::dsp::FFT> fft;
        std::vector<float> window, work, db;
    };

    // The spectrogram's colours: loudness 0 (silent) .. 1 (full scale): black, purple, red, orange, yellow, white
    inline juce::Colour heat (float v)
    {
        static const juce::Colour stops[] = { juce::Colour (0xff050407), juce::Colour (0xff2b0b45), juce::Colour (0xff7a1650),
                                              juce::Colour (0xffd2333a), juce::Colour (0xfff7861f), juce::Colour (0xfffbd84a),
                                              juce::Colour (0xfffffbe6) };
        constexpr int last = (int) (sizeof (stops) / sizeof (stops[0])) - 1;
        const float p = juce::jlimit (0.0f, 1.0f, v) * (float) last;
        const int i = juce::jmin (last - 1, (int) p);
        return stops[i].interpolatedWith (stops[i + 1], p - (float) i);
    }
}
