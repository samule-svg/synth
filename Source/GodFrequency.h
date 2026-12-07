#pragma once
#include <juce_core/juce_core.h>
#include <cmath>

// The GOD FREQUENCY section: 432 Hz, and the tones that go with it.
//
//   A4      the tuning of the whole instrument: A above middle C at 440 Hz (the modern standard) or 432 Hz
//           (the "God frequency", also called Verdi's A), or anything from 415 to 466 Hz. 432 Hz is 31.8 cents
//           (about a third of a semitone) below 440.
//   TONE    a pure sine drone at one of the sacred frequencies: 432 Hz itself, or one of the nine Solfeggio
//           frequencies (174, 285, 396 UT, 417 RE, 528 MI, 639 FA, 741 SOL, 852 LA, 963 SI).
//   LEVEL   how loud the drone is (0 = none). It rises while notes are played and fades after the last one,
//           so it never hums on its own.
//
// These names come from tradition and numerology, not from physics: the section only tunes and adds a tone.
namespace God
{
    constexpr float standardA4 = 440.0f, godA4 = 432.0f, minA4 = 415.0f, maxA4 = 466.0f;

    constexpr int numTones = 10;
    inline constexpr float toneHz[numTones]          = { 432.0f, 174.0f, 285.0f, 396.0f, 417.0f, 528.0f, 639.0f, 741.0f, 852.0f, 963.0f };
    inline const char* const toneChoices[numTones]   = { "432", "174", "285", "396", "417", "528", "639", "741", "852", "963" };
    inline const char* const toneNames[numTones]     = { "GOD FREQUENCY", "FOUNDATION", "RESTORE", "UT", "RE", "MI", "FA", "SOL", "LA", "SI" };

    // the tuning as a pitch offset, in semitones (0 at 440 Hz, exactly)
    inline float semitonesFor (float a4) { return 12.0f * std::log2 (juce::jlimit (minA4, maxA4, a4) / standardA4); }

    // The drone: one sine for the whole instrument, gated by whether anything is playing.
    class Drone
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            phase = 0.0; gain = 0.0f;
            attack = (float) (1.0 - std::exp (-1.0 / (0.08 * sr)));    // rises over about a quarter of a second
            release = (float) (1.0 - std::exp (-1.0 / (0.2 * sr)));    // fades out over about a second
        }

        // adds the drone to left/right; returns false when it is silent (nothing was added)
        bool process (float* left, float* right, int n, float hz, float level, bool playing)
        {
            const float target = playing ? level * 0.2f : 0.0f;
            if (target <= 0.0f && gain < 1.0e-6f) { gain = 0.0f; return false; }
            const double inc = juce::MathConstants<double>::twoPi * hz / sr;
            for (int i = 0; i < n; ++i)
            {
                gain += (target - gain) * (target > gain ? attack : release);
                const float s = gain * (float) std::sin (phase);
                phase += inc;
                if (phase >= juce::MathConstants<double>::twoPi) phase -= juce::MathConstants<double>::twoPi;
                left[i] += s;
                if (right != nullptr) right[i] += s;
            }
            return true;
        }

    private:
        double sr = 44100.0, phase = 0.0;
        float gain = 0.0f, attack = 0.001f, release = 0.001f;
    };
}
