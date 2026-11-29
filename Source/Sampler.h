#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <vector>
#include <algorithm>

// The sampler's sounds: one or more audio files, spread over the keyboard.
//
// Every file gets a root note (the key at which it plays at its own pitch), taken from, in order:
//   1. the root note stored inside the file (WAV "smpl" chunk, AIFF instrument chunk),
//   2. a note name or MIDI number in the file name: "Piano_C4.wav", "Bass A#2.wav", "Pad Eb3.aif", "Kick 36.wav"
//      (C4 = MIDI 60 = middle C, the convention of most sample libraries; FL Studio calls that key C5),
//   3. the sampler's ROOT knob.
// Each file then covers the keys from halfway to its lower neighbour to halfway to its upper neighbour.
// Files that share a root note become velocity layers: the quietest plays for the softest notes.
namespace Sampler
{
    struct Zone
    {
        juce::AudioBuffer<float> audio;   // 1 or 2 channels, float
        double sampleRate = 44100.0;
        int root = -1;                    // -1: no root found in the file or its name (the ROOT knob decides)
        int lowKey = 0, highKey = 127, lowVel = 0, highVel = 127;
        float rms = 0.0f;
        juce::String name;
        std::vector<float> peaks;         // min, max pairs for drawing the waveform (peakColumns pairs)
    };

    constexpr int peakColumns = 400;
    constexpr int maxFiles = 128;
    constexpr double maxSecondsPerFile = 600.0;
    constexpr juce::int64 maxTotalSamples = 120 * 1000 * 1000;   // about 480 MB of float audio in all

    // Everything the sampler plays. Shared between the message thread and the audio thread by
    // reference counting; it never changes after it has been built.
    struct SampleSet : public juce::ReferenceCountedObject
    {
        using Ptr = juce::ReferenceCountedObjectPtr<SampleSet>;
        std::vector<Zone> zones;
        juce::StringArray files;          // full paths, in the order they were given
        juce::StringArray problems;       // files that could not be used, and why

        // The zone for a key and velocity (0..127)
        const Zone* find (int key, int velocity) const
        {
            const Zone* best = nullptr;
            int bestDistance = 1 << 30;
            for (const auto& z : zones)
            {
                if (key >= z.lowKey && key <= z.highKey && velocity >= z.lowVel && velocity <= z.highVel)
                    return &z;
                // outside every zone (cannot normally happen): the nearest one
                const int d = std::abs (key - (z.lowKey + z.highKey) / 2) * 128 + std::abs (velocity - (z.lowVel + z.highVel) / 2);
                if (d < bestDistance) { bestDistance = d; best = &z; }
            }
            return best;
        }
    };

    // "C4" -> 60, "A#2" -> 46, "Eb3" -> 51, "C-1" -> 0. Returns -1 if 'text' is not a note name.
    inline int parseNoteName (const juce::String& text)
    {
        const auto t = text.trim();
        if (t.isEmpty()) return -1;
        static const int base[7] = { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
        const juce::juce_wchar letter = juce::CharacterFunctions::toUpperCase (t[0]);
        if (letter < 'A' || letter > 'G') return -1;
        int note = base[letter - 'A'];
        int i = 1;
        if (i < t.length() && (t[i] == '#' || t[i] == 's')) { ++note; ++i; }
        else if (i < t.length() && t[i] == 'b' && i + 1 < t.length() && (juce::CharacterFunctions::isDigit (t[i + 1]) || t[i + 1] == '-')) { --note; ++i; }
        const auto octaveText = t.substring (i);
        if (octaveText.isEmpty() || ! octaveText.trimCharactersAtStart ("-").containsOnly ("0123456789") || octaveText.length() > 2)
            return -1;
        const int midi = (octaveText.getIntValue() + 1) * 12 + note;
        return midi >= 0 && midi <= 127 ? midi : -1;
    }

    // The root note in a file name: the last word that is a note name, else the last word that is a
    // number from 12 to 127. Words are split at spaces, '_', '-' (when not a minus sign), '.' and brackets.
    inline int rootFromFileName (const juce::String& fileNameWithoutExtension)
    {
        juce::StringArray words;
        juce::String current;
        const auto& s = fileNameWithoutExtension;
        for (int i = 0; i < s.length(); ++i)
        {
            const auto c = s[i];
            // "C-1" is a note (a minus sign after a note letter); in "Kick-36" the dash separates words
            const bool minusSign = c == '-' && i + 1 < s.length() && juce::CharacterFunctions::isDigit (s[i + 1])
                                   && current.length() <= 2 && parseNoteName (current + "1") >= 0;
            if (c == ' ' || c == '_' || c == '.' || c == '(' || c == ')' || c == '[' || c == ']' || (c == '-' && ! minusSign))
            {
                if (current.isNotEmpty()) words.add (current);
                current.clear();
            }
            else
                current += c;
        }
        if (current.isNotEmpty()) words.add (current);

        for (int i = words.size(); --i >= 0;)
            if (const int n = parseNoteName (words[i]); n >= 0)
                return n;
        for (int i = words.size(); --i >= 0;)
            if (words[i].containsOnly ("0123456789") && words[i].length() <= 3
                && words[i].getIntValue() >= 12 && words[i].getIntValue() <= 127)   // "01", "2" are take numbers, not notes
                return words[i].getIntValue();
        return -1;
    }

    inline int rootFromMetadata (const juce::StringPairArray& meta)
    {
        for (const auto* key : { "MidiUnityNote", "MidiNote" })
            if (meta.containsKey (key))
            {
                const int n = meta.getValue (key, "-1").getIntValue();
                if (n >= 0 && n <= 127) return n;
            }
        return -1;
    }

    inline void computePeaks (Zone& z)
    {
        const int len = z.audio.getNumSamples();
        z.peaks.assign ((size_t) peakColumns * 2, 0.0f);
        double sumSq = 0.0;
        for (int col = 0; col < peakColumns; ++col)
        {
            const int a = (int) ((juce::int64) len * col / peakColumns), b = juce::jmax (a + 1, (int) ((juce::int64) len * (col + 1) / peakColumns));
            float lo = 0.0f, hi = 0.0f;
            for (int ch = 0; ch < z.audio.getNumChannels(); ++ch)
                for (int i = a; i < juce::jmin (b, len); ++i)
                {
                    const float v = z.audio.getSample (ch, i);
                    lo = juce::jmin (lo, v);
                    hi = juce::jmax (hi, v);
                }
            z.peaks[(size_t) col * 2] = lo;
            z.peaks[(size_t) col * 2 + 1] = hi;
        }
        for (int ch = 0; ch < z.audio.getNumChannels(); ++ch)
            for (int i = 0; i < len; ++i)
                sumSq += (double) z.audio.getSample (ch, i) * z.audio.getSample (ch, i);
        z.rms = (float) std::sqrt (sumSq / juce::jmax (1.0, (double) len * z.audio.getNumChannels()));
    }

    // Lays the zones out over the keyboard and the velocity range (see the top of this file).
    // 'defaultRoot' is used for zones without a root of their own.
    inline void mapZones (std::vector<Zone>& zones, int defaultRoot)
    {
        if (zones.empty()) return;
        auto rootOf = [defaultRoot] (const Zone& z) { return z.root >= 0 ? z.root : defaultRoot; };

        std::stable_sort (zones.begin(), zones.end(), [&] (const Zone& a, const Zone& b)
        {
            if (rootOf (a) != rootOf (b)) return rootOf (a) < rootOf (b);
            return a.rms < b.rms;   // within one root: quietest first (lowest velocities)
        });

        std::vector<int> roots;
        for (const auto& z : zones)
            if (roots.empty() || roots.back() != rootOf (z))
                roots.push_back (rootOf (z));

        for (size_t r = 0; r < roots.size(); ++r)
        {
            const int lo = r == 0 ? 0 : (roots[r - 1] + roots[r]) / 2 + 1;
            const int hi = r + 1 == roots.size() ? 127 : (roots[r] + roots[r + 1]) / 2;
            std::vector<Zone*> layer;
            for (auto& z : zones)
                if (rootOf (z) == roots[r]) layer.push_back (&z);
            for (size_t v = 0; v < layer.size(); ++v)
            {
                layer[v]->lowKey = lo;
                layer[v]->highKey = hi;
                layer[v]->lowVel  = v == 0 ? 0 : (int) (128 * v / layer.size());
                layer[v]->highVel = v + 1 == layer.size() ? 127 : (int) (128 * (v + 1) / layer.size()) - 1;
            }
        }
    }

    // Reads the files and builds a SampleSet. Slow (disk and decoding): never call it on the audio thread.
    // 'shouldStop' lets a newer request cancel this one.
    inline SampleSet::Ptr build (const juce::StringArray& paths, int defaultRoot, std::function<bool()> shouldStop = {})
    {
        SampleSet::Ptr set (new SampleSet());
        set->files = paths;
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        juce::int64 total = 0;

        for (const auto& path : paths)
        {
            if (shouldStop && shouldStop()) return nullptr;
            const juce::File file (path);
            if (set->zones.size() >= (size_t) maxFiles) { set->problems.add (file.getFileName() + ": more than " + juce::String (maxFiles) + " files"); continue; }
            if (! file.existsAsFile()) { set->problems.add (file.getFileName() + ": file not found (" + path + ")"); continue; }

            std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
            if (reader == nullptr) { set->problems.add (file.getFileName() + ": not an audio file this sampler can read"); continue; }
            if (reader->lengthInSamples < 16 || reader->sampleRate < 1000.0) { set->problems.add (file.getFileName() + ": too short or no sample rate"); continue; }
            if ((double) reader->lengthInSamples / reader->sampleRate > maxSecondsPerFile)
            {
                set->problems.add (file.getFileName() + ": longer than " + juce::String ((int) maxSecondsPerFile / 60) + " minutes");
                continue;
            }
            const int channels = (int) juce::jmin (2u, reader->numChannels);
            if (total + reader->lengthInSamples * channels > maxTotalSamples)
            {
                set->problems.add (file.getFileName() + ": not loaded, the sampler's memory limit (about 480 MB) is reached");
                continue;
            }

            Zone z;
            z.name = file.getFileNameWithoutExtension();
            z.sampleRate = reader->sampleRate;
            z.audio.setSize (channels, (int) reader->lengthInSamples);
            reader->read (&z.audio, 0, (int) reader->lengthInSamples, 0, true, channels > 1);
            for (int ch = 0; ch < channels; ++ch)   // a broken file must never put NaN or huge values into the synth
            {
                auto* d = z.audio.getWritePointer (ch);
                for (int i = 0; i < z.audio.getNumSamples(); ++i)
                    d[i] = std::isfinite (d[i]) ? juce::jlimit (-4.0f, 4.0f, d[i]) : 0.0f;
            }
            z.root = rootFromMetadata (reader->metadataValues);
            if (z.root < 0) z.root = rootFromFileName (z.name);
            computePeaks (z);
            total += z.audio.getNumSamples() * (juce::int64) channels;
            set->zones.push_back (std::move (z));
        }
        mapZones (set->zones, defaultRoot);
        return set;
    }
}
