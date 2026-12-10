// #07654 test program: stress tests for the synth, and a host-style check of the built VST3.
// Usage: Synth07654Tests ["path/to/07654 v2.vst3"] [snapshot.png]
// Exit code 0 = every test passed. SYNTH_QUICK=1 skips the long audio tests.

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PresetSystem.h"
#include <chrono>
#include <set>
#include <map>

namespace
{
    int failures = 0, checks = 0;

    void check (bool ok, const juce::String& what)
    {
        ++checks;
        if (! ok)
        {
            ++failures;
            std::cout << "  FAIL: " << what << std::endl;
        }
    }

    void section (const juce::String& name) { std::cout << "\n== " << name << std::endl; }

    // Two values of one parameter mean the same setting when they read the same to the user, or are within
    // one step of each other (a host may write a raw in-between value that the parameter then snaps).
    bool sameSetting (juce::AudioProcessorParameter& a, juce::AudioProcessorParameter& b)
    {
        const float va = a.getValue(), vb = b.getValue();
        return std::abs (va - vb) < 1.0e-3f || a.getText (va, 64) == b.getText (vb, 64);
    }

    struct Stats
    {
        float peak = 0.0f, maxJump = 0.0f;
        double sumSq = 0.0;
        long long count = 0;
        bool finite = true;
        std::vector<float> last;
        double rms() const { return count > 0 ? std::sqrt (sumSq / (double) count) : 0.0; }
        void add (const juce::AudioBuffer<float>& b, int n)
        {
            last.resize ((size_t) b.getNumChannels(), 0.0f);
            for (int c = 0; c < b.getNumChannels(); ++c)
                for (int i = 0; i < n; ++i)
                {
                    const float v = b.getSample (c, i);
                    if (! std::isfinite (v)) finite = false;
                    peak = juce::jmax (peak, std::abs (v));
                    maxJump = juce::jmax (maxJump, std::abs (v - last[(size_t) c]));
                    last[(size_t) c] = v;
                    sumSq += (double) v * v;
                    ++count;
                }
        }
    };

    // A note to play: key, velocity, start and end in seconds
    struct Note { int key; float velocity; double on, off; };

    // Runs 'seconds' of audio in blocks of 'block' samples, playing 'notes' (sample-accurately).
    // perBlock runs before each block and may add MIDI of its own.
    Stats run (juce::AudioProcessor& p, int channels, double sr, int block, double seconds,
               const std::vector<Note>& notes, std::function<void (int, juce::MidiBuffer&)> perBlock = {},
               std::vector<float>* capture = nullptr)
    {
        Stats s;
        juce::AudioBuffer<float> buf (channels, block);
        juce::MidiBuffer midi;
        const long long total = (long long) (seconds * sr);
        int blockIndex = 0;
        for (long long pos = 0; pos < total; pos += block, ++blockIndex)
        {
            const int n = (int) juce::jmin ((long long) block, total - pos);
            buf.setSize (channels, n, false, false, true);
            buf.clear();
            midi.clear();
            for (const auto& nt : notes)
            {
                const long long on = (long long) (nt.on * sr), off = (long long) (nt.off * sr);
                if (on >= pos && on < pos + n)   midi.addEvent (juce::MidiMessage::noteOn (1, nt.key, nt.velocity), (int) (on - pos));
                if (off >= pos && off < pos + n) midi.addEvent (juce::MidiMessage::noteOff (1, nt.key), (int) (off - pos));
            }
            if (perBlock) perBlock (blockIndex, midi);
            p.processBlock (buf, midi);
            s.add (buf, n);
            if (capture != nullptr)
                for (int i = 0; i < n; ++i)
                    capture->push_back (buf.getSample (0, i));
        }
        return s;
    }

    // a chord held for 'hold' seconds
    std::vector<Note> chord (double hold, std::initializer_list<int> keys = { 48, 55, 60, 64, 67 })
    {
        std::vector<Note> v;
        for (int k : keys) v.push_back ({ k, 0.8f, 0.0, hold });
        return v;
    }

    void setParam (juce::AudioProcessorValueTreeState& s, const juce::String& id, float value)
    {
        if (auto* p = s.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
        else
            check (false, "missing parameter " + id);
    }

    void setChoice (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& name)
    {
        auto* c = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id));
        check (c != nullptr && c->choices.contains (name), "choice " + id + " = " + name);
        if (c != nullptr)
            c->setValueNotifyingHost (c->convertTo0to1 ((float) c->choices.indexOf (name)));
    }

    std::unique_ptr<SynthProcessor> makeProcessor (int channels, double sr, int block)
    {
        auto p = std::make_unique<SynthProcessor>();
        juce::AudioProcessor::BusesLayout layout;
        layout.outputBuses.add (channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        check (p->setBusesLayout (layout), "bus layout " + juce::String (channels) + " ch accepted");
        p->setRateAndBufferSizeDetails (sr, block);
        p->prepareToPlay (sr, block);
        return p;
    }

    // a pure sine on osc 1 with the filter wide open, for pitch and click checks
    void makeSine (juce::AudioProcessorValueTreeState& s)
    {
        setChoice (s, "osc1_wave", "Sine");
        setParam (s, "osc2_on", 0.0f);
        setParam (s, "flt_cutoff", 20000.0f);
        setParam (s, "flt_env", 0.0f);
        setParam (s, "flt_key", 0.0f);
        setParam (s, "flt_vel", 0.0f);
        setParam (s, "amp_attack", 0.0005f);
        setParam (s, "amp_sustain", 1.0f);
        setParam (s, "amp_vel", 0.0f);
    }

    // frequency of a captured signal from its rising zero crossings
    double measureFrequency (const std::vector<float>& x, double sr, size_t from)
    {
        int crossings = 0;
        double first = -1.0, lastC = -1.0;
        for (size_t i = from + 1; i < x.size(); ++i)
            if (x[i - 1] < 0.0f && x[i] >= 0.0f)
            {
                const double t = (double) (i - 1) + x[i - 1] / (x[i - 1] - x[i]);   // interpolated crossing
                if (first < 0.0) first = t; else ++crossings;
                lastC = t;
            }
        return crossings > 0 ? sr * crossings / (lastC - first) : 0.0;
    }

    int countParameters()
    {
        return 2 * 7 + 3 + 2 + 7 + 4 + 5 + 6 + 11 + 9 + 4 + 4 + 4 + 3 + 7 + 1 + 1 + VoidEq::numBands * 3;
    }

    // ------------------------------------------------------------------
    void testParameters()
    {
        section ("Parameters");
        SynthProcessor p;
        const auto& params = p.getParameters();
        std::set<juce::String> ids;
        for (auto* prm : params)
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
                ids.insert (r->getParameterID());
        std::cout << "  " << params.size() << " parameters" << std::endl;
        check (params.size() == countParameters(), "parameter count");
        check ((int) ids.size() == params.size(), "parameter IDs are unique");
        for (auto* prm : params)
        {
            const float d = prm->getDefaultValue();
            check (d >= 0.0f && d <= 1.0f, "default in range: " + prm->getName (64));
            const auto text = prm->getText (prm->getValue(), 64);
            check (text.isNotEmpty(), "has display text: " + prm->getName (64));
            // typing the shown value back in (what FL does when you type a value) lands on the same setting
            for (float v : { 0.0f, 0.37f, 1.0f })
            {
                const auto shown = prm->getText (v, 64);
                const float back = prm->getValueForText (shown);
                check (prm->getText (back, 64) == shown || std::abs (back - v) < 0.01f,
                       "text round trip: " + prm->getName (64) + " '" + shown + "' -> '" + prm->getText (back, 64) + "'");
            }
        }
    }

    // ------------------------------------------------------------------
    void testPresets()
    {
        section ("Presets");
        auto p = makeProcessor (2, 48000.0, 512);
        const auto problems = Presets::problems (p->apvts);
        for (const auto& pr : problems) std::cout << "  " << pr << std::endl;
        check (problems.isEmpty(), "every preset id, value and choice is valid");
        check (Presets::numPresets >= 40, "at least 40 presets (" + juce::String (Presets::numPresets) + ")");

        std::set<juce::String> names;
        int quiet = 0;
        for (int i = 0; i < Presets::numPresets; ++i)
        {
            Presets::apply (p->apvts, i);
            const auto name = Presets::nameOf (i);
            names.insert (name);
            check ((int) p->apvts.state.getProperty ("presetIndex", -1) == i, "preset index stored " + juce::String (i));

            // what a preset does not list is back at its default
            const auto& pr = Presets::presets[i];
            for (auto* param : p->getParameters())
                if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
                {
                    bool listed = false;
                    for (int k = 0; k < pr.numValues; ++k) listed |= r->getParameterID() == pr.values[k].id;
                    if (! listed)
                        check (std::abs (r->getValue() - r->getDefaultValue()) < 1.0e-6f, name + ": " + r->getParameterID() + " is at its default");
                }

            juce::Random rng (i);
            const auto s = run (*p, 2, 48000.0, 512, 2.5, chord (1.5));
            check (s.finite, "finite output, preset " + name);
            check (s.peak <= 1.0001f, "bounded output (peak " + juce::String (s.peak) + "), preset " + name);
            if (s.rms() < 1.0e-3) { ++quiet; std::cout << "  note: preset " << name << " is very quiet (rms " << s.rms() << ")" << std::endl; }
            run (*p, 2, 48000.0, 512, 0.2, {}, [] (int, juce::MidiBuffer& m) { m.addEvent (juce::MidiMessage::allSoundOff (1), 0); });
        }
        check ((int) names.size() == Presets::numPresets, "preset names are unique");

        // the DRIVE presets use the DRIVE section; the INFERNO presets use it with INFERNO
        for (int i = 0; i < Presets::numPresets; ++i)
        {
            const juce::String cat = Presets::categoryNames[Presets::categoryOf (i)];
            if (cat != "DRIVE" && cat != "INFERNO") continue;
            Presets::apply (p->apvts, i);
            const bool on = p->apvts.getParameter ("dist_on")->getValue() > 0.5f, inferno = p->apvts.getParameter ("dist_inferno")->getValue() > 0.5f;
            check (on && inferno == (cat == "INFERNO"), cat + " preset " + Presets::nameOf (i) + " has DRIVE on" + (cat == "INFERNO" ? " with INFERNO" : ", INFERNO off"));
        }
        // the REYNOLDS presets use the REYNOLDS section, in all three regimes (10 each); the LORENTZ presets use γ,
        // coming closer and going away; 30 of each, and 30 FOURIER presets
        std::map<juce::String, int> perCategory;
        int regimes[3] = {}, blue = 0, red = 0;
        for (int i = 0; i < Presets::numPresets; ++i)
        {
            const juce::String cat = Presets::categoryNames[Presets::categoryOf (i)];
            ++perCategory[cat];
            Presets::apply (p->apvts, i);
            auto value = [&] (const char* id) { auto* q = p->apvts.getParameter (id); return q->convertFrom0to1 (q->getValue()); };
            if (cat == "REYNOLDS")
            {
                check (value ("re_on") > 0.5f, "REYNOLDS preset " + Presets::nameOf (i) + " has REYNOLDS on");
                ++regimes[(int) Reynolds::regimeOf (value ("re_number"))];
            }
            if (cat == "LORENTZ")
            {
                check (value ("lz_on") > 0.5f && value ("lz_beta") > 0.0f, "LORENTZ preset " + Presets::nameOf (i) + " has the boost on");
                const auto sh = Lorentz::shiftOf (Lorentz::doppler (value ("lz_beta"), value ("lz_angle")));
                blue += sh == Lorentz::Shift::blue ? 1 : 0;
                red += sh == Lorentz::Shift::red ? 1 : 0;
            }
        }
        check (regimes[0] == 10 && regimes[1] == 10 && regimes[2] == 10, "REYNOLDS presets: 10 laminar, 10 transitional, 10 turbulent");
        check (blue >= 8 && red >= 15, "LORENTZ presets: " + juce::String (blue) + " blueshifted, " + juce::String (red) + " redshifted");
        int tuned = 0;
        for (int i = 0; i < Presets::numPresets; ++i)
            if (juce::String (Presets::categoryNames[Presets::categoryOf (i)]) == "GOD FREQUENCY")
            {
                Presets::apply (p->apvts, i);
                auto* q = p->apvts.getParameter ("god_a4");
                tuned += std::abs (q->convertFrom0to1 (q->getValue()) - 432.0f) < 0.05f ? 1 : 0;
            }
        check (tuned == 30, "GOD FREQUENCY presets are tuned to 432 Hz (" + juce::String (tuned) + ")");
        for (auto* cat : { "REYNOLDS", "LORENTZ", "FOURIER", "DRIVE", "INFERNO", "GOD FREQUENCY" })
            check (perCategory[cat] == 30, juce::String (cat) + ": 30 presets (" + juce::String (perCategory[cat]) + ")");
        check (quiet == 0, "every preset makes sound");
    }

    // ------------------------------------------------------------------
    void testRatesAndBlocks()
    {
        section ("Sample rates, block sizes, mono and stereo");
        for (int channels : { 2, 1 })
            for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
                for (int block : { 1, 17, 64, 512, 3000, 8192 })
                {
                    if (block == 1 && sr > 48000.0) continue;   // slow; covered at the lower rates
                    auto p = makeProcessor (channels, sr, 512);   // host announces 512, then may send other sizes
                    const auto s = run (*p, channels, sr, block, 1.0, chord (0.6));
                    const juce::String tag = juce::String (channels) + "ch " + juce::String (sr) + " Hz block " + juce::String (block);
                    check (s.finite, "finite output, " + tag);
                    check (s.peak <= 1.0001f, "bounded output (peak " + juce::String (s.peak) + "), " + tag);
                    check (s.rms() > 1.0e-3, "audible (rms " + juce::String (s.rms()) + "), " + tag);
                    p->releaseResources();
                }
    }

    // ------------------------------------------------------------------
    void testPitch()
    {
        section ("Tuning: notes, octaves, semitones, pitch bend, sample rates");
        struct Case { int key; int octave; int semi; float bend; double expected; };
        const Case cases[] = { { 69, 0, 0, 0.0f, 440.0 }, { 57, 0, 0, 0.0f, 220.0 }, { 69, 1, 0, 0.0f, 880.0 },
                               { 69, 0, 7, 0.0f, 659.255 }, { 69, 0, 0, 1.0f, 493.883 }, { 69, 0, 0, -1.0f, 391.995 },
                               { 33, 0, 0, 0.0f, 55.0 }, { 105, 0, 0, 0.0f, 3520.0 } };
        for (double sr : { 44100.0, 96000.0 })
            for (const auto& c : cases)
            {
                auto p = makeProcessor (1, sr, 512);
                makeSine (p->apvts);
                setParam (p->apvts, "osc1_octave", (float) c.octave);
                setParam (p->apvts, "osc1_semi", (float) c.semi);
                std::vector<float> cap;
                run (*p, 1, sr, 512, 0.6, { { c.key, 1.0f, 0.0, 10.0 } }, [&] (int blk, juce::MidiBuffer& m)
                {
                    if (blk == 0 && std::abs (c.bend) > 0.0f)
                        m.addEvent (juce::MidiMessage::pitchWheel (1, juce::jlimit (0, 16383, 8192 + juce::roundToInt (c.bend * 8191.0f))), 0);
                }, &cap);
                const double f = measureFrequency (cap, sr, (size_t) (0.1 * sr));
                check (std::abs (f / c.expected - 1.0) < 0.002,
                       "note " + juce::String (c.key) + " oct " + juce::String (c.octave) + " semi " + juce::String (c.semi) + " bend " + juce::String (c.bend)
                       + " at " + juce::String (sr) + " Hz: " + juce::String (f, 2) + " Hz, expected " + juce::String (c.expected, 2));
            }
    }

    // ------------------------------------------------------------------
    void testVoices()
    {
        section ("Voices: polyphony, stealing, mono, legato, sustain pedal, all notes off");
        const double sr = 48000.0;

        {   // 24 keys at once: never more than 16 sound (plus a few fading out), and they all stop afterwards
            auto p = makeProcessor (2, sr, 512);
            std::vector<Note> many;
            for (int k = 0; k < 24; ++k) many.push_back ({ 40 + k, 0.8f, 0.001 * k, 1.0 });
            run (*p, 2, sr, 512, 0.5, many);
            check (p->getNumActiveVoices() <= Synth::maxPolyphony, "24 keys: " + juce::String (p->getNumActiveVoices()) + " voices sound (max 16)");
            run (*p, 2, sr, 512, 4.0, {}, [] (int blk, juce::MidiBuffer& m)
            {
                if (blk == 0) for (int k = 0; k < 24; ++k) m.addEvent (juce::MidiMessage::noteOff (1, 40 + k), 0);
            });
            check (p->getNumActiveVoices() == 0, "every voice ends after its release");
        }
        {   // polyphony 4
            auto p = makeProcessor (2, sr, 512);
            setParam (p->apvts, "voice_count", 4.0f);
            run (*p, 2, sr, 512, 0.5, chord (5.0, { 48, 50, 52, 53, 55, 57, 59, 60 }));
            check (p->getNumActiveVoices() == 4, "polyphony 4: " + juce::String (p->getNumActiveVoices()) + " voices sound");
        }
        {   // the same key over and over never piles up voices
            auto p = makeProcessor (2, sr, 64);
            std::vector<Note> repeat;
            for (int i = 0; i < 100; ++i) repeat.push_back ({ 60, 0.8f, i * 0.01, i * 0.01 + 0.005 });
            run (*p, 2, sr, 64, 1.0, repeat);
            check (p->getNumActiveVoices() <= 2, "repeated key uses " + juce::String (p->getNumActiveVoices()) + " voice(s)");
        }
        for (const auto* mode : { "Mono", "Legato" })
        {
            auto p = makeProcessor (2, sr, 512);
            setChoice (p->apvts, "voice_mode", mode);
            setParam (p->apvts, "glide", 0.05f);
            const auto s = run (*p, 2, sr, 512, 1.5, { { 48, 0.8f, 0.0, 1.0 }, { 52, 0.8f, 0.2, 0.6 }, { 55, 0.8f, 0.4, 0.8 } });
            check (p->getNumActiveVoices() <= 1, juce::String (mode) + ": one voice (" + juce::String (p->getNumActiveVoices()) + ")");
            check (s.finite && s.peak <= 1.0001f && s.rms() > 1.0e-3, juce::String (mode) + ": plays");
            run (*p, 2, sr, 512, 3.0, {});
            check (p->getNumActiveVoices() == 0, juce::String (mode) + ": ends when every key is up");
        }
        {   // sustain pedal holds released notes until it comes up
            auto p = makeProcessor (2, sr, 512);
            setParam (p->apvts, "amp_release", 0.1f);
            run (*p, 2, sr, 512, 1.0, { { 60, 0.8f, 0.1, 0.3 } }, [] (int blk, juce::MidiBuffer& m)
            {
                if (blk == 0) m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
            });
            check (p->getNumActiveVoices() == 1, "sustain pedal holds the note after its key is up");
            run (*p, 2, sr, 512, 1.0, {}, [] (int blk, juce::MidiBuffer& m)
            {
                if (blk == 0) m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 0);
            });
            check (p->getNumActiveVoices() == 0, "pedal up releases it");
        }
        {   // all notes off / all sound off
            auto p = makeProcessor (2, sr, 512);
            setParam (p->apvts, "amp_release", 0.2f);
            run (*p, 2, sr, 512, 0.3, chord (10.0));
            run (*p, 2, sr, 512, 1.0, {}, [] (int blk, juce::MidiBuffer& m) { if (blk == 0) m.addEvent (juce::MidiMessage::allNotesOff (1), 0); });
            check (p->getNumActiveVoices() == 0, "all notes off");
            run (*p, 2, sr, 512, 0.3, chord (10.0));
            run (*p, 2, sr, 512, 0.05, {}, [] (int blk, juce::MidiBuffer& m) { if (blk == 0) m.addEvent (juce::MidiMessage::allSoundOff (1), 0); });
            check (p->getNumActiveVoices() == 0, "all sound off (within 50 ms)");
        }
    }

    // ------------------------------------------------------------------
    void testClicks()
    {
        section ("No clicks: note starts, stops, stealing, retrigger, mode and knob changes");
        const double sr = 48000.0;
        // A 110 Hz sine at full level moves at most 2*pi*110/48000 = 0.0144 per sample; with the voice and
        // master gain a clean output stays far below that. A click (a step) shows up as a much bigger jump.
        auto measure = [&] (const juce::String& what, std::function<void (SynthProcessor&)> setup, const std::vector<Note>& notes,
                            std::function<void (int, juce::MidiBuffer&)> perBlock = {})
        {
            auto p = makeProcessor (2, sr, 256);
            makeSine (p->apvts);
            setParam (p->apvts, "master_volume", 0.0f);
            setParam (p->apvts, "amp_release", 0.01f);
            if (setup) setup (*p);
            const auto s = run (*p, 2, sr, 256, 1.0, notes, perBlock);
            check (s.maxJump < 0.02f, what + " (largest step " + juce::String (s.maxJump, 4) + ")");
        };
        measure ("note on and off", {}, { { 45, 1.0f, 0.1, 0.5 } });
        measure ("voice stealing at polyphony 1", [] (SynthProcessor& p) { setParam (p.apvts, "voice_count", 1.0f); },
                 { { 45, 1.0f, 0.1, 0.9 }, { 47, 1.0f, 0.3, 0.9 }, { 43, 1.0f, 0.5, 0.9 } });
        measure ("same key retriggered", {}, { { 45, 1.0f, 0.1, 0.3 }, { 45, 1.0f, 0.3, 0.6 } });
        measure ("mono note changes", [] (SynthProcessor& p) { setChoice (p.apvts, "voice_mode", "Mono"); },
                 { { 45, 1.0f, 0.1, 0.8 }, { 47, 1.0f, 0.3, 0.8 } });
        {
            auto p = makeProcessor (2, sr, 256);
            makeSine (p->apvts);
            setParam (p->apvts, "master_volume", 0.0f);
            const auto s = run (*p, 2, sr, 256, 1.0, { { 45, 1.0f, 0.05, 0.95 } }, [&] (int blk, juce::MidiBuffer&)
            {
                if (blk == 40) setChoice (p->apvts, "voice_mode", "Mono");          // mode switch fades out
                if (blk == 60) setParam (p->apvts, "master_volume", -30.0f);        // big volume jump glides
                if (blk == 80) setParam (p->apvts, "osc1_level", 0.1f);
            });
            check (s.maxJump < 0.02f, "mode switch and knob jumps while playing (largest step " + juce::String (s.maxJump, 4) + ")");
        }
    }

    // ------------------------------------------------------------------
    void testWorstCase()
    {
        section ("Worst case: 16 voices x 8 unison, everything at max, CPU");
        auto p = makeProcessor (2, 48000.0, 256);
        auto& s = p->apvts;
        setParam (s, "uni_voices", 8.0f);
        setParam (s, "uni_detune", 1.0f);
        setParam (s, "sub_level", 1.0f);
        setParam (s, "noise_level", 1.0f);
        setParam (s, "osc1_level", 1.0f);
        setParam (s, "osc2_level", 1.0f);
        setParam (s, "flt_res", 1.0f);
        setParam (s, "flt_drive", 1.0f);
        setParam (s, "flt_env", 1.0f);
        setParam (s, "lfo_pitch", 1.0f);
        setParam (s, "lfo_cutoff", 1.0f);
        setParam (s, "lfo_amp", 1.0f);
        setParam (s, "master_volume", 6.0f);
        setParam (s, "dist_on", 1.0f);   // the DRIVE section too (4x oversampled)
        setParam (s, "dist_drive", 1.0f);
        setParam (s, "dist_aggro", 1.0f);
        setParam (s, "dist_grit", 0.5f);
        for (int b = 0; b < VoidEq::numBands; ++b) setParam (s, VoidEq::paramId (b, "gain"), 18.0f);

        std::vector<Note> notes;
        for (int k = 0; k < 16; ++k) notes.push_back ({ 30 + k * 5, 1.0f, 0.0, 20.0 });
        const auto t0 = std::chrono::steady_clock::now();
        const auto st = run (*p, 2, 48000.0, 256, 10.0, notes);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        check (st.finite && st.peak <= 1.0001f, "10 s of 16 notes with everything at max");
        std::cout << "  10 s of audio, 16 voices x 8 unison x 2 oscillators: " << secs << " s to compute ("
                  << 10.0 / secs << "x real time)" << std::endl;
        check (secs < 10.0, "faster than real time in the worst case");

        for (const auto* type : { "LP 24", "LP 12", "HP 12", "BP 12" })
            for (const auto* wave : { "Sine", "Triangle", "Saw", "Square" })
            {
                setChoice (s, "flt_type", type);
                setChoice (s, "osc1_wave", wave);
                setChoice (s, "osc2_wave", wave);
                const auto r = run (*p, 2, 48000.0, 256, 0.3, notes);
                check (r.finite && r.peak <= 1.0001f, juce::String ("filter ") + type + ", wave " + wave);
            }
    }

    // ------------------------------------------------------------------
    void testAutomationFuzz()
    {
        section ("Fuzz: every parameter and random MIDI while audio runs");
        juce::Random rng (4);
        for (int channels : { 2, 1 })
        {
            auto p = makeProcessor (channels, 44100.0, 1024);
            const auto& params = p->getParameters();
            juce::AudioBuffer<float> buf (channels, 4096);
            juce::MidiBuffer midi;
            Stats st;
            for (int blk = 0; blk < 3000; ++blk)
            {
                const int changes = rng.nextInt (6);
                for (int k = 0; k < changes; ++k)
                    params[rng.nextInt (params.size())]->setValueNotifyingHost (rng.nextFloat());
                if (blk % 400 == 0)
                    Presets::apply (p->apvts, rng.nextInt (Presets::numPresets));
                const int n = 1 + rng.nextInt (4096);
                buf.setSize (channels, n, false, false, true);
                midi.clear();
                for (int e = rng.nextInt (8); --e >= 0;)
                {
                    const int at = rng.nextInt (n);
                    switch (rng.nextInt (7))
                    {
                        case 0: case 1: case 2: midi.addEvent (juce::MidiMessage::noteOn (1 + rng.nextInt (16), rng.nextInt (128), (juce::uint8) rng.nextInt (128)), at); break;
                        case 3: case 4:         midi.addEvent (juce::MidiMessage::noteOff (1, rng.nextInt (128)), at); break;
                        case 5:                 midi.addEvent (juce::MidiMessage::pitchWheel (1, rng.nextInt (16384)), at); break;
                        default:                midi.addEvent (juce::MidiMessage::controllerEvent (1, rng.nextBool() ? 1 : 64, rng.nextInt (128)), at); break;
                    }
                }
                p->processBlock (buf, midi);
                st.add (buf, n);
            }
            check (st.finite, "finite under random automation and MIDI, " + juce::String (channels) + " ch");
            check (st.peak <= 1.0001f, "bounded under random automation and MIDI (peak " + juce::String (st.peak) + "), " + juce::String (channels) + " ch");
        }
    }

    // ------------------------------------------------------------------
    void testSilence()
    {
        section ("Silence: no notes, no sound; sound stops after release");
        auto p = makeProcessor (2, 48000.0, 512);
        auto st = run (*p, 2, 48000.0, 512, 2.0, {});
        check (st.peak <= 0.0f, "no notes gives pure silence (peak " + juce::String (st.peak) + ")");
        run (*p, 2, 48000.0, 512, 1.0, chord (0.5));
        run (*p, 2, 48000.0, 512, 2.0, {});
        st = run (*p, 2, 48000.0, 512, 1.0, {});
        check (st.peak <= 0.0f, "pure silence once the release is over (peak " + juce::String (st.peak) + ")");
    }

    // ------------------------------------------------------------------
    // Sampler helpers

    juce::File testDir()
    {
        auto d = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("synth07654-tests");
        d.createDirectory();
        return d;
    }

    // writes a test sample: a sine (or a constant level when freq == 0), 24-bit WAV
    juce::File writeWav (const juce::String& name, double freq, double seconds, double sr, float amp = 0.8f, int channels = 1)
    {
        auto f = testDir().getChildFile (name + ".wav");
        f.deleteFile();
        juce::AudioBuffer<float> b (channels, (int) (seconds * sr));
        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, freq > 0.0 ? amp * (float) std::sin (juce::MathConstants<double>::twoPi * freq * i / sr) : amp);
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, (unsigned int) channels, 24, {}, 0));
        if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        return f;
    }

    // only the sampler sounds, the filter wide open, every note at full level
    void samplerOnly (juce::AudioProcessorValueTreeState& s)
    {
        setParam (s, "osc1_on", 0.0f);
        setParam (s, "osc2_on", 0.0f);
        setParam (s, "smp_on", 1.0f);
        setParam (s, "flt_cutoff", 20000.0f);
        setParam (s, "flt_env", 0.0f);
        setParam (s, "flt_key", 0.0f);
        setParam (s, "flt_vel", 0.0f);
        setParam (s, "amp_attack", 0.0005f);
        setParam (s, "amp_sustain", 1.0f);
        setParam (s, "amp_vel", 0.0f);
        setParam (s, "master_volume", 0.0f);
    }

    double playAndMeasure (SynthProcessor& p, double sr, int key, float velocity = 1.0f)
    {
        std::vector<float> cap;
        run (p, 1, sr, 256, 0.5, { { key, velocity, 0.0, 10.0 } }, {}, &cap);
        run (p, 1, sr, 256, 0.05, {}, [] (int blk, juce::MidiBuffer& m) { if (blk == 0) m.addEvent (juce::MidiMessage::allSoundOff (1), 0); });
        return measureFrequency (cap, sr, (size_t) (0.1 * sr));
    }

    void testSampler()
    {
        section ("Sampler");

        // ---- root notes from names
        check (Sampler::parseNoteName ("C4") == 60 && Sampler::parseNoteName ("A#2") == 46 && Sampler::parseNoteName ("Eb3") == 51
               && Sampler::parseNoteName ("C-1") == 0 && Sampler::parseNoteName ("G9") == 127 && Sampler::parseNoteName ("Bass") < 0,
               "note names");
        check (Sampler::rootFromFileName ("Piano_C4") == 60, "root from 'Piano_C4'");
        check (Sampler::rootFromFileName ("Grand Piano F#3 v2") == 54, "root from 'Grand Piano F#3 v2'");
        check (Sampler::rootFromFileName ("Kick-36") == 36, "root from 'Kick-36'");
        check (Sampler::rootFromFileName ("Bass_C-1") == 0, "root from 'Bass_C-1'");
        check (Sampler::rootFromFileName ("Pad 01") < 0, "no root in 'Pad 01' (a take number)");

        // ---- pitch: the file's root, other keys, other sample rates, Tune, Key Track off
        const auto a4 = writeWav ("sine_A4", 440.0, 1.0, 44100.0);
        for (double sr : { 44100.0, 48000.0, 96000.0 })
        {
            auto p = makeProcessor (1, sr, 256);
            samplerOnly (p->apvts);
            p->loadSamples ({ a4.getFullPathName() }, true);
            auto set = p->getSampleSet();
            check (set != nullptr && set->zones.size() == 1 && set->zones[0].root == 69, "one sample, root A4");
            for (auto [key, expected] : { std::pair<int, double> { 69, 440.0 }, { 81, 880.0 }, { 60, 261.626 }, { 45, 110.0 } })
            {
                const double f = playAndMeasure (*p, sr, key);
                check (std::abs (f / expected - 1.0) < 0.002, "sample on key " + juce::String (key) + " at " + juce::String (sr) + " Hz: "
                       + juce::String (f, 2) + " Hz, expected " + juce::String (expected, 2));
            }
        }
        {
            auto p = makeProcessor (1, 48000.0, 256);
            samplerOnly (p->apvts);
            p->loadSamples ({ a4.getFullPathName() }, true);
            setParam (p->apvts, "smp_tune", 12.0f);
            check (std::abs (playAndMeasure (*p, 48000.0, 69) / 880.0 - 1.0) < 0.002, "Tune +12 plays an octave up");
            setParam (p->apvts, "smp_tune", 0.0f);
            setParam (p->apvts, "smp_keytrack", 0.0f);
            check (std::abs (playAndMeasure (*p, 48000.0, 36) / 440.0 - 1.0) < 0.002, "Key Track off: every key plays the sample's own pitch");
        }
        {   // no root anywhere: the ROOT knob decides
            const auto plain = writeWav ("plain tone", 440.0, 1.0, 48000.0);
            auto p = makeProcessor (1, 48000.0, 256);
            samplerOnly (p->apvts);
            setParam (p->apvts, "smp_root", 57.0f);   // A3: the A4 tone sounds an octave up from its root
            p->loadSamples ({ plain.getFullPathName() }, true);
            check (std::abs (playAndMeasure (*p, 48000.0, 57) / 440.0 - 1.0) < 0.002, "ROOT knob used for a sample without a root");
        }

        // ---- several samples: zones over the keyboard, velocity layers
        {
            const auto lo = writeWav ("multi_A2", 110.0, 1.0, 48000.0), hi = writeWav ("multi_A5", 880.0, 1.0, 48000.0);
            auto p = makeProcessor (1, 48000.0, 256);
            samplerOnly (p->apvts);
            p->loadSamples ({ hi.getFullPathName(), lo.getFullPathName() }, true);
            auto set = p->getSampleSet();
            check (set != nullptr && set->zones.size() == 2, "two samples loaded");
            if (set != nullptr && set->zones.size() == 2)
                check (set->zones[0].lowKey == 0 && set->zones[0].highKey == 63 && set->zones[1].lowKey == 64 && set->zones[1].highKey == 127,
                       "zones split halfway between A2 and A5");
            check (std::abs (playAndMeasure (*p, 48000.0, 57) / 220.0 - 1.0) < 0.002, "A3 plays from the A2 sample");
            check (std::abs (playAndMeasure (*p, 48000.0, 84) / 1046.5 - 1.0) < 0.002, "C6 plays from the A5 sample");
        }
        {
            const auto soft = writeWav ("layer_C4_soft", 261.626, 1.0, 48000.0, 0.1f), loud = writeWav ("layer_C4_loud", 261.626, 1.0, 48000.0, 0.8f);
            auto p = makeProcessor (1, 48000.0, 256);
            samplerOnly (p->apvts);
            p->loadSamples ({ loud.getFullPathName(), soft.getFullPathName() }, true);
            auto quiet = run (*p, 1, 48000.0, 256, 0.3, { { 60, 0.2f, 0.0, 0.25 } });
            run (*p, 1, 48000.0, 256, 0.5, {});
            auto strong = run (*p, 1, 48000.0, 256, 0.3, { { 60, 1.0f, 0.0, 0.25 } });
            std::cout << "  velocity layers: soft note rms " << quiet.rms() << ", hard note rms " << strong.rms() << std::endl;
            check (strong.rms() > quiet.rms() * 4.0, "same root twice = velocity layers (quiet sample for soft notes)");
        }

        // ---- loops, and the ends of samples
        const auto shortTone = writeWav ("short_A4", 440.0, 0.2, 48000.0);
        for (const auto* mode : { "Off", "Forward", "Ping-Pong" })
        {
            auto p = makeProcessor (1, 48000.0, 256);
            samplerOnly (p->apvts);
            p->loadSamples ({ shortTone.getFullPathName() }, true);
            setChoice (p->apvts, "smp_loop", mode);
            setParam (p->apvts, "smp_loop_start", 0.2f);
            setParam (p->apvts, "smp_loop_end", 0.8f);
            setParam (p->apvts, "smp_xfade", 0.1f);
            const auto st = run (*p, 1, 48000.0, 256, 1.0, { { 69, 1.0f, 0.0, 2.0 } });
            check (st.finite && st.peak <= 1.0001f, juce::String ("loop ") + mode + ": bounded");
            check (st.maxJump < 0.03f, juce::String ("loop ") + mode + ": no clicks (largest step " + juce::String (st.maxJump, 4) + ")");
            const auto later = run (*p, 1, 48000.0, 256, 0.5, {});   // still holding the key, 1 s after a 0.2 s sample
            if (juce::String (mode) == "Off")
                check (later.peak < 1.0e-4f, "no loop: silent after the sample ends");
            else
                check (later.rms() > 0.05, juce::String ("loop ") + mode + ": keeps sounding while the key is held (rms " + juce::String (later.rms()) + ")");
        }
        {   // a sample that ends at full level must not click when it runs out
            const auto dc = writeWav ("level_A4", 0.0, 0.1, 48000.0, 0.8f);
            auto p = makeProcessor (1, 48000.0, 256);
            samplerOnly (p->apvts);
            setParam (p->apvts, "flt_type", 0.0f);
            p->loadSamples ({ dc.getFullPathName() }, true);
            std::vector<float> cap;
            run (*p, 1, 48000.0, 256, 0.5, { { 69, 1.0f, 0.05, 0.4 } }, {}, &cap);
            float onsetJump = 0.0f, endJump = 0.0f;   // the note's own attack vs the moment the sample runs out (0.15 s)
            for (size_t i = 1; i < cap.size(); ++i)
                (i < (size_t) (0.1 * 48000.0) ? onsetJump : endJump) = juce::jmax (i < (size_t) (0.1 * 48000.0) ? onsetJump : endJump, std::abs (cap[i] - cap[i - 1]));
            std::cout << "  constant-level sample: largest step at the attack " << onsetJump << ", where the sample ends " << endJump << std::endl;
            check (endJump < 0.005f, "a sample that stops abruptly is faded out (largest step " + juce::String (endJump, 4) + ")");
            setParam (p->apvts, "smp_start", 0.5f);   // and starting in the middle fades in
            const auto st2 = run (*p, 1, 48000.0, 256, 0.3, { { 69, 1.0f, 0.05, 0.25 } });
            check (st2.maxJump < 0.02f, "starting mid-sample is faded in (largest step " + juce::String (st2.maxJump, 4) + ")");
        }

        // ---- sessions remember their samples; missing files are reported, not fatal
        {
            SynthProcessor a;
            a.loadSamples ({ a4.getFullPathName() }, true);
            juce::MemoryBlock mb;
            a.getStateInformation (mb);
            SynthProcessor b;
            b.setStateInformation (mb.getData(), (int) mb.getSize());
            check (b.waitForSamples (20000), "session samples load");
            auto set = b.getSampleSet();
            check (set != nullptr && set->zones.size() == 1 && b.getSamplePaths() == juce::StringArray (a4.getFullPathName()),
                   "a reopened session has its samples again");

            SynthProcessor c;
            c.loadSamples ({ testDir().getChildFile ("does not exist.wav").getFullPathName(), a4.getFullPathName() }, true);
            auto cs = c.getSampleSet();
            check (cs != nullptr && cs->zones.size() == 1 && cs->problems.size() == 1, "a missing file is reported and the others still load");

            c.clearSamples();
            check (c.getSampleSet() == nullptr && c.getSamplePaths().isEmpty(), "CLEAR empties the sampler");
        }

        // ---- loading and swapping while notes play (the audio thread must never wait or crash)
        {
            const auto other = writeWav ("other_C3", 130.81, 0.5, 48000.0, 0.5f, 2);
            auto p = makeProcessor (2, 48000.0, 128);
            samplerOnly (p->apvts);
            setChoice (p->apvts, "smp_loop", "Forward");
            juce::Random rng (11);
            const auto st = run (*p, 2, 48000.0, 128, 3.0, chord (2.5), [&] (int blk, juce::MidiBuffer& m)
            {
                if (blk % 25 == 0)
                {
                    switch (rng.nextInt (3))
                    {
                        case 0:  p->loadSamples ({ a4.getFullPathName() }); break;
                        case 1:  p->loadSamples ({ other.getFullPathName(), shortTone.getFullPathName() }); break;
                        default: p->clearSamples(); break;
                    }
                }
                if (blk % 10 == 0) m.addEvent (juce::MidiMessage::noteOn (1, 40 + rng.nextInt (40), (juce::uint8) 100), 0);
            });
            check (st.finite && st.peak <= 1.0001f, "swapping samples while playing");
            p->waitForSamples (20000);
            for (int i = 0; i < 4; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (300);   // the graveyard frees old sets
        }
        testDir().deleteRecursively();
    }

    // ------------------------------------------------------------------
    // DRIVE helpers: the spectrum of a captured signal (Hann window), and what share of it is harmonics of f

    struct Spectrum
    {
        std::vector<float> power;   // per bin
        double binHz = 1.0;
        double at (double f, int width = 4) const   // power around frequency f
        {
            const int c = (int) std::round (f / binHz);
            double p = 0.0;
            for (int b = juce::jmax (0, c - width); b <= juce::jmin ((int) power.size() - 1, c + width); ++b) p += power[(size_t) b];
            return p;
        }
        double total() const { double p = 0.0; for (auto v : power) p += v; return p; }
    };

    Spectrum spectrum (const std::vector<float>& x, size_t from, double sr)
    {
        constexpr int order = 15, size = 1 << order;
        std::vector<float> buf ((size_t) size * 2, 0.0f);
        for (int i = 0; i < size && from + (size_t) i < x.size(); ++i)
            buf[(size_t) i] = x[from + (size_t) i] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (size - 1)));
        juce::dsp::FFT fft (order);
        fft.performFrequencyOnlyForwardTransform (buf.data());
        Spectrum s;
        s.binHz = sr / size;
        s.power.resize (size / 2);
        for (int i = 1; i < size / 2; ++i) s.power[(size_t) i] = buf[(size_t) i] * buf[(size_t) i];
        return s;
    }

    double db (double ratio) { return 10.0 * std::log10 (juce::jmax (1.0e-20, ratio)); }

    // everything that is not a harmonic of f (aliasing, noise), relative to all of it, in dB
    double inharmonicDb (const Spectrum& s, double f, double sr)
    {
        double harmonic = 0.0;
        for (int k = 1; k * f < sr * 0.5 - 50.0; ++k) harmonic += s.at (k * f);
        return db ((s.total() - harmonic) / s.total());
    }

    void testDrive()
    {
        section ("DRIVE: distortion, aggression, grit");
        const double sr = 48000.0;
        auto play = [&] (std::function<void (juce::AudioProcessorValueTreeState&)> setup, int key = 57, std::function<void (int, juce::MidiBuffer&)> perBlock = {})
        {
            auto p = makeProcessor (1, sr, 256);
            makeSine (p->apvts);
            setParam (p->apvts, "master_volume", 0.0f);
            if (setup) setup (p->apvts);
            std::vector<float> cap;
            const auto st = run (*p, 1, sr, 256, 1.5, { { key, 1.0f, 0.0, 10.0 } }, perBlock, &cap);
            check (st.finite && st.peak <= 1.0001f, "bounded");
            return cap;
        };
        auto rmsOf = [] (const std::vector<float>& x, size_t from) { double s = 0.0; for (size_t i = from; i < x.size(); ++i) s += (double) x[i] * x[i]; return std::sqrt (s / (double) (x.size() - from)); };
        const size_t from = (size_t) (0.3 * sr);
        const double f = 220.0;

        // off: exactly the sound without the section, whatever its knobs say
        const auto plain = play ({});
        const auto offButSet = play ([] (auto& s) { setParam (s, "dist_drive", 1.0f); setParam (s, "dist_grit", 1.0f); setChoice (s, "dist_type", "Fold");
                                                    setParam (s, "dist_inferno", 1.0f); });
        check (plain == offButSet, "DRIVE off: the output is bit-identical to no distortion at all");

        const auto clean = spectrum (plain, from, sr);
        auto harm = [&] (const Spectrum& s, int k) { return db (s.at (k * f) / s.at (f)); };
        std::cout << "  clean sine: 2nd harmonic " << harm (clean, 2) << " dB, 3rd " << harm (clean, 3) << " dB" << std::endl;

        const auto soft = spectrum (play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setParam (s, "dist_drive", 0.6f); setParam (s, "dist_aggro", 0.0f); }), from, sr);
        std::cout << "  SOFT:  2nd " << harm (soft, 2) << " dB, 3rd " << harm (soft, 3) << " dB" << std::endl;
        check (harm (soft, 3) > -30.0, "SOFT adds odd harmonics");
        check (harm (soft, 2) < -50.0, "SOFT (no aggression) stays symmetric: no even harmonics");

        const auto tube = spectrum (play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setChoice (s, "dist_type", "Tube"); setParam (s, "dist_drive", 0.6f); setParam (s, "dist_aggro", 0.0f); }), from, sr);
        std::cout << "  TUBE:  2nd " << harm (tube, 2) << " dB, 3rd " << harm (tube, 3) << " dB" << std::endl;
        check (harm (tube, 2) > -40.0, "TUBE adds even harmonics");

        const auto aggro = spectrum (play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setParam (s, "dist_drive", 0.6f); setParam (s, "dist_aggro", 1.0f); }), from, sr);
        std::cout << "  SOFT + AGGRO 100 %: 2nd " << harm (aggro, 2) << " dB, 3rd " << harm (aggro, 3) << " dB" << std::endl;
        check (harm (aggro, 2) > -40.0, "AGGRO makes it lopsided (even harmonics)");

        const auto fold = spectrum (play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setChoice (s, "dist_type", "Fold"); setParam (s, "dist_drive", 0.8f); setParam (s, "dist_aggro", 0.0f); }), from, sr);
        double highFold = 0.0, highSoft = 0.0;
        for (int k = 7; k <= 21; k += 2) { highFold += fold.at (k * f); highSoft += soft.at (k * f); }
        std::cout << "  FOLD vs SOFT, harmonics 7-21: " << db (highFold / fold.at (f)) << " dB vs " << db (highSoft / soft.at (f)) << " dB" << std::endl;
        check (db (highFold / fold.at (f)) > db (highSoft / soft.at (f)) + 10.0, "FOLD is much richer in high harmonics");

        // INFERNO: a second, rectifying stage
        {
            const auto inferno = spectrum (play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setParam (s, "dist_drive", 0.6f); setParam (s, "dist_aggro", 0.0f);
                                                                setParam (s, "dist_inferno", 1.0f); }), from, sr);
            double highInf = 0.0;
            for (int k = 7; k <= 21; k += 2) highInf += inferno.at (k * f);
            std::cout << "  INFERNO (SOFT, drive 60 %): 2nd " << harm (inferno, 2) << " dB, 4th " << harm (inferno, 4) << " dB, harmonics 7-21 "
                      << db (highInf / inferno.at (f)) << " dB (SOFT alone: 2nd " << harm (soft, 2) << ", 7-21 " << db (highSoft / soft.at (f)) << ")" << std::endl;
            check (harm (inferno, 2) > -25.0, "INFERNO adds strong even harmonics (the octave-up fuzz)");
            check (db (highInf / inferno.at (f)) > db (highSoft / soft.at (f)) + 6.0, "INFERNO is richer in high harmonics than DRIVE alone");

            const double rSoft = rmsOf (play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setParam (s, "dist_drive", 0.6f); }), from);
            const double rInf = rmsOf (play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setParam (s, "dist_drive", 0.6f); setParam (s, "dist_inferno", 1.0f); }), from);
            std::cout << "  INFERNO level vs DRIVE alone: " << db (rInf * rInf / (rSoft * rSoft)) << " dB" << std::endl;
            check (std::abs (db (rInf * rInf / (rSoft * rSoft))) < 3.0, "INFERNO keeps the level within 3 dB");

            const auto hot = spectrum (play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setChoice (s, "dist_type", "Hard"); setParam (s, "dist_drive", 1.0f);
                                                            setParam (s, "dist_inferno", 1.0f); }, 93), from, sr);
            const double alias = inharmonicDb (hot, 1760.0, sr);
            std::cout << "  INFERNO + HARD at full drive on A6: aliasing and noise " << alias << " dB below the sound" << std::endl;
            check (alias < -35.0, "INFERNO on a high note stays clean of aliasing (" + juce::String (alias, 1) + " dB)");

            // pressing INFERNO while a note plays: no click
            auto steadyJump = [&] (bool inf)
            {
                auto x = play ([inf] (auto& s) { setParam (s, "dist_on", 1.0f); setParam (s, "dist_drive", 0.3f); setParam (s, "dist_inferno", inf ? 1.0f : 0.0f); });
                float j = 0.0f; for (size_t i = from + 1; i < x.size(); ++i) j = juce::jmax (j, std::abs (x[i] - x[i - 1])); return j;
            };
            const float limit = juce::jmax (steadyJump (true), steadyJump (false)) * 1.5f + 0.002f;
            auto p = makeProcessor (1, sr, 256);
            makeSine (p->apvts);
            setParam (p->apvts, "master_volume", 0.0f);
            setParam (p->apvts, "dist_on", 1.0f);
            setParam (p->apvts, "dist_drive", 0.3f);
            std::vector<float> cap;
            run (*p, 1, sr, 256, 1.5, { { 57, 1.0f, 0.0, 10.0 } }, [&] (int blk, juce::MidiBuffer&)
            {
                if (blk == 70 || blk == 170) setParam (p->apvts, "dist_inferno", 1.0f);
                if (blk == 120 || blk == 220) setParam (p->apvts, "dist_inferno", 0.0f);
            }, &cap);
            float jump = 0.0f;
            for (size_t i = from + 1; i < cap.size(); ++i) jump = juce::jmax (jump, std::abs (cap[i] - cap[i - 1]));
            check (jump < limit, "pressing INFERNO while playing does not click (largest step " + juce::String (jump, 4) + ", steady " + juce::String (limit, 4) + ")");
        }

        // high note, hard clipping at full drive: the 4x oversampling keeps aliasing (out-of-tune whistles) down
        {
            const double fh = 1760.0;
            const auto hard = spectrum (play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setChoice (s, "dist_type", "Hard"); setParam (s, "dist_drive", 1.0f); setParam (s, "dist_aggro", 0.0f); }, 93), from, sr);
            const double alias = inharmonicDb (hard, fh, sr);
            std::cout << "  HARD clipping at full drive on A6 (1760 Hz): aliasing and noise " << alias << " dB below the sound" << std::endl;
            check (alias < -40.0, "hard clipping a high note stays clean of aliasing (" + juce::String (alias, 1) + " dB)");
        }

        // loudness stays steady as DRIVE goes up
        {
            const double r0 = rmsOf (play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setParam (s, "dist_drive", 0.0f); }), from);
            const double r1 = rmsOf (play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setParam (s, "dist_drive", 1.0f); }), from);
            std::cout << "  level at DRIVE 0 % vs 100 %: " << db (r1 * r1 / (r0 * r0)) << " dB" << std::endl;
            check (std::abs (db (r1 * r1 / (r0 * r0))) < 10.0, "DRIVE keeps the level within 10 dB");
        }

        // MIX 0 % is the clean sound; GRIT adds noise and aliasing on purpose
        {
            const auto mixed = play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setParam (s, "dist_drive", 1.0f); setParam (s, "dist_mix", 0.0f); });
            const auto sp = spectrum (mixed, from, sr);
            check (std::abs (db (rmsOf (mixed, from) * rmsOf (mixed, from) / (rmsOf (plain, from) * rmsOf (plain, from)))) < 0.5 && harm (sp, 3) < -60.0,
                   "MIX 0 % sounds clean (3rd harmonic " + juce::String (harm (sp, 3), 1) + " dB)");
            const auto gritty = spectrum (play ([] (auto& s) { setParam (s, "dist_on", 1.0f); setParam (s, "dist_drive", 0.0f); setParam (s, "dist_grit", 1.0f); }), from, sr);
            std::cout << "  GRIT 100 %: non-harmonic content " << inharmonicDb (gritty, f, sr) << " dB" << std::endl;
            check (inharmonicDb (gritty, f, sr) > -40.0, "GRIT adds digital dirt");
        }

        // switching on/off and changing type while a note plays: no clicks
        {
            auto steady = [&] (bool on) { auto x = play ([on] (auto& s) { setParam (s, "dist_on", on ? 1.0f : 0.0f); setParam (s, "dist_drive", 0.3f); });
                                          float j = 0.0f; for (size_t i = from + 1; i < x.size(); ++i) j = juce::jmax (j, std::abs (x[i] - x[i - 1])); return j; };
            const float limit = juce::jmax (steady (true), steady (false)) * 1.5f + 0.002f;
            auto p = makeProcessor (1, sr, 256);
            makeSine (p->apvts);
            setParam (p->apvts, "master_volume", 0.0f);
            setParam (p->apvts, "dist_drive", 0.3f);
            std::vector<float> cap;
            run (*p, 1, sr, 256, 2.0, { { 57, 1.0f, 0.0, 10.0 } }, [&] (int blk, juce::MidiBuffer&)
            {
                if (blk == 60)  setParam (p->apvts, "dist_on", 1.0f);
                if (blk == 120) setChoice (p->apvts, "dist_type", "Tube");
                if (blk == 180) setParam (p->apvts, "dist_on", 0.0f);
                if (blk == 240) setParam (p->apvts, "dist_on", 1.0f);
                if (blk == 300) setParam (p->apvts, "dist_drive", 0.6f);
            }, &cap);
            float jump = 0.0f;
            size_t where = 0;
            for (size_t i = from + 1; i < (size_t) (300 * 256); ++i)   // up to the DRIVE change (more drive = a steeper wave, not a click)
                if (std::abs (cap[i] - cap[i - 1]) > jump) { jump = std::abs (cap[i] - cap[i - 1]); where = i; }
            std::cout << "  largest step while switching: " << jump << " at block " << where / 256 << std::endl;
            check (jump < limit, "switching DRIVE and its type while playing does not click (largest step " + juce::String (jump, 4)
                                 + ", steady sound " + juce::String (limit, 4) + ")");
        }
    }

    // ------------------------------------------------------------------
    void testLorentz()
    {
        section (juce::String::fromUTF8 ("\xce\xb3: the Lorentz boost (relativistic Doppler)"));
        check (std::abs (Lorentz::gamma (0.6) - 1.25) < 1e-9 && std::abs (Lorentz::gamma (0.8) - 5.0 / 3.0) < 1e-9, "Lorentz factor: 1.25 at 0.6 c, 5/3 at 0.8 c");
        check (std::abs (Lorentz::doppler (0.6, 0.0) - 2.0) < 1e-9 && std::abs (Lorentz::doppler (0.6, 180.0) - 0.5) < 1e-9
               && std::abs (Lorentz::doppler (0.6, 90.0) - 0.8) < 1e-9 && std::abs (Lorentz::doppler (0.0, 37.0) - 1.0) < 1e-12,
               "Doppler factor: x2 coming, x0.5 going, 1/gamma across, 1 at rest");
        check (std::abs (Lorentz::doppler (0.6, juce::radiansToDegrees (std::acos (1.0 / 3.0))) - 1.0) < 1e-9, "no shift where cos theta = (1 - 1/gamma) / beta");

        const double sr = 48000.0;
        auto play = [&] (std::function<void (juce::AudioProcessorValueTreeState&)> setup, double seconds, std::vector<float>& cap, int key = 57)
        {
            auto p = makeProcessor (1, sr, 256);
            makeSine (p->apvts);
            setup (p->apvts);
            cap.clear();
            run (*p, 1, sr, 256, seconds, { { key, 0.8f, 0.0, seconds } }, {}, &cap);
        };

        // the pitch, in every direction (A3 = 220 Hz at 0.6 c)
        struct Case { float angle; double expected; const char* what; };
        for (auto c : { Case { 0.0f, 440.0, "coming at you: an octave up" }, Case { 180.0f, 110.0, "going away: an octave down" },
                        Case { 90.0f, 176.0, "passing across: down by 1/gamma (time dilation)" },
                        Case { (float) juce::radiansToDegrees (std::acos (1.0 / 3.0)), 220.0, "at 70.5 degrees: no shift" } })
        {
            std::vector<float> cap;
            play ([&] (auto& st) { setParam (st, "lz_on", 1.0f); setParam (st, "lz_beta", 0.6f); setParam (st, "lz_angle", c.angle); }, 1.0, cap);
            const double hz = measureFrequency (cap, sr, (size_t) (0.3 * sr));
            check (std::abs (1200.0 * std::log2 (hz / c.expected)) < 3.0, juce::String (c.what) + ": " + juce::String (hz, 2) + " Hz (expected "
                   + juce::String (c.expected, 1) + ")");
        }

        // off, and on at rest, change nothing at all
        {
            std::vector<float> plain, off, rest;
            play ([] (auto&) {}, 1.0, plain);
            play ([&] (auto& st) { setParam (st, "lz_beta", 0.9f); setParam (st, "lz_angle", 30.0f); setParam (st, "lz_time", 50.0f); }, 1.0, off);
            play ([&] (auto& st) { setParam (st, "lz_on", 1.0f); setParam (st, "lz_beta", 0.0f); }, 1.0, rest);
            check (plain == off, "off: bit-identical");
            check (plain == rest, "on at 0 c: bit-identical");
        }

        // TIME: the source's clock. Going away at 0.6 c (D = 0.5) a 0.4 s attack takes 0.8 s with TIME at 100 %
        auto attackTime = [&] (float time)
        {
            std::vector<float> cap;
            play ([&] (auto& st) { setParam (st, "lz_on", 1.0f); setParam (st, "lz_beta", 0.6f); setParam (st, "lz_angle", 180.0f);
                                   setParam (st, "lz_time", time); setParam (st, "amp_attack", 0.4f); }, 2.0, cap);
            const int w = (int) (0.01 * sr);
            std::vector<double> rms;
            for (size_t i = 0; i + (size_t) w <= cap.size(); i += (size_t) w)
            {
                double sum = 0.0;
                for (int j = 0; j < w; ++j) sum += cap[i + (size_t) j] * cap[i + (size_t) j];
                rms.push_back (std::sqrt (sum / w));
            }
            const double top = *std::max_element (rms.begin(), rms.end());
            for (size_t i = 0; i < rms.size(); ++i) if (rms[i] >= 0.95 * top) return (double) i * 0.01;
            return -1.0;
        };
        const double t0 = attackTime (0.0f), t100 = attackTime (100.0f), t50 = attackTime (50.0f);
        check (t100 > t0 * 1.8 && t100 < t0 * 2.2 && t50 > t0 * 1.25 && t50 < t0 * 1.6,
               "TIME: the attack is heard " + juce::String (t100 / t0, 2) + "x longer at 100 %, " + juce::String (t50 / t0, 2) + "x at 50 % (expected 2 and 1.41)");

        // switching on and sweeping glide: no jumps in pitch
        {
            Lorentz::Boost b;
            b.prepare (sr);
            b.advance (16, false, 0.9f, 0.0f);
            float prev = 0.0f, worst = 0.0f;
            for (int i = 0; i < (int) (1.0 * sr / 16); ++i)
            {
                const float v = b.advance (16, true, 0.9f, i < 1000 ? 0.0f : 180.0f);
                worst = juce::jmax (worst, std::abs (v - prev));
                prev = v;
            }
            const float total = (float) (std::log (Lorentz::doppler (0.9, 0.0)) - std::log (Lorentz::doppler (0.9, 180.0)));
            check (worst < 0.01f * total, "switching on or turning theta glides over ~60 ms (largest step " + juce::String (100.0f * worst / total, 2)
                   + " % of a full sweep per 16 samples)");
            check (std::abs (b.getLogDoppler() - (float) std::log (Lorentz::doppler (0.9, 180.0))) < 0.01f, "and arrives");
        }

        // the panel's name and colour follow the shift
        {
            auto p = makeProcessor (2, sr, 512);
            std::unique_ptr<SynthEditor> ed (dynamic_cast<SynthEditor*> (p->createEditor()));
            check (ed != nullptr, "editor created");
            if (ed == nullptr) return;
            for (auto [angle, want] : { std::pair<float, Lorentz::Shift> { 10.0f, Lorentz::Shift::blue }, { 170.0f, Lorentz::Shift::red } })
            {
                setParam (p->apvts, "lz_angle", angle);
                for (int i = 0; i < 4; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
                check (ed->getBoostView().getShift() == want, juce::String ("the panel shows ") + Lorentz::shiftName (want));
            }
        }
    }

    // ------------------------------------------------------------------
    void testGod()
    {
        section ("GOD FREQUENCY: 432 Hz tuning and the drone");
        check (juce::exactlyEqual (God::semitonesFor (440.0f), 0.0f) && std::abs (God::semitonesFor (432.0f) * 100.0f + 31.77f) < 0.01f,
               "432 Hz is 31.77 cents below 440 Hz; 440 Hz changes nothing");
        const double sr = 48000.0;
        auto play = [&] (std::function<void (juce::AudioProcessorValueTreeState&)> setup, std::vector<Note> notes, double seconds, std::vector<float>& cap)
        {
            auto p = makeProcessor (1, sr, 256);
            makeSine (p->apvts);
            setup (p->apvts);
            cap.clear();
            run (*p, 1, sr, 256, seconds, notes, {}, &cap);
        };
        // tuning
        for (auto [key, a4, expected] : { std::tuple<int, float, double> { 69, 432.0f, 432.0 }, { 57, 432.0f, 216.0 }, { 69, 440.0f, 440.0 }, { 69, 415.0f, 415.0 } })
        {
            std::vector<float> cap;
            play ([&] (auto& st) { setParam (st, "god_a4", a4); }, { { key, 0.8f, 0.0, 1.0 } }, 1.0, cap);
            const double hz = measureFrequency (cap, sr, (size_t) (0.2 * sr));
            check (std::abs (1200.0 * std::log2 (hz / expected)) < 1.0, "A4 = " + juce::String (a4, 0) + " Hz: note " + juce::String (key)
                   + " plays " + juce::String (hz, 2) + " Hz (expected " + juce::String (expected, 1) + ")");
        }
        // off (level 0): bit-identical, whatever the tone
        {
            std::vector<float> plain, set;
            play ([] (auto&) {}, chord (1.0), 1.5, plain);
            play ([&] (auto& st) { setChoice (st, "god_tone", "528 Hz"); }, chord (1.0), 1.5, set);
            check (plain == set, "drone at level 0: bit-identical");
        }
        // the drone: every tone at its frequency, only while something sounds
        for (int t = 0; t < God::numTones; ++t)
        {
            std::vector<float> cap;
            play ([&] (auto& st) { setParam (st, "osc1_level", 0.0f); setChoice (st, "god_tone", juce::String (God::toneChoices[t]) + " Hz");
                                   setParam (st, "god_level", 1.0f); setParam (st, "amp_release", 0.05f); },
                  { { 60, 0.8f, 0.0, 1.0 } }, 3.0, cap);
            const double hz = measureFrequency (std::vector<float> (cap.begin() + (int) (0.4 * sr), cap.begin() + (int) (0.95 * sr)), sr, 0);
            double tail = 0.0;
            for (size_t i = (size_t) (2.5 * sr); i < cap.size(); ++i) tail = std::max (tail, (double) std::abs (cap[i]));
            check (std::abs (1200.0 * std::log2 (hz / God::toneHz[t])) < 1.0 && tail < 1.0e-3,
                   "drone " + juce::String (God::toneChoices[t]) + " Hz: " + juce::String (hz, 2) + " Hz while playing, silent after (" + juce::String (tail, 6) + ")");
            if (t == 0)
            {
                float first = 0.0f;
                for (int i = 0; i < 48; ++i) first = juce::jmax (first, std::abs (cap[(size_t) i]));
                check (first < 0.01f, "the drone fades in (no click): first millisecond peaks at " + juce::String (first, 5));
            }
        }
        {
            std::vector<float> cap;
            play ([&] (auto& st) { setParam (st, "god_level", 1.0f); }, {}, 1.0, cap);
            check (std::all_of (cap.begin(), cap.end(), [] (float v) { return juce::exactlyEqual (v, 0.0f); }), "no notes: the drone does not hum on its own");
        }
        // the 440 / 432 buttons
        {
            auto p = makeProcessor (2, sr, 512);
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            juce::TextButton* b432 = nullptr;
            for (auto* c : ed->getChildren())
                if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == "432") b432 = b;
            check (b432 != nullptr, "the 432 button is there");
            if (b432 != nullptr && b432->onClick)
            {
                b432->onClick();
                auto* prm = p->apvts.getParameter ("god_a4");
                check (std::abs (prm->convertFrom0to1 (prm->getValue()) - 432.0f) < 0.05f && b432->getToggleState(), "pressing 432 tunes to 432 Hz and lights up");
            }
        }
    }

    // ------------------------------------------------------------------
    void testStrings()
    {
        section ("STRING THEORY: a closed string on curled-up dimensions");
        Strings::Spectrum a, b;
        Strings::compute (1.0f, 1, 0.5f, a);
        check (a.count == Strings::maxModes && std::abs (a.modes[0].mass2 - 1.0f) < 1e-4f && std::abs (a.modes[1].mass2 - 2.0f) < 1e-4f
               && std::abs (a.modes[1].ratio - std::sqrt (2.0f)) < 1e-4f, "R 1, one circle: M^2 = 1, 2, ... so the partials are at 1, sqrt 2, ...");
        for (int d : { 1, 3, 6 })
        {
            Strings::compute (1.0f, d, 0.5f, a);
            check (std::abs (a.modes[0].degeneracy - (float) (4 * d + 1)) < 0.5f,
                   juce::String (d) + " curled-up dimension(s): the lightest level is shared by " + juce::String (a.modes[0].degeneracy, 0) + " states (4D + 1 = "
                   + juce::String (4 * d + 1) + ")");
        }
        // T-duality: R and 1/R give the same spectrum, in every number of dimensions
        int dualOk = 0, dualAll = 0;
        for (float R : { 0.3f, 0.5f, 0.77f, 1.6f, 2.7f })
            for (int d = 1; d <= Strings::maxDims; ++d)
            {
                Strings::compute (R, d, 0.5f, a);
                Strings::compute (1.0f / R, d, 0.5f, b);
                bool same = a.count == b.count;
                for (int k = 0; same && k < a.count; ++k)
                    same = std::abs (a.modes[(size_t) k].mass2 - b.modes[(size_t) k].mass2) < 1e-3f * (1.0f + a.modes[(size_t) k].mass2)
                        && std::abs (a.modes[(size_t) k].degeneracy - b.modes[(size_t) k].degeneracy) < 0.5f;
                dualOk += same ? 1 : 0;
                ++dualAll;
            }
        check (dualOk == dualAll, "T-duality: R and 1/R give the same masses and degeneracies (" + juce::String (dualOk) + " of " + juce::String (dualAll) + ")");
        // tension tilts the loudness: high partials louder at high tension
        Strings::compute (1.0f, 2, 0.0f, a);
        Strings::compute (1.0f, 2, 1.0f, b);
        check (b.modes[10].amp / b.modes[0].amp > 3.0f * a.modes[10].amp / a.modes[0].amp, "TENSION brightens the string");

        const double sr = 48000.0;
        auto play = [&] (std::function<void (juce::AudioProcessorValueTreeState&)> setup, std::vector<Note> notes, double seconds, std::vector<float>& cap)
        {
            auto p = makeProcessor (1, sr, 256);
            makeSine (p->apvts);
            setup (p->apvts);
            cap.clear();
            run (*p, 1, sr, 256, seconds, notes, {}, &cap);
        };
        {
            std::vector<float> plain, off;
            play ([] (auto&) {}, chord (1.0), 1.5, plain);
            play ([&] (auto& st) { setParam (st, "st_radius", 0.5f); setParam (st, "st_dims", 4.0f); setParam (st, "st_mix", 1.0f); }, chord (1.0), 1.5, off);
            check (plain == off, "off: bit-identical");
        }
        // on: the partials sit where the spectrum says (A3, R 1, one circle: 220 Hz x 1, 1.414, 1.732, 2, 2.236)
        auto stringOnly = [&] (float R, int d, float coupling, std::vector<float>& cap, double seconds = 1.5, double hold = 1.0)
        {
            play ([&] (auto& st) { setParam (st, "osc1_level", 0.0f); setParam (st, "st_on", 1.0f); setParam (st, "st_radius", R); setParam (st, "st_dims", (float) d);
                                   setParam (st, "st_coupling", coupling); setParam (st, "st_mix", 1.0f); setParam (st, "st_decay", 4.0f); },
                  { { 57, 0.9f, 0.0, hold } }, seconds, cap);
        };
        {
            std::vector<float> cap;
            stringOnly (1.0f, 1, 0.0f, cap);
            Fourier::Analyser fa;
            fa.setOrder (14 - 1);   // 8192
            const auto& db = fa.analyse (cap.data() + (size_t) (0.1 * sr));
            const double binHz = sr / fa.getSize();
            int found = 0;
            for (float ratio : { 1.0f, std::sqrt (2.0f), std::sqrt (3.0f), 2.0f, std::sqrt (5.0f) })
            {
                const int k = (int) std::round (220.0 * ratio / binHz);
                float here = -200.0f, around = -200.0f;
                for (int j = k - 2; j <= k + 2; ++j) here = juce::jmax (here, db[(size_t) j]);
                for (int j = k - 6; j <= k - 4; ++j) around = juce::jmax (around, db[(size_t) j]);
                found += here > around + 15.0f ? 1 : 0;
            }
            check (found == 5, "the string sounds its spectrum: partials at 220 Hz x 1, sqrt 2, sqrt 3, 2, sqrt 5 (" + juce::String (found) + " of 5)");
            double tail = 0.0;
            for (size_t i = (size_t) (1.45 * sr); i < cap.size(); ++i) tail = juce::jmax (tail, (double) std::abs (cap[i]));
            check (tail < 1.0e-3, "released, it stops ringing (" + juce::String (tail, 6) + ")");
        }
        {
            std::vector<float> small, large;
            stringOnly (0.5f, 2, 0.0f, small);
            stringOnly (2.0f, 2, 0.0f, large);
            double diff = 0.0, peak = 0.0;
            for (size_t i = 0; i < small.size(); ++i) { diff = juce::jmax (diff, (double) std::abs (small[i] - large[i])); peak = juce::jmax (peak, (double) std::abs (small[i])); }
            check (peak > 0.01 && diff < 1.0e-4 * peak, "T-duality, heard: R 0.5 and R 2 sound the same (largest difference " + juce::String (diff / peak, 7) + " of the peak)");
        }
        // the worst case: 16 strings, 6 dimensions, full coupling
        {
            auto p = makeProcessor (2, sr, 512);
            setParam (p->apvts, "st_on", 1.0f); setParam (p->apvts, "st_dims", 6.0f); setParam (p->apvts, "st_coupling", 1.0f);
            setParam (p->apvts, "st_radius", 0.77f); setParam (p->apvts, "st_decay", 10.0f);
            std::vector<Note> many;
            for (int k = 0; k < 16; ++k) many.push_back ({ 40 + k * 3, 0.9f, 0.0, 3.0 });
            const auto t0 = std::chrono::steady_clock::now();
            const auto st = run (*p, 2, sr, 512, 2.0, many);
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::cout << "  STRING THEORY worst case (16 strings, 6 dimensions, full coupling): " << juce::String (100.0 * secs / 2.0, 1) << " % of real time (this build)" << std::endl;
            check (std::isfinite (st.peak) && st.peak < 1.5f, "worst case stays finite and below clipping");
        }
        // sweeping the radius while notes ring: smooth
        {
            auto p = makeProcessor (1, sr, 256);
            makeSine (p->apvts);
            setParam (p->apvts, "osc1_level", 0.0f); setParam (p->apvts, "st_on", 1.0f); setParam (p->apvts, "st_mix", 1.0f); setParam (p->apvts, "st_dims", 3.0f);
            std::vector<float> cap;
            int blockNo = 0;
            run (*p, 1, sr, 256, 2.0, { { 57, 0.9f, 0.0, 2.0 } }, [&] (int, juce::MidiBuffer&)
            {
                const float t = (float) (blockNo++) / (float) (2.0 * sr / 256);
                setParam (p->apvts, "st_radius", std::exp (std::log (0.25f) + std::log (16.0f) * t));
            }, &cap);
            float jump = 0.0f;
            for (size_t i = (size_t) (0.05 * sr); i + 1 < cap.size(); ++i) jump = juce::jmax (jump, std::abs (cap[i + 1] - cap[i]));
            check (std::all_of (cap.begin(), cap.end(), [] (float v) { return std::isfinite (v); }) && jump < 0.2f,
                   "sweeping RADIUS from 0.25 to 4 while a string rings: no jumps (largest step " + juce::String (jump, 4) + ")");
        }
        // page 3
        {
            auto p = makeProcessor (2, sr, 512);
            std::unique_ptr<SynthEditor> ed (dynamic_cast<SynthEditor*> (p->createEditor()));
            if (ed == nullptr) { check (false, "editor"); return; }
            ed->setPage (3);
            setParam (p->apvts, "st_dims", 6.0f);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds());
            check (ed->getStringView().isVisible() && ! ed->getFourierView().isVisible() && ed->getStringView().getFold() == 5,
                   "page 3: STRING THEORY alone; 6 dimensions draw the quintic (k = 5)");
        }
    }

    // ------------------------------------------------------------------
    void testFourier()
    {
        section ("FOURIER: spectrum and spectrogram");
        // the transform itself: a sine of amplitude 0.5 (-6 dB) at every size
        for (int order = Fourier::minOrder; order <= Fourier::maxOrder; ++order)
        {
            Fourier::Analyser a;
            a.setOrder (order);
            const int n = a.getSize();
            const double sr = 48000.0, binHz = sr / n;
            const double hz = std::round (1000.0 / binHz) * binHz;   // right on a bin: the level reads exactly
            std::vector<float> x ((size_t) n);
            for (int i = 0; i < n; ++i) x[(size_t) i] = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr);
            const auto& db = a.analyse (x.data());
            int best = 0;
            for (int k = 1; k < (int) db.size(); ++k) if (db[(size_t) k] > db[(size_t) best]) best = k;
            const int far = (int) std::round (5000.0 / binHz);
            check (std::abs (best * binHz - hz) < 0.5 && std::abs (db[(size_t) best] + 6.02f) < 0.2f && db[(size_t) far] < -90.0f,
                   "FFT " + juce::String (n) + ": a -6 dB sine at " + juce::String (hz, 1) + " Hz reads " + juce::String (db[(size_t) best], 2)
                   + " dB in the right bin, nothing far away");

            // on the log axis the peak is where 1 kHz is, and a sine between bins is not lost
            std::vector<float> logged (300);
            a.toLogScale (logged.data(), 300, sr);
            const int at = (int) (std::max_element (logged.begin(), logged.end()) - logged.begin());
            check (std::abs (at - Fourier::Analyser::xOf ((float) hz) * 299.0f) <= 2.0f, "FFT " + juce::String (n) + ": the peak is at 1 kHz on the log axis");
            for (int i = 0; i < n; ++i) x[(size_t) i] = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * (hz + 0.5 * binHz) * i / sr);
            a.analyse (x.data());
            a.toLogScale (logged.data(), 300, sr);
            check (*std::max_element (logged.begin(), logged.end()) > -6.02f - 1.6f, "FFT " + juce::String (n) + ": between two bins, at most the Hann 1.4 dB dip");
        }

        // the ring: always the latest samples, oldest first
        {
            auto ring = std::make_unique<Fourier::Ring>();
            std::vector<float> v (5000);
            float counter = 0.0f;
            for (int block = 0; block < 9; ++block)
            {
                for (auto& s : v) s = counter++;
                ring->push (v.data(), (int) v.size());
            }
            std::vector<float> got (8192);
            ring->readLatest (got.data(), 8192);
            bool ok = true;
            for (int i = 0; i < 8192; ++i) ok = ok && juce::exactlyEqual (got[(size_t) i], counter - 8192.0f + (float) i);
            check (ok && ring->totalWritten() == 45000, "the ring returns the latest 8192 samples in order");
        }

        // in the window: A4 played -> the panel finds 440 Hz, the spectrogram lights up, the size is saved
        {
            auto p = makeProcessor (2, 48000.0, 512);
            makeSine (p->apvts);
            std::unique_ptr<SynthEditor> ed (dynamic_cast<SynthEditor*> (p->createEditor()));
            check (ed != nullptr, "editor created");
            if (ed == nullptr) return;
            auto& fv = ed->getFourierView();
            for (int order = Fourier::minOrder; order <= Fourier::maxOrder; ++order)
            {
                fv.setOrder (order);
                run (*p, 2, 48000.0, 512, 0.5, { { 69, 0.8f, 0.0, 2.0 } });
                fv.update();
                const float hz = fv.getPeakHz();
                check (std::abs (1200.0f * std::log2 (hz / 440.0f)) < 8.0f && fv.getPeakDb() > -40.0f,
                       "FFT " + juce::String (1 << order) + ": A4 is found at " + juce::String (hz, 1) + " Hz (" + juce::String (fv.getPeakDb(), 1) + " dB)");
            }
            const auto& img = fv.getSpectrogram();
            check (img.isValid() && img.getWidth() > 100 && img.getHeight() > 50, "spectrogram image " + juce::String (img.getWidth()) + " x " + juce::String (img.getHeight()));
            // the row of 440 Hz in the newest column is bright, a row far above it is dark
            auto rowOf = [&] (float hz) { return juce::roundToInt ((img.getHeight() - 1) * (1.0f - Fourier::Analyser::xOf (hz))); };
            const auto lit = img.getPixelAt (img.getWidth() - 1, rowOf (440.0f)), dark = img.getPixelAt (img.getWidth() - 1, rowOf (12000.0f));
            check (lit.getBrightness() > 0.6f && dark.getBrightness() < 0.25f,
                   "spectrogram: 440 Hz is bright (" + juce::String (lit.getBrightness(), 2) + "), 12 kHz is dark (" + juce::String (dark.getBrightness(), 2) + ")");
            check ((int) p->apvts.state.getProperty ("fourierOrder") == Fourier::maxOrder, "the FFT size is kept in the session");

            // the size comes back with the session
            juce::MemoryBlock mb;
            p->getStateInformation (mb);
            ed.reset();
            auto q = makeProcessor (2, 48000.0, 512);
            q->setStateInformation (mb.getData(), (int) mb.getSize());
            std::unique_ptr<SynthEditor> ed2 (dynamic_cast<SynthEditor*> (q->createEditor()));
            check (ed2 != nullptr && ed2->getFourierView().getOrder() == Fourier::maxOrder, "a saved session reopens with its FFT size");

            // silence: nothing to find
            run (*q, 2, 48000.0, 512, 0.5, {});
            if (ed2 != nullptr)
            {
                ed2->getFourierView().update();
                check (ed2->getFourierView().getPeakDb() < -90.0f, "silence reads as silence");
            }
        }
    }

    // ------------------------------------------------------------------
    // REYNOLDS: the pitch of a sine, cycle by cycle, in cents away from its note
    std::vector<double> pitchTrack (const std::vector<float>& x, double sr, double nominal, size_t from)
    {
        std::vector<double> cents;
        double last = -1.0;
        for (size_t i = from + 1; i < x.size(); ++i)
            if (x[i - 1] < 0.0f && x[i] >= 0.0f)
            {
                const double t = (double) (i - 1) + x[i - 1] / (x[i - 1] - x[i]);
                if (last >= 0.0) cents.push_back (1200.0 * std::log2 (sr / (t - last) / nominal));
                last = t;
            }
        return cents;
    }

    struct FlowStats { double spread = 0.0, roughness = 0.0, turbulentShare = 0.0; };

    // spread: how far the pitch wanders (cents); roughness: how jagged it is from cycle to cycle;
    // turbulentShare: the share of quarter-seconds in which it moves a lot
    FlowStats flowStats (const std::vector<double>& c, double cyclesPerSecond)
    {
        FlowStats f;
        double mean = 0.0; for (auto v : c) mean += v; mean /= (double) c.size();
        for (auto v : c) f.spread += (v - mean) * (v - mean);
        f.spread = std::sqrt (f.spread / (double) c.size());
        for (size_t i = 1; i < c.size(); ++i) f.roughness += (c[i] - c[i - 1]) * (c[i] - c[i - 1]);
        f.roughness = std::sqrt (f.roughness / (double) (c.size() - 1));
        const size_t w = (size_t) (cyclesPerSecond * 0.25);
        int busy = 0, windows = 0;
        for (size_t a = 0; a + w < c.size(); a += w, ++windows)
        {
            double r = 0.0;
            for (size_t i = a + 1; i < a + w; ++i) r += std::abs (c[i] - c[i - 1]);
            busy += r / (double) w > 0.25 ? 1 : 0;   // a jagged quarter-second (laminar flow moves about 0.07 ct per cycle)
        }
        f.turbulentShare = windows > 0 ? (double) busy / windows : 0.0;
        return f;
    }

    void testReynolds()
    {
        section ("REYNOLDS: laminar, transitional, turbulent pitch");
        check (Reynolds::regimeOf (2299.0f) == Reynolds::Regime::laminar && Reynolds::regimeOf (2300.0f) == Reynolds::Regime::transitional
               && Reynolds::regimeOf (3999.0f) == Reynolds::Regime::transitional && Reynolds::regimeOf (4000.0f) == Reynolds::Regime::turbulent,
               "regimes change at Re 2300 and 4000");
        check (Reynolds::intermittency (2300.0f) < 0.001f && Reynolds::intermittency (4000.0f) > 0.999f
               && Reynolds::intermittency (3000.0f) > 0.2f && Reynolds::intermittency (3000.0f) < 0.8f,
               "intermittency goes from 0 at Re 2300 to 1 at Re 4000");

        // the wind tunnel: smooth smoke in laminar flow, vortices in bursts, a stirred wake when turbulent
        {
            auto wake = [] (float re, std::function<float (int)> burstAt, int& vortexFrames)
            {
                Reynolds::Tunnel t (2.0f);
                double sum = 0.0;
                vortexFrames = 0;
                bool inside = true;
                for (int f = 0; f < 600; ++f)   // 20 s at 30 frames a second
                {
                    t.advance (1.0f / 30.0f, re, burstAt (f), 1.0f);
                    if (f >= 150) sum += t.wakeAgitation();
                    vortexFrames += t.getVortices().empty() ? 0 : 1;
                    for (const auto& q : t.getParticles()) inside = inside && std::abs (q.y) <= 0.5f && q.x >= 0.0f && q.x <= 2.1f;
                }
                return std::make_pair (sum / 450.0, inside);
            };
            int vl = 0, vt = 0, vu = 0;
            const auto lam = wake (1000.0f, [] (int) { return 0.0f; }, vl);
            const auto tra = wake (3100.0f, [] (int f) { return (f / 45) % 2 == 0 ? 1.0f : 0.0f; }, vt);   // bursts on and off
            const auto tur = wake (12000.0f, [] (int) { return 1.0f; }, vu);
            const auto hi  = wake (100000.0f, [] (int) { return 1.0f; }, vu);
            std::cout << "  wind tunnel wake: laminar " << lam.first << ", transitional " << tra.first << ", turbulent " << tur.first
                      << ", Re 100000 " << hi.first << std::endl;
            check (lam.second && tra.second && tur.second && hi.second, "wind tunnel: the smoke stays in the tunnel");
            check (vl == 0, "wind tunnel, laminar: no vortices");
            check (vt > 0 && vu > 0, "wind tunnel: vortices are shed in bursts and in turbulent flow");
            check (lam.first < 0.1, "wind tunnel, laminar: the wake is calm");
            check (tra.first > lam.first * 2.0 && tur.first > tra.first && hi.first > tur.first, "wind tunnel: the wake is stirred more from laminar to transitional to turbulent, and more at higher Re");
        }

        const double sr = 48000.0, seconds = 12.0, f0 = 220.0;
        auto play = [&] (float re, bool on, std::vector<float>* graph = nullptr)
        {
            auto p = makeProcessor (1, sr, 256);
            makeSine (p->apvts);
            setParam (p->apvts, "re_on", on ? 1.0f : 0.0f);
            setParam (p->apvts, "re_number", re);
            setParam (p->apvts, "re_depth", 50.0f);
            std::vector<float> cap;
            const auto st = run (*p, 1, sr, 256, seconds, { { 57, 1.0f, 0.0, 100.0 } }, {}, &cap);
            check (st.finite && st.peak <= 1.0001f, "bounded at Re " + juce::String (re));
            if (graph != nullptr)
            {
                graph->resize (400);
                p->getFlow().readHistory (graph->data(), 400);
            }
            return cap;
        };

        const auto plain = play (50000.0f, false);
        auto p0 = makeProcessor (1, sr, 256); makeSine (p0->apvts);
        std::vector<float> reference;
        run (*p0, 1, sr, 256, seconds, { { 57, 1.0f, 0.0, 100.0 } }, {}, &reference);
        check (plain == reference, "REYNOLDS off: the sound is bit-identical to no section, whatever its knobs say");

        std::vector<float> graph;
        const auto lam = flowStats (pitchTrack (play (1000.0f, true), sr, f0, (size_t) sr), f0);
        const auto tra = flowStats (pitchTrack (play (3100.0f, true), sr, f0, (size_t) sr), f0);
        const auto tur = flowStats (pitchTrack (play (8000.0f, true, &graph), sr, f0, (size_t) sr), f0);
        const auto hot = flowStats (pitchTrack (play (100000.0f, true), sr, f0, (size_t) sr), f0);
        auto show = [] (const char* name, const FlowStats& f)
        {
            std::cout << "  " << juce::String (name).paddedRight (' ', 22) << " spread " << juce::String (f.spread, 1) << " ct, roughness "
                      << juce::String (f.roughness, 2) << " ct per cycle, turbulent " << juce::String (f.turbulentShare * 100.0, 0) << " % of the time" << std::endl;
        };
        show ("laminar (Re 1,000)", lam);
        show ("transitional (Re 3,100)", tra);
        show ("turbulent (Re 8,000)", tur);
        show ("turbulent (Re 100,000)", hot);

        check (lam.spread > 2.0 && lam.spread < 15.0, "laminar: the pitch drifts gently");
        check (lam.turbulentShare < 0.05, "laminar: never turbulent");
        check (lam.roughness < 0.6, "laminar: smooth");
        check (tur.turbulentShare > 0.9, "turbulent: turbulent all the time");
        check (tur.roughness > lam.roughness * 3.0 && tur.spread > lam.spread * 1.5, "turbulent: rougher and wider than laminar");
        check (tra.turbulentShare > 0.15 && tra.turbulentShare < 0.85, "transitional: turbulent only part of the time (bursts)");
        check (hot.spread > tur.spread * 1.15, "higher Re: stronger turbulence");

        // the graph shows the same pitch the sound has
        double gmin = 1e9, gmax = -1e9;
        for (auto v : graph) { gmin = juce::jmin (gmin, (double) v); gmax = juce::jmax (gmax, (double) v); }
        std::cout << "  graph (Re 8,000, last 2 s): " << juce::String (gmin, 1) << " to " << juce::String (gmax, 1) << " ct" << std::endl;
        check (gmax - gmin > 10.0 && gmax <= 50.01 && gmin >= -50.01, "the graph follows the flow, within the depth");
    }

    // ------------------------------------------------------------------
    void testEq()
    {
        section ("Output EQ: 10 bands, and 5-band sessions converted");
        double level[2] {};
        for (int pass = 0; pass < 2; ++pass)
        {
            auto p = makeProcessor (2, 48000.0, 512);
            setParam (p->apvts, "noise_level", 1.0f);   // broadband, so every band has something to cut
            setParam (p->apvts, "flt_cutoff", 20000.0f);
            for (int b = 0; b < VoidEq::numBands; ++b)
                setParam (p->apvts, VoidEq::paramId (b, "gain"), pass == 0 ? 0.0f : -18.0f);
            level[pass] = run (*p, 2, 48000.0, 512, 1.0, chord (1.0)).rms();
        }
        std::cout << "  every band at -18 dB leaves " << level[1] / level[0] * 100.0 << " % of the level" << std::endl;
        check (level[1] < level[0] * 0.2, "all ten bands cut");

        // a session saved with 5 bands (state version 1): band 5 was the high shelf
        SynthProcessor a;
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        auto tree = juce::ValueTree::fromXml (*juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()));
        tree.removeProperty ("stateVersion", nullptr);
        for (int i = tree.getNumChildren(); --i >= 0;)
        {
            const auto pid = tree.getChild (i).getProperty ("id").toString();
            for (int b = 5; b < 10; ++b)
                if (pid.startsWith ("eq" + juce::String (b + 1) + "_")) tree.removeChild (i, nullptr);
        }
        for (auto child : tree)
        {
            const auto pid = child.getProperty ("id").toString();
            if (pid == "eq5_gain") child.setProperty ("value", 6.0f, nullptr);
            if (pid == "eq5_freq") child.setProperty ("value", 12000.0f, nullptr);
            if (pid == "eq2_gain") child.setProperty ("value", -3.0f, nullptr);
        }
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), old);
        SynthProcessor b;
        b.setStateInformation (old.getData(), (int) old.getSize());
        auto value = [&b] (const char* pid) { auto* p = b.apvts.getParameter (pid); return p->convertFrom0to1 (p->getValue()); };
        check (std::abs (value ("eq10_gain") - 6.0f) < 0.01f && std::abs (value ("eq10_freq") - 12000.0f) < 1.0f,
               "old high shelf (band 5) moves to band 10");
        check (std::abs (value ("eq5_gain")) < 0.01f, "new band 5 starts flat");
        check (std::abs (value ("eq2_gain") + 3.0f) < 0.01f, "bands 1-4 keep their settings");
    }

    // ------------------------------------------------------------------
    void testState()
    {
        section ("Save and recall (what FL does with projects and presets)");
        juce::Random rng (6);
        SynthProcessor a;
        for (auto* prm : a.getParameters())
            prm->setValueNotifyingHost (rng.nextFloat());
        Presets::apply (a.apvts, 12);
        a.getParameters()[3]->setValueNotifyingHost (0.123f);

        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        check (mb.getSize() > 0, "state is saved");

        SynthProcessor b;
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        int diffs = 0;
        for (int i = 0; i < a.getParameters().size(); ++i)
            if (! sameSetting (*a.getParameters()[i], *b.getParameters()[i]))
            {
                ++diffs;
                auto* pa = a.getParameters()[i];
                std::cout << "  differs: " << pa->getName (64) << "  saved " << pa->getValue() << "  restored " << b.getParameters()[i]->getValue() << std::endl;
            }
        check (diffs == 0, "every parameter restored (" + juce::String (diffs) + " differ)");
        check ((int) b.apvts.state.getProperty ("presetIndex", -1) == 12, "preset choice restored");
        check ((int) b.apvts.state.getProperty ("stateVersion", 0) == SynthProcessor::stateVersion, "state version saved");

        // an older session that does not know a parameter yet: it loads, and that parameter is at its default
        {
            auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
            check (xml != nullptr, "state is XML");
            if (xml != nullptr)
            {
                auto tree = juce::ValueTree::fromXml (*xml);
                for (int i = tree.getNumChildren(); --i >= 0;)
                    if (tree.getChild (i).getProperty ("id").toString() == "flt_drive")
                        tree.removeChild (i, nullptr);
                tree.removeProperty ("stateVersion", nullptr);
                juce::MemoryBlock old;
                juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), old);
                SynthProcessor c;
                c.getParameters()[0]->setValueNotifyingHost (0.0f);
                setParam (c.apvts, "flt_drive", 0.9f);
                c.setStateInformation (old.getData(), (int) old.getSize());
                auto* drive = c.apvts.getParameter ("flt_drive");
                check (std::abs (drive->getValue() - drive->getDefaultValue()) < 1.0e-6f, "a parameter missing from an old session loads at its default");
            }
        }

        // garbage must not crash
        const char junk[] = "not a valid state";
        b.setStateInformation (junk, (int) sizeof (junk));
        b.setStateInformation (nullptr, 0);
        check (true, "invalid state ignored");
    }

    // ------------------------------------------------------------------
    void testEditor (const juce::File& snapshot)
    {
        section ("Editor");
        auto p = makeProcessor (2, 48000.0, 512);
        // a sample in the sampler, so the waveform view is drawn (decaying tone with a loop set)
        {
            auto f = testDir().getChildFile ("Editor Tone C3.wav");
            juce::AudioBuffer<float> b (2, 48000);
            for (int i = 0; i < b.getNumSamples(); ++i)
                for (int ch = 0; ch < 2; ++ch)
                    b.setSample (ch, i, 0.8f * std::exp (-3.0f * i / 48000.0f) * (float) std::sin (juce::MathConstants<double>::twoPi * 130.81 * i / 48000.0
                                                                                               + 0.3 * std::sin (juce::MathConstants<double>::twoPi * 2.0 * i / 48000.0)));
            juce::WavAudioFormat wav;
            f.deleteFile();
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), 48000.0, 2, 24, {}, 0));
            if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
            w.reset();
            p->loadSamples ({ f.getFullPathName() }, true);
            setParam (p->apvts, "smp_on", 1.0f);
            setChoice (p->apvts, "smp_loop", "Forward");
            setParam (p->apvts, "smp_loop_start", 0.3f);
            setParam (p->apvts, "smp_loop_end", 0.7f);
        }
        for (int round = 0; round < 3; ++round)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            check (ed != nullptr, "editor created");
            check (ed->getWidth() == SynthEditor::editorWidth && ed->getHeight() == SynthEditor::editorHeight, "editor size");
            // nothing may hang outside the window or overlap a neighbour's knob
            juce::Array<juce::Rectangle<int>> sliders;
            for (auto* c : ed->getChildren())
            {
                check (ed->getLocalBounds().contains (c->getBounds()), "child inside the window: " + c->getName() + " " + c->getBounds().toString());
                if (dynamic_cast<juce::Slider*> (c) != nullptr && c->isVisible())
                    sliders.add (c->getBounds());
            }
            int overlaps = 0;
            for (int i = 0; i < sliders.size(); ++i)
                for (int j = i + 1; j < sliders.size(); ++j)
                    overlaps += sliders[i].intersects (sliders[j]) ? 1 : 0;
            check (overlaps == 0, "knobs do not overlap (" + juce::String (overlaps) + ")");

            // presets while the window is open (the editor's attachments must follow)
            Presets::apply (p->apvts, 10 + round * 7);
            setParam (p->apvts, "smp_on", 1.0f);
            setChoice (p->apvts, "smp_loop", "Forward");
            setParam (p->apvts, "smp_loop_start", 0.3f);
            setParam (p->apvts, "smp_loop_end", 0.7f);
            setParam (p->apvts, "dist_on", 1.0f);        // DRIVE with INFERNO, to show it in the snapshot
            setParam (p->apvts, "dist_inferno", 1.0f);
            run (*p, 2, 48000.0, 512, 1.0, chord (0.6));
            for (int i = 0; i < 5; ++i)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
            juce::ComboBox* menu = nullptr;
            for (auto* c : ed->getChildren())
                if (auto* cb = dynamic_cast<juce::ComboBox*> (c)) menu = cb;
            check (menu != nullptr && menu->getText() == Presets::nameOf (10 + round * 7),
                   "preset menu shows the preset loaded while the window is open (" + (menu != nullptr ? menu->getText() : juce::String()) + ")");
            auto img = ed->createComponentSnapshot (ed->getLocalBounds());
            check (img.isValid(), "editor paints");
            if (round == 2 && snapshot != juce::File())
            {
                snapshot.deleteFile();
                juce::FileOutputStream out (snapshot);
                juce::PNGImageFormat().writeImageToStream (img, out);
                std::cout << "  snapshot: " << snapshot.getFullPathName() << std::endl;

                // and the REYNOLDS panel in each flow regime, on page 2 (next to the snapshot: ...-laminar.png and so on)
                if (auto* se = dynamic_cast<SynthEditor*> (ed.get())) se->setPage (2);
                setParam (p->apvts, "re_on", 1.0f);
                setParam (p->apvts, "re_depth", 50.0f);
                for (auto [re, name] : { std::pair<float, const char*> { 1000.0f, "laminar" }, { 3100.0f, "transitional" }, { 12000.0f, "turbulent" } })
                {
                    setParam (p->apvts, "re_number", re);
                    auto* se = dynamic_cast<SynthEditor*> (ed.get());
                    run (*p, 2, 48000.0, 512, 2.6, chord (3.0), [se] (int b, juce::MidiBuffer&) { if (se != nullptr && b % 3 == 0) se->getWindTunnel().step(); });
                    for (int i = 0; i < 4; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
                    auto shot = ed->createComponentSnapshot (ed->getLocalBounds());
                    auto f = snapshot.getSiblingFile (snapshot.getFileNameWithoutExtension() + "-" + name + ".png");
                    f.deleteFile();
                    juce::FileOutputStream o (f);
                    juce::PNGImageFormat().writeImageToStream (shot, o);
                }

                // and the FOURIER panel after a little melody, with the spectrogram filled (...-fourier.png)
                if (auto* se = dynamic_cast<SynthEditor*> (ed.get()))
                {
                    se->setPage (1);
                    Presets::apply (p->apvts, 0);
                    setParam (p->apvts, "re_on", 1.0f);
                    setParam (p->apvts, "re_number", 3100.0f);
                    setParam (p->apvts, "re_depth", 60.0f);
                    std::vector<Note> tune;
                    const int keys[] = { 48, 52, 55, 60, 64, 67, 72, 67, 64, 60, 55, 52 };
                    for (int i = 0; i < 12; ++i) tune.push_back ({ keys[i], 0.8f, 0.6 * i, 0.6 * i + 0.5 });
                    auto& fv = se->getFourierView();
                    run (*p, 2, 48000.0, 400, 7.0, tune, [&fv] (int b, juce::MidiBuffer&) { if (b % 4 == 0) fv.update(); });   // 30 frames a second
                    for (int i = 0; i < 3; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
                    auto shot = ed->createComponentSnapshot (ed->getLocalBounds());
                    auto f = snapshot.getSiblingFile (snapshot.getFileNameWithoutExtension() + "-fourier.png");
                    f.deleteFile();
                    juce::FileOutputStream o (f);
                    juce::PNGImageFormat().writeImageToStream (shot, o);
                }
                setParam (p->apvts, "re_on", 0.0f);

                // and the γ panel (page 2): coming closer and going away (...-blueshift.png, ...-redshift.png)
                if (auto* se = dynamic_cast<SynthEditor*> (ed.get())) se->setPage (2);
                setParam (p->apvts, "lz_on", 1.0f);
                setParam (p->apvts, "lz_beta", 0.6f);
                for (auto [angle, name] : { std::pair<float, const char*> { 35.0f, "blueshift" }, { 150.0f, "redshift" } })
                {
                    setParam (p->apvts, "lz_angle", angle);
                    for (int i = 0; i < 6; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
                    auto shot = ed->createComponentSnapshot (ed->getLocalBounds());
                    auto f = snapshot.getSiblingFile (snapshot.getFileNameWithoutExtension() + "-" + name + ".png");
                    f.deleteFile();
                    juce::FileOutputStream o (f);
                    juce::PNGImageFormat().writeImageToStream (shot, o);
                }
                setParam (p->apvts, "lz_on", 0.0f);

                // and GOD FREQUENCY (page 1): tuned to 432 Hz with the 528 Hz drone (...-god.png)
                if (auto* se = dynamic_cast<SynthEditor*> (ed.get())) se->setPage (1);
                setParam (p->apvts, "god_a4", 432.0f);
                setChoice (p->apvts, "god_tone", "528 Hz");
                setParam (p->apvts, "god_level", 0.6f);
                run (*p, 2, 48000.0, 512, 1.0, chord (2.0));
                for (int i = 0; i < 6; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
                {
                    auto shot = ed->createComponentSnapshot (ed->getLocalBounds());
                    auto f = snapshot.getSiblingFile (snapshot.getFileNameWithoutExtension() + "-god.png");
                    f.deleteFile();
                    juce::FileOutputStream o (f);
                    juce::PNGImageFormat().writeImageToStream (shot, o);
                }
                setParam (p->apvts, "god_a4", 440.0f);
                setParam (p->apvts, "god_level", 0.0f);

                // and page 3, STRING THEORY, with a chord ringing (...-strings.png)
                if (auto* se = dynamic_cast<SynthEditor*> (ed.get())) se->setPage (3);
                setParam (p->apvts, "st_on", 1.0f);
                setParam (p->apvts, "st_dims", 6.0f);
                setParam (p->apvts, "st_radius", 0.7f);
                setParam (p->apvts, "st_coupling", 0.4f);
                setParam (p->apvts, "st_decay", 6.0f);
                run (*p, 2, 48000.0, 512, 0.6, chord (2.0));
                for (int i = 0; i < 6; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
                {
                    auto shot = ed->createComponentSnapshot (ed->getLocalBounds());
                    auto f = snapshot.getSiblingFile (snapshot.getFileNameWithoutExtension() + "-strings.png");
                    f.deleteFile();
                    juce::FileOutputStream o (f);
                    juce::PNGImageFormat().writeImageToStream (shot, o);
                }
                setParam (p->apvts, "st_on", 0.0f);
                if (auto* se = dynamic_cast<SynthEditor*> (ed.get())) se->setPage (1);
            }
        }
    }

    // ------------------------------------------------------------------
    void testPages()
    {
        section ("Two pages");
        auto p = makeProcessor (2, 48000.0, 512);
        juce::MemoryBlock mb;
        {
            std::unique_ptr<SynthEditor> ed (dynamic_cast<SynthEditor*> (p->createEditor()));
            check (ed != nullptr && ed->getPage() == 1, "the window opens on page 1");
            if (ed == nullptr) return;
            auto visibleSliders = [&]
            {
                std::set<juce::String> names;
                juce::Array<juce::Rectangle<int>> boxes;
                for (auto* c : ed->getChildren())
                    if (auto* sl = dynamic_cast<juce::Slider*> (c); sl != nullptr && sl->isVisible())
                    {
                        boxes.add (sl->getBounds());
                        names.insert (sl->getTooltip());
                    }
                int overlaps = 0;
                for (int i = 0; i < boxes.size(); ++i)
                    for (int j = i + 1; j < boxes.size(); ++j)
                        overlaps += boxes[i].intersects (boxes[j]) ? 1 : 0;
                return std::make_pair (boxes.size(), overlaps);
            };
            const auto one = visibleSliders();
            check (! ed->getWindTunnel().isVisible() && ! ed->getBoostView().isVisible() && ed->getFourierView().isVisible()
                   && ed->getCymatics().isVisible(), "page 1: the synth, FOURIER and GOD FREQUENCY; no REYNOLDS, wind tunnel or γ");
            ed->setPage (2);
            const auto two = visibleSliders();
            check (ed->getWindTunnel().isVisible() && ed->getBoostView().isVisible() && ! ed->getFourierView().isVisible()
                   && ! ed->getCymatics().isVisible(), "page 2: REYNOLDS, the wind tunnel and γ only");
            check (two.first == 6 && one.first > 50, "page 2 has the 6 knobs of REYNOLDS and γ (" + juce::String (two.first) + "); page 1 the rest ("
                   + juce::String (one.first) + ")");
            check (one.second == 0 && two.second == 0, "no knobs overlap on either page");
            for (auto* c : ed->getChildren())
                if (c->isVisible())
                    check (ed->getLocalBounds().contains (c->getBounds()), "page 2: inside the window: " + c->getBounds().toString());
            int presets = 0;
            for (auto* c : ed->getChildren()) presets += dynamic_cast<juce::ComboBox*> (c) != nullptr && c->isVisible() ? 1 : 0;
            check (presets == 1, "the preset menu stays on both pages");
            auto img = ed->createComponentSnapshot (ed->getLocalBounds());
            check (img.isValid(), "page 2 paints");
            p->getStateInformation (mb);
        }
        auto q = makeProcessor (2, 48000.0, 512);
        q->setStateInformation (mb.getData(), (int) mb.getSize());
        std::unique_ptr<SynthEditor> ed2 (dynamic_cast<SynthEditor*> (q->createEditor()));
        check (ed2 != nullptr && ed2->getPage() == 2 && ed2->getWindTunnel().isVisible(), "a saved session reopens on its page");
        if (ed2 != nullptr)
        {
            ed2->setPage (3);
            int sliders = 0;
            for (auto* c : ed2->getChildren()) sliders += dynamic_cast<juce::Slider*> (c) != nullptr && c->isVisible() ? 1 : 0;
            check (sliders == 6 && ed2->getStringView().isVisible() && ! ed2->getWindTunnel().isVisible(), "page 3: the 6 STRING THEORY knobs and its graphs");
        }
    }

    // ------------------------------------------------------------------
    void testResize (const juce::File& snapshot)
    {
        section ("Resizable window");
        auto p = makeProcessor (2, 48000.0, 512);
        {
            std::unique_ptr<SynthEditor> ed (dynamic_cast<SynthEditor*> (p->createEditor()));
            check (ed != nullptr && ed->isResizable(), "the window is resizable");
            if (ed == nullptr) return;
            auto* con = ed->getConstrainer();
            check (con != nullptr && std::abs (con->getFixedAspectRatio() - 1600.0 / 860.0) < 1e-6
                   && con->getMinimumWidth() == 800 && con->getMaximumWidth() == 3200, "it keeps its shape, from half to twice the size");
            for (double scale : { 0.5, 0.75, 1.5, 2.0 })
            {
                ed->setSize (juce::roundToInt (1600 * scale), juce::roundToInt (860 * scale));
                int outside = 0;
                for (auto* c : ed->getChildren())
                    if (c->isVisible() && ! ed->getLocalBounds().expanded (1).contains (ed->getLocalArea (c, c->getLocalBounds())))
                        ++outside;
                const auto fv = ed->getLocalArea (&ed->getFourierView(), ed->getFourierView().getLocalBounds());
                check (outside == 0 && std::abs (fv.getWidth() - ed->getFourierView().getWidth() * scale) <= 2.0,
                       "at " + juce::String (scale, 2) + "x everything scales and stays inside (" + juce::String (outside) + " outside)");
                auto img = ed->createComponentSnapshot (ed->getLocalBounds());
                check (img.isValid() && img.getWidth() == ed->getWidth(), "paints at " + juce::String (scale, 2) + "x");
                if (snapshot != juce::File() && (juce::approximatelyEqual (scale, 0.5) || juce::approximatelyEqual (scale, 1.5)))
                {
                    auto f = snapshot.getSiblingFile (snapshot.getFileNameWithoutExtension() + "-x" + juce::String (scale, 1) + ".png");
                    f.deleteFile();
                    juce::FileOutputStream o (f);
                    juce::PNGImageFormat().writeImageToStream (img, o);
                }
            }
            ed->setSize (1200, 645);
        }
        // the size comes back with the session
        juce::MemoryBlock mb;
        p->getStateInformation (mb);
        auto q = makeProcessor (2, 48000.0, 512);
        q->setStateInformation (mb.getData(), (int) mb.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> ed2 (q->createEditor());
        check (ed2 != nullptr && ed2->getWidth() == 1200 && ed2->getHeight() == 645, "a saved session reopens at its window size ("
               + (ed2 != nullptr ? juce::String (ed2->getWidth()) + " x " + juce::String (ed2->getHeight()) : juce::String()) + ")");
    }

    // ------------------------------------------------------------------
    void testHostedVst3 (const juce::File& file)
    {
        section ("Hosted VST3: " + file.getFullPathName());
        juce::VST3PluginFormat format;
        juce::OwnedArray<juce::PluginDescription> types;
        format.findAllTypesForFile (types, file.getFullPathName());
        check (types.size() == 1, "VST3 scan finds exactly one plugin");
        if (types.isEmpty()) return;

        const auto& d = *types[0];
        std::cout << "  name: " << d.name << "  maker: " << d.manufacturerName << "  category: " << d.category
                  << "  version: " << d.version << "  instrument: " << (d.isInstrument ? "yes" : "no")
                  << "  ins/outs: " << d.numInputChannels << "/" << d.numOutputChannels << std::endl;
        check (d.isInstrument, "registered as an instrument");
        check (d.name == "#07654 v2", "plugin name is #07654 v2");
        check (d.manufacturerName == "V/O/I/D", "company name is V/O/I/D");
        check (d.category.containsIgnoreCase ("Synth"), "category contains Synth");
        check (d.numInputChannels == 0, "no audio input");

        juce::String error;
        auto inst = format.createInstanceFromDescription (d, 48000.0, 512, error);
        check (inst != nullptr, "instance created " + error);
        if (inst == nullptr) return;

        std::cout << "  " << inst->getParameters().size() << " parameters visible to the host" << std::endl;
        check (inst->getParameters().size() >= countParameters(), "host sees all parameters");
        check (inst->acceptsMidi(), "accepts MIDI");

        juce::Random rng (8);
        for (double sr : { 44100.0, 48000.0, 96000.0 })
        {
            inst->setRateAndBufferSizeDetails (sr, 512);
            inst->prepareToPlay (sr, 512);
            for (int i = 0; i < countParameters(); ++i)   // the default sound first: it must be heard
                inst->getParameters()[i]->setValueNotifyingHost (inst->getParameters()[i]->getDefaultValue());
            auto st = run (*inst, 2, sr, 512, 1.0, chord (0.6));
            check (st.rms() > 1.0e-3, "hosted synth makes sound at " + juce::String (sr) + " Hz (rms " + juce::String (st.rms()) + ")");
            st = run (*inst, 2, sr, 512, 2.0, chord (1.0), [&] (int blk, juce::MidiBuffer&)
            {
                if (blk % 7 == 0)   // automation through the host (the synth's own parameters; see below)
                    inst->getParameters()[rng.nextInt (countParameters())]->setValueNotifyingHost (rng.nextFloat());
            });
            check (st.finite && st.peak <= 1.0001f, "hosted processing with automation at " + juce::String (sr) + " Hz");
            st = run (*inst, 2, sr, 100, 0.5, chord (0.3));   // smaller blocks than announced (FL does this around loop points)
            check (st.finite, "hosted processing with odd block sizes");
            inst->releaseResources();
        }

        juce::MemoryBlock mb;
        inst->getStateInformation (mb);
        check (mb.getSize() > 0, "hosted state saved");
        auto inst2 = format.createInstanceFromDescription (d, 48000.0, 512, error);
        if (inst2 != nullptr)
        {
            inst2->setStateInformation (mb.getData(), (int) mb.getSize());
            // After the synth's own parameters the host also sees JUCE's "MIDI CC" parameters: VST3 hosts send
            // the mod wheel, pitch bend and sustain pedal through those. They are not settings, so not compared.
            int diffs = 0;
            for (int i = 0; i < juce::jmin (countParameters(), inst2->getParameters().size()); ++i)
                if (! sameSetting (*inst->getParameters()[i], *inst2->getParameters()[i]))
                    if (++diffs <= 8)
                        std::cout << "  differs: " << inst->getParameters()[i]->getName (64) << std::endl;
            check (diffs == 0, "hosted state restored (" + juce::String (diffs) + " differ)");
        }

        // mono output
        juce::AudioProcessor::BusesLayout mono;
        mono.outputBuses.add (juce::AudioChannelSet::mono());
        if (inst->setBusesLayout (mono))
        {
            inst->prepareToPlay (48000.0, 512);
            auto st = run (*inst, 1, 48000.0, 512, 1.0, chord (0.5));
            check (st.finite, "hosted mono processing");
            inst->releaseResources();
        }

        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
            check (ed != nullptr, "hosted editor opens");
            if (ed != nullptr)
            {
                std::cout << "  hosted editor size " << ed->getWidth() << " x " << ed->getHeight() << std::endl;
                juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
            }
        }
        inst.reset();
        inst2.reset();
    }
}

// SYNTH_RENDER=<folder>: plays every preset (a chord, then a phrase at soft and hard velocities) into
// <folder>/<category> - <name>.wav and prints how loud each one is, for listening and balancing levels.
void renderPresets (const juce::File& folder)
{
    section ("Rendering every preset to " + folder.getFullPathName());
    folder.createDirectory();
    const double sr = 48000.0;
    std::vector<Note> phrase = { { 48, 0.7f, 0.0, 2.0 }, { 52, 0.7f, 0.0, 2.0 }, { 55, 0.7f, 0.0, 2.0 }, { 60, 0.7f, 0.0, 2.0 } };
    const int melody[] = { 60, 64, 67, 72, 76, 72, 67, 64 };
    for (int i = 0; i < 8; ++i)
        phrase.push_back ({ melody[i], i % 2 == 0 ? 0.45f : 0.95f, 2.3 + 0.3 * i, 2.3 + 0.3 * i + 0.27 });
    for (int i = 0; i < Presets::numPresets; ++i)
    {
        auto p = makeProcessor (2, sr, 512);
        Presets::apply (p->apvts, i);
        juce::AudioBuffer<float> all (2, (int) (6.0 * sr));
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        double sumSq = 0.0; long long count = 0; float peak = 0.0f;
        for (int pos = 0; pos < all.getNumSamples(); pos += 512)
        {
            const int n = juce::jmin (512, all.getNumSamples() - pos);
            buf.setSize (2, n, false, false, true);
            buf.clear();
            midi.clear();
            for (const auto& nt : phrase)
            {
                const int on = (int) (nt.on * sr), off = (int) (nt.off * sr);
                if (on >= pos && on < pos + n)   midi.addEvent (juce::MidiMessage::noteOn (1, nt.key, nt.velocity), on - pos);
                if (off >= pos && off < pos + n) midi.addEvent (juce::MidiMessage::noteOff (1, nt.key), off - pos);
            }
            p->processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
            {
                all.copyFrom (ch, pos, buf, ch, 0, n);
                for (int k = 0; k < n; ++k)
                {
                    const float v = buf.getSample (ch, k);
                    peak = juce::jmax (peak, std::abs (v));
                    if (pos + k < (int) (2.0 * sr)) { sumSq += (double) v * v; ++count; }   // loudness of the chord
                }
            }
        }
        const double rmsDb = juce::Decibels::gainToDecibels (std::sqrt (sumSq / (double) juce::jmax (1LL, count)), -120.0);
        double loudest = 0.0;   // the loudest 100 ms of the whole take (what the ear compares between presets)
        const int win = (int) (0.1 * sr);
        for (int w0 = 0; w0 + win <= all.getNumSamples(); w0 += win / 2)
        {
            double e = 0.0;
            for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < win; ++k) e += (double) all.getSample (ch, w0 + k) * all.getSample (ch, w0 + k);
            loudest = juce::jmax (loudest, e / (2.0 * win));
        }
        const juce::String name = juce::String (Presets::categoryNames[Presets::categoryOf (i)]) + " - " + Presets::nameOf (i);
        std::cout << "  " << name.paddedRight (' ', 40) << " chord " << juce::String (rmsDb, 1) << " dBFS rms, peak "
                  << juce::String (juce::Decibels::gainToDecibels (peak, -120.0f), 1) << " dBFS, loudest 100 ms "
                  << juce::String (10.0 * std::log10 (juce::jmax (1.0e-12, loudest)), 1) << " dBFS" << std::endl;
        auto f = folder.getChildFile (juce::File::createLegalFileName (name) + ".wav");
        f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0));
        if (w != nullptr) w->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
    }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;

    const bool quick = juce::SystemStats::getEnvironmentVariable ("SYNTH_QUICK", {}).isNotEmpty();

    // SYNTH_LOGO=<file.png>: the emblem at the drawing's own size, to compare it with the drawing
    if (const auto logoTo = juce::SystemStats::getEnvironmentVariable ("SYNTH_LOGO", {}); logoTo.isNotEmpty())
    {
        Logo logo (true);
        logo.setColour (juce::Colour (0xff6e6d6b));   // pencil grey, as on the paper
        logo.setBounds (0, 0, 400, 666);
        juce::Image img (juce::Image::RGB, 400, 666, true);
        juce::Graphics g (img);
        g.fillAll (juce::Colour (0xfff1ecdf));         // the paper
        logo.paintEntireComponent (g, false);
        auto f = juce::File::getCurrentWorkingDirectory().getChildFile (logoTo);
        f.deleteFile();
        juce::FileOutputStream out (f);
        juce::PNGImageFormat().writeImageToStream (img, out);
        return 0;
    }

    if (const auto renderTo = juce::SystemStats::getEnvironmentVariable ("SYNTH_RENDER", {}); renderTo.isNotEmpty())
    {
        renderPresets (juce::File::getCurrentWorkingDirectory().getChildFile (renderTo));
        return 0;
    }

    testParameters();
    if (! quick)
    {
        testPresets();
        testRatesAndBlocks();
        testPitch();
        testVoices();
        testClicks();
        testWorstCase();
        testAutomationFuzz();
        testSilence();
        testSampler();
        testDrive();
        testReynolds();
        testEq();
    }
    testState();
    testFourier();   // quick: always runs
    testLorentz();
    testGod();
    testStrings();
    // paths may be relative to where the program was started
    auto fileArg = [&] (int i) { return argc > i ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[i]) : juce::File(); };
    testEditor (fileArg (2));
    testResize (fileArg (2));
    testPages();
    if (argc > 1)
        testHostedVst3 (fileArg (1));

    std::cout << "\n" << checks << " checks, " << failures << " failed" << std::endl;
    return failures == 0 ? 0 : 1;
}
