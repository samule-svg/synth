#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // Gentle output safety: untouched below 0.8, then rounds off smoothly so the output never passes 1.0
    inline float softClip (float x)
    {
        const float a = std::abs (x);
        if (a <= 0.8f) return x;
        return std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f), x);
    }

    juce::String timeText (float seconds)
    {
        if (seconds < 1.0f) return juce::String (seconds * 1000.0f, seconds < 0.01f ? 1 : 0) + " ms";
        return juce::String (seconds, 2) + " s";
    }

    float timeFromText (const juce::String& t)
    {
        const float v = t.getFloatValue();
        return t.containsIgnoreCase ("ms") ? v / 1000.0f : v;
    }
}

// =====================================================================
//  Parameters
// =====================================================================

juce::AudioProcessorValueTreeState::ParameterLayout SynthProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto id = [] (const juce::String& s) { return juce::ParameterID { s, 1 }; };

    auto pct = []
    {
        return Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; })
                     .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 100.0f; });
    };
    auto signedPct = []
    {
        return Attr().withStringFromValueFunction ([] (float v, int) { const int p = juce::roundToInt (v * 100.0f); return (p > 0 ? "+" : "") + juce::String (p) + " %"; })
                     .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 100.0f; });
    };
    auto unit = [] (const juce::String& u, int decimals)
    {
        return Attr().withStringFromValueFunction ([u, decimals] (float v, int) { return juce::String (v, decimals) + " " + u; })
                     .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); });
    };
    auto time = []
    {
        return Attr().withStringFromValueFunction ([] (float v, int) { return timeText (v); })
                     .withValueFromStringFunction ([] (const juce::String& t) { return timeFromText (t); });
    };
    auto hz = []
    {
        return Attr().withLabel ("Hz")
                     .withStringFromValueFunction ([] (float v, int) { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (v, v < 10.0f ? 2 : 0) + " Hz"; })
                     .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() * (t.containsIgnoreCase ("k") ? 1000.0f : 1.0f); });
    };
    auto timeRange = [] (float lo, float hi, float centre) { R r (lo, hi, 0.0001f); r.setSkewForCentre (centre); return r; };

    juce::AudioProcessorValueTreeState::ParameterLayout l;

    // ---- oscillators
    for (int o = 0; o < 2; ++o)
    {
        const juce::String pre = "osc" + juce::String (o + 1) + "_", nm = "Osc " + juce::String (o + 1) + " ";
        l.add (std::make_unique<juce::AudioParameterBool>   (id (pre + "on"),   nm + "On", true));
        l.add (std::make_unique<juce::AudioParameterChoice> (id (pre + "wave"), nm + "Wave", Choices::waves, 2));   // Saw
        l.add (std::make_unique<juce::AudioParameterInt>    (id (pre + "octave"), nm + "Octave", -3, 3, 0));
        l.add (std::make_unique<juce::AudioParameterInt>    (id (pre + "semi"),   nm + "Semitone", -12, 12, 0));
        l.add (std::make_unique<P> (id (pre + "fine"),  nm + "Fine",  R (-100.0f, 100.0f, 0.1f), o == 0 ? 0.0f : 7.0f, unit ("ct", 1)));
        l.add (std::make_unique<P> (id (pre + "pw"),    nm + "Pulse Width", R (0.05f, 0.95f, 0.001f), 0.5f, pct()));
        l.add (std::make_unique<P> (id (pre + "level"), nm + "Level", R (0.0f, 1.0f, 0.001f), o == 0 ? 0.8f : 0.5f, pct()));
    }

    // ---- unison, sub, noise
    l.add (std::make_unique<juce::AudioParameterInt> (id ("uni_voices"), "Unison Voices", 1, Synth::maxUnison, 1));
    l.add (std::make_unique<P> (id ("uni_detune"), "Unison Detune", R (0.0f, 1.0f, 0.001f), 0.25f, pct()));
    l.add (std::make_unique<P> (id ("uni_spread"), "Unison Spread", R (0.0f, 1.0f, 0.001f), 0.6f, pct()));
    l.add (std::make_unique<P> (id ("sub_level"),   "Sub Level",   R (0.0f, 1.0f, 0.001f), 0.0f, pct()));
    l.add (std::make_unique<P> (id ("noise_level"), "Noise Level", R (0.0f, 1.0f, 0.001f), 0.0f, pct()));

    // ---- filter
    {
        R cut (20.0f, 20000.0f, 0.1f);
        cut.setSkewForCentre (632.0f);   // even spacing on a log scale
        l.add (std::make_unique<juce::AudioParameterChoice> (id ("flt_type"), "Filter Type", Choices::filterTypes, 0));
        l.add (std::make_unique<P> (id ("flt_cutoff"), "Filter Cutoff",    cut, 3000.0f, hz()));
        l.add (std::make_unique<P> (id ("flt_res"),    "Filter Resonance", R (0.0f, 1.0f, 0.001f), 0.15f, pct()));
        l.add (std::make_unique<P> (id ("flt_drive"),  "Filter Drive",     R (0.0f, 1.0f, 0.001f), 0.0f, pct()));
        l.add (std::make_unique<P> (id ("flt_env"),    "Filter Env Amount", R (-1.0f, 1.0f, 0.001f), 0.35f, signedPct()));
        l.add (std::make_unique<P> (id ("flt_key"),    "Filter Key Track", R (0.0f, 1.0f, 0.001f), 0.5f, pct()));
        l.add (std::make_unique<P> (id ("flt_vel"),    "Filter Velocity",  R (0.0f, 1.0f, 0.001f), 0.3f, pct()));
    }

    // ---- envelopes
    l.add (std::make_unique<P> (id ("fenv_attack"),  "Filter Env Attack",  timeRange (0.0005f, 10.0f, 0.3f), 0.005f, time()));
    l.add (std::make_unique<P> (id ("fenv_decay"),   "Filter Env Decay",   timeRange (0.001f, 10.0f, 0.5f), 0.4f, time()));
    l.add (std::make_unique<P> (id ("fenv_sustain"), "Filter Env Sustain", R (0.0f, 1.0f, 0.001f), 0.3f, pct()));
    l.add (std::make_unique<P> (id ("fenv_release"), "Filter Env Release", timeRange (0.002f, 10.0f, 0.5f), 0.4f, time()));

    l.add (std::make_unique<P> (id ("amp_attack"),  "Amp Attack",  timeRange (0.0005f, 10.0f, 0.3f), 0.003f, time()));
    l.add (std::make_unique<P> (id ("amp_decay"),   "Amp Decay",   timeRange (0.001f, 10.0f, 0.5f), 0.3f, time()));
    l.add (std::make_unique<P> (id ("amp_sustain"), "Amp Sustain", R (0.0f, 1.0f, 0.001f), 0.8f, pct()));
    l.add (std::make_unique<P> (id ("amp_release"), "Amp Release", timeRange (0.002f, 10.0f, 0.5f), 0.25f, time()));
    l.add (std::make_unique<P> (id ("amp_vel"),     "Amp Velocity", R (0.0f, 1.0f, 0.001f), 0.5f, pct()));

    // ---- LFO
    {
        R rate (0.02f, 20.0f, 0.001f);
        rate.setSkewForCentre (2.0f);
        l.add (std::make_unique<juce::AudioParameterChoice> (id ("lfo_wave"), "LFO Wave", Choices::lfoWaves, 0));
        l.add (std::make_unique<P> (id ("lfo_rate"),   "LFO Rate",        rate, 5.0f, hz()));
        l.add (std::make_unique<P> (id ("lfo_pitch"),  "LFO to Pitch",    R (0.0f, 1.0f, 0.001f), 0.0f, pct()));
        l.add (std::make_unique<P> (id ("lfo_cutoff"), "LFO to Cutoff",   R (0.0f, 1.0f, 0.001f), 0.0f, pct()));
        l.add (std::make_unique<P> (id ("lfo_amp"),    "LFO to Volume",   R (0.0f, 1.0f, 0.001f), 0.0f, pct()));
        l.add (std::make_unique<P> (id ("lfo_wheel"),  "Mod Wheel Vibrato", R (0.0f, 1.0f, 0.001f), 0.3f, pct()));
    }

    // ---- sampler
    {
        l.add (std::make_unique<juce::AudioParameterBool> (id ("smp_on"), "Sampler On", false));
        l.add (std::make_unique<P> (id ("smp_level"), "Sampler Level", R (0.0f, 1.0f, 0.001f), 0.8f, pct()));
        l.add (std::make_unique<juce::AudioParameterInt> (id ("smp_root"), "Sampler Root", 0, 127, 60,
                   juce::AudioParameterIntAttributes()
                       .withStringFromValueFunction ([] (int v, int) { return noteName (v); })
                       .withValueFromStringFunction ([] (const juce::String& t)
                       {
                           const int n = Sampler::parseNoteName (t.trim());
                           return n >= 0 ? n : t.getIntValue();
                       })));
        l.add (std::make_unique<juce::AudioParameterInt> (id ("smp_tune"), "Sampler Tune", -24, 24, 0,
                   juce::AudioParameterIntAttributes()
                       .withStringFromValueFunction ([] (int v, int) { return (v > 0 ? "+" : "") + juce::String (v) + " st"; })
                       .withValueFromStringFunction ([] (const juce::String& t) { return t.getIntValue(); })));
        l.add (std::make_unique<P> (id ("smp_fine"), "Sampler Fine", R (-100.0f, 100.0f, 0.1f), 0.0f, unit ("ct", 1)));
        l.add (std::make_unique<P> (id ("smp_start"), "Sampler Start", R (0.0f, 1.0f, 0.0001f), 0.0f, pct()));
        l.add (std::make_unique<juce::AudioParameterChoice> (id ("smp_loop"), "Sampler Loop", Choices::loopModes, 0));
        l.add (std::make_unique<P> (id ("smp_loop_start"), "Sampler Loop Start", R (0.0f, 1.0f, 0.0001f), 0.0f, pct()));
        l.add (std::make_unique<P> (id ("smp_loop_end"),   "Sampler Loop End",   R (0.0f, 1.0f, 0.0001f), 1.0f, pct()));
        l.add (std::make_unique<P> (id ("smp_xfade"), "Sampler Loop Crossfade", R (0.0f, 0.5f, 0.001f), 0.05f, pct()));
        l.add (std::make_unique<juce::AudioParameterBool> (id ("smp_keytrack"), "Sampler Key Track", true));
    }

    // ---- DRIVE: distortion on the whole synth
    {
        R tone (200.0f, 20000.0f, 1.0f);
        tone.setSkewForCentre (2000.0f);
        l.add (std::make_unique<juce::AudioParameterBool>   (id ("dist_on"),   "Drive On", false));
        l.add (std::make_unique<juce::AudioParameterChoice> (id ("dist_type"), "Drive Type", Choices::driveTypes, 0));
        l.add (std::make_unique<P> (id ("dist_drive"),  "Drive Amount",     R (0.0f, 1.0f, 0.001f), 0.4f, pct()));
        l.add (std::make_unique<P> (id ("dist_aggro"),  "Drive Aggression", R (0.0f, 1.0f, 0.001f), 0.2f, pct()));
        l.add (std::make_unique<P> (id ("dist_grit"),   "Drive Grit",       R (0.0f, 1.0f, 0.001f), 0.0f, pct()));
        l.add (std::make_unique<P> (id ("dist_tone"),   "Drive Tone",       tone, 20000.0f, hz()));
        l.add (std::make_unique<P> (id ("dist_mix"),    "Drive Mix",        R (0.0f, 1.0f, 0.001f), 1.0f, pct()));
        l.add (std::make_unique<P> (id ("dist_output"), "Drive Output",     R (-24.0f, 12.0f, 0.1f), 0.0f, unit ("dB", 1)));
        l.add (std::make_unique<juce::AudioParameterBool> (id ("dist_inferno"), "Drive Inferno", false));
    }

    // ---- REYNOLDS: how chaotic the pitch is (laminar, transitional, turbulent)
    {
        R re (Reynolds::minRe, Reynolds::maxRe, 1.0f);
        re.setSkewForCentre (3162.0f);   // even on a log scale: 100 .. 100 000 with 3162 in the middle
        R speed (0.1f, 10.0f, 0.001f);
        speed.setSkewForCentre (1.0f);
        l.add (std::make_unique<juce::AudioParameterBool> (id ("re_on"), "Reynolds On", false));
        l.add (std::make_unique<P> (id ("re_number"), "Reynolds Number", re, 1500.0f,
                   Attr().withStringFromValueFunction ([] (float v, int)
                         {
                             const int n = juce::roundToInt (v);
                             return n >= 1000 ? juce::String (n / 1000) + "," + juce::String (n % 1000).paddedLeft ('0', 3) : juce::String (n);
                         })
                         .withValueFromStringFunction ([] (const juce::String& t) { return t.removeCharacters (", ").getFloatValue(); })));
        l.add (std::make_unique<P> (id ("re_depth"), "Reynolds Depth", R (0.0f, 200.0f, 0.1f), 30.0f, unit ("ct", 0)));
        l.add (std::make_unique<P> (id ("re_speed"), "Reynolds Speed", speed, 1.0f,
                   Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + "x"; })
                         .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); })));
    }

    // ---- γ: a Lorentz boost (the relativistic Doppler effect)
    {
        l.add (std::make_unique<juce::AudioParameterBool> (id ("lz_on"), "Lorentz On", false));
        l.add (std::make_unique<P> (id ("lz_beta"), "Lorentz Speed (v/c)", R (0.0f, Lorentz::maxBeta, 0.001f), 0.5f,
                   Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 3) + " c"; })
                         .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); })));
        l.add (std::make_unique<P> (id ("lz_angle"), "Lorentz Angle", R (0.0f, 180.0f, 0.1f), 0.0f,
                   Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + juce::String::fromUTF8 ("\xc2\xb0"); })
                         .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); })));
        l.add (std::make_unique<P> (id ("lz_time"), "Lorentz Time", R (0.0f, 100.0f, 0.1f), 100.0f, unit ("%", 0)));
    }

    // ---- GOD FREQUENCY: the tuning (A4 = 440 or 432 Hz) and a sacred-frequency drone
    {
        l.add (std::make_unique<P> (id ("god_a4"), "Tuning A4", R (God::minA4, God::maxA4, 0.1f), God::standardA4, unit ("Hz", 1)));
        juce::StringArray tones;
        for (auto* t : God::toneChoices) tones.add (juce::String (t) + " Hz");
        l.add (std::make_unique<juce::AudioParameterChoice> (id ("god_tone"), "God Tone", tones, 0));
        l.add (std::make_unique<P> (id ("god_level"), "God Tone Level", R (0.0f, 1.0f, 0.001f), 0.0f, pct()));
    }

    // ---- STRING THEORY: a closed string on curled-up dimensions, plucked by every note
    {
        R radius (Strings::minRadius, Strings::maxRadius, 0.001f);
        radius.setSkewForCentre (1.0f);   // even on a log scale: 0.25 .. 4, with the self-dual radius 1 in the middle
        R decay (0.1f, 10.0f, 0.001f);
        decay.setSkewForCentre (2.0f);
        l.add (std::make_unique<juce::AudioParameterBool> (id ("st_on"), "String On", false));
        l.add (std::make_unique<P> (id ("st_radius"), "String Radius", radius, 1.0f,
                   Attr().withStringFromValueFunction ([] (float v, int) { return "R " + juce::String (v, 3); })
                         .withValueFromStringFunction ([] (const juce::String& t) { return t.removeCharacters ("Rr ").getFloatValue(); })));
        l.add (std::make_unique<juce::AudioParameterInt> (id ("st_dims"), "String Dimensions", 1, Strings::maxDims, 1,
                   juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return juce::String (v) + "D"; })
                                                       .withValueFromStringFunction ([] (const juce::String& t) { return t.getIntValue(); })));
        l.add (std::make_unique<P> (id ("st_tension"), "String Tension", R (0.0f, 1.0f, 0.001f), 0.5f, pct()));
        l.add (std::make_unique<P> (id ("st_coupling"), "String Coupling", R (0.0f, 1.0f, 0.001f), 0.2f,
                   Attr().withStringFromValueFunction ([] (float v, int) { return "g " + juce::String (v, 2); })
                         .withValueFromStringFunction ([] (const juce::String& t) { return t.removeCharacters ("g ").getFloatValue(); })));
        l.add (std::make_unique<P> (id ("st_decay"), "String Decay", decay, 2.0f, unit ("s", 2)));
        l.add (std::make_unique<P> (id ("st_mix"), "String Mix", R (0.0f, 1.0f, 0.001f), 0.5f, pct()));
    }

    // ---- voicing
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("voice_mode"), "Voice Mode", Choices::voiceModes, 0));
    l.add (std::make_unique<juce::AudioParameterInt> (id ("voice_count"), "Polyphony", 1, Synth::maxPolyphony, Synth::maxPolyphony));
    l.add (std::make_unique<P> (id ("glide"), "Glide", timeRange (0.0f, 2.0f, 0.2f), 0.0f, time()));
    l.add (std::make_unique<juce::AudioParameterInt> (id ("bend_range"), "Pitch Bend Range", 0, 24, 2));
    l.add (std::make_unique<P> (id ("master_volume"), "Master Volume", R (-48.0f, 6.0f, 0.1f), -6.0f, unit ("dB", 1)));

    // ---- output EQ: on/off and five bands (frequency, gain, Q); all bands start flat
    l.add (std::make_unique<juce::AudioParameterBool> (id ("eq_on"), "EQ On", true));
    for (int b = 0; b < VoidEq::numBands; ++b)
    {
        const juce::String name = "EQ " + juce::String (b + 1) + " ";
        auto freqRange = R (VoidEq::minFreq, VoidEq::maxFreq, 0.1f);
        freqRange.setSkewForCentre (632.0f);
        l.add (std::make_unique<P> (id (VoidEq::paramId (b, "freq")), name + "Freq", freqRange, VoidEq::defaultFreq[b], hz()));
        l.add (std::make_unique<P> (id (VoidEq::paramId (b, "gain")), name + "Gain",
                                    R (-VoidEq::maxGainDb, VoidEq::maxGainDb, 0.01f), 0.0f,
                                    Attr().withLabel ("dB")
                                          .withStringFromValueFunction ([] (float v, int) { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; })
                                          .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); })));
        auto qRange = R (VoidEq::minQ, VoidEq::maxQ, 0.001f);
        qRange.setSkewForCentre (1.0f);
        l.add (std::make_unique<P> (id (VoidEq::paramId (b, "q")), name + "Q", qRange, VoidEq::defaultQ[b],
                                    Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2); })
                                          .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); })));
    }
    return l;
}

SynthProcessor::SynthProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto get = [this] (const juce::String& pid)
    {
        auto* p = apvts.getRawParameterValue (pid);
        jassert (p != nullptr);   // a typo here would crash on the audio thread later; catch it at once
        return p;
    };

    for (int o = 0; o < 2; ++o)
    {
        const juce::String pre = "osc" + juce::String (o + 1) + "_";
        osc[o] = { get (pre + "on"), get (pre + "wave"), get (pre + "octave"), get (pre + "semi"),
                   get (pre + "fine"), get (pre + "pw"), get (pre + "level") };
    }
    uniVoices = get ("uni_voices");   uniDetune = get ("uni_detune");   uniSpread = get ("uni_spread");
    subLevel = get ("sub_level");     noiseLevel = get ("noise_level");
    fltType = get ("flt_type");       fltCutoff = get ("flt_cutoff");   fltRes = get ("flt_res");
    fltDrive = get ("flt_drive");     fltEnv = get ("flt_env");         fltKey = get ("flt_key");    fltVel = get ("flt_vel");
    fenvA = get ("fenv_attack");      fenvD = get ("fenv_decay");       fenvS = get ("fenv_sustain"); fenvR = get ("fenv_release");
    ampA = get ("amp_attack");        ampD = get ("amp_decay");         ampS = get ("amp_sustain");   ampR = get ("amp_release");
    ampVel = get ("amp_vel");
    lfoWave = get ("lfo_wave");       lfoRate = get ("lfo_rate");       lfoPitch = get ("lfo_pitch");
    lfoCutoff = get ("lfo_cutoff");   lfoAmp = get ("lfo_amp");         lfoWheel = get ("lfo_wheel");
    voiceMode = get ("voice_mode");   voiceCount = get ("voice_count"); glide = get ("glide");
    bendRange = get ("bend_range");   masterVol = get ("master_volume");

    smpOn = get ("smp_on");           smpLevel = get ("smp_level");     smpRoot = get ("smp_root");
    smpTune = get ("smp_tune");       smpFine = get ("smp_fine");       smpStart = get ("smp_start");
    smpLoop = get ("smp_loop");       smpLoopStart = get ("smp_loop_start"); smpLoopEnd = get ("smp_loop_end");
    smpXfade = get ("smp_xfade");     smpKeytrack = get ("smp_keytrack");

    distOn = get ("dist_on");         distType = get ("dist_type");     distDrive = get ("dist_drive");
    distAggro = get ("dist_aggro");   distGrit = get ("dist_grit");     distTone = get ("dist_tone");
    distMix = get ("dist_mix");       distOutput = get ("dist_output"); distInferno = get ("dist_inferno");

    reOn = get ("re_on");             reNumber = get ("re_number");     reDepth = get ("re_depth");
    reSpeed = get ("re_speed");
    lzOn = get ("lz_on");             lzBeta = get ("lz_beta");         lzAngle = get ("lz_angle");
    lzTime = get ("lz_time");
    stOn = get ("st_on");             stRadius = get ("st_radius");     stDims = get ("st_dims");
    stTension = get ("st_tension");   stCoupling = get ("st_coupling"); stDecay = get ("st_decay");
    stMix = get ("st_mix");
    godA4 = get ("god_a4");           godTone = get ("god_tone");       godLevel = get ("god_level");

    startTimerHz (2);

    eqOnPtr = get ("eq_on");
    for (int b = 0; b < VoidEq::numBands; ++b)
    {
        eqFreqPtr[(size_t) b] = get (VoidEq::paramId (b, "freq"));
        eqGainPtr[(size_t) b] = get (VoidEq::paramId (b, "gain"));
        eqQPtr[(size_t) b]    = get (VoidEq::paramId (b, "q"));
    }
}

SynthProcessor::~SynthProcessor()
{
    stopTimer();
    loader.removeAllJobs (true, 10000);
}

bool SynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    return layouts.inputBuses.isEmpty() || layouts.getMainInputChannelSet().isDisabled();   // an instrument: no audio in
}

void SynthProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    tick.sampleRate = sampleRate;
    for (auto& v : voices)
        v.prepare (sampleRate);

    // scratch buffers are sized once here; processBlock works in chunks of this size,
    // so a host block bigger than announced never allocates memory on the audio thread
    outL.assign ((size_t) juce::jmax (samplesPerBlock, 2048), 0.0f);
    fourierScratch.assign (outL.size(), 0.0f);
    outR.assign ((size_t) juce::jmax (samplesPerBlock, 2048), 0.0f);
    masterGain.assign (outL.size(), 0.0f);
    drive.prepare (sampleRate, (int) outL.size());
    flow.prepare (sampleRate);
    boost.prepare (sampleRate);
    drone.prepare (sampleRate);
    strings.prepare (sampleRate);

    heldCount = 0;
    monoSlot = -1;
    sustainDown = false;
    bendTarget = bendNow = 0.0f;
    lastPitch = -1.0f;
    lastMode = (Synth::VoiceMode) juce::roundToInt (voiceMode->load());
    for (auto* s : { &sOscLevel[0], &sOscLevel[1], &sOscPw[0], &sOscPw[1], &sOscFine[0], &sOscFine[1], &sDetune, &sSpread,
                     &sSub, &sNoise, &sLogCutoff, &sRes, &sDrive, &sEnvAmt, &sLfoPitch, &sLfoCutoff, &sLfoAmp, &sMaster, &sSmpLevel })
        s->primed = false;
    masterNow = masterPrev = juce::Decibels::decibelsToGain (masterVol->load(), -48.0f);
    lfoPhase = 0.0f;

    eq.prepare (sampleRate);
}

// =====================================================================
//  Notes
// =====================================================================

int SynthProcessor::getNumActiveVoices() const
{
    int n = 0;
    for (const auto& v : voices)
        n += v.isActive() ? 1 : 0;
    return n;
}

int SynthProcessor::findFreeSlot()
{
    for (int i = 0; i < Synth::numVoiceSlots; ++i)
        if (! voices[(size_t) i].isActive())
            return i;

    // every slot busy (many stolen voices still fading): take the quietest fading one, else the oldest
    int best = 0;
    float bestLevel = 1.0e9f;
    for (int i = 0; i < Synth::numVoiceSlots; ++i)
        if (voices[(size_t) i].killing && voices[(size_t) i].level() < bestLevel) { bestLevel = voices[(size_t) i].level(); best = i; }
    if (bestLevel > 1.0e8f)
        for (int i = 0; i < Synth::numVoiceSlots; ++i)
            if (voices[(size_t) i].age < voices[(size_t) best].age) best = i;
    voices[(size_t) best].hardReset();
    return best;
}

void SynthProcessor::noteOn (int note, float velocity)
{
    const bool glideOn = glide->load() > 0.0005f;
    const float from = (glideOn && lastPitch >= 0.0f) ? lastPitch : (float) note;
    seedCounter = seedCounter * 1664525u + 1013904223u;

    if (playingSet != nullptr)   // which sample this note plays (the editor shows it)
        if (const auto* z = playingSet->find (note, juce::jlimit (0, 127, juce::roundToInt (velocity * 127.0f))))
            lastZone = (int) (z - playingSet->zones.data());

    if (lastMode == Synth::VoiceMode::poly)
    {
        // the same key again while it still sounds: restart that voice (no doubled, phasey notes)
        for (auto& v : voices)
            if (v.isPlaying() && v.note == note)
            {
                v.start (note, velocity, true, from, ++ageCounter, seedCounter, playingSet);
                lastPitch = (float) note;
                return;
            }

        // polyphony reached: steal a released voice (the quietest) if there is one, else the oldest held one
        const int limit = juce::jlimit (1, Synth::maxPolyphony, juce::roundToInt (voiceCount->load()));
        int playing = 0;
        Synth::Voice* victim = nullptr;
        for (auto& v : voices)
        {
            if (! v.isPlaying()) continue;
            ++playing;
            const bool released = ! v.held && ! v.sustained;
            if (victim == nullptr) { victim = &v; continue; }
            const bool victimReleased = ! victim->held && ! victim->sustained;
            if (released != victimReleased) { if (released) victim = &v; }
            else if (released ? v.level() < victim->level() : v.age < victim->age) victim = &v;
        }
        if (playing >= limit && victim != nullptr)
            victim->kill();   // fades out over 4 ms instead of cutting

        voices[(size_t) findFreeSlot()].start (note, velocity, true, from, ++ageCounter, seedCounter, playingSet);
        lastPitch = (float) note;
        return;
    }

    // ---- mono / legato: the newest key sounds; the held keys are remembered
    const bool otherKeyHeld = heldCount > 0;
    for (int i = 0; i < heldCount; ++i)
        if (heldStack[(size_t) i] == note)
        {
            std::copy (heldStack.begin() + i + 1, heldStack.begin() + heldCount, heldStack.begin() + i);
            --heldCount;
            break;
        }
    if (heldCount < (int) heldStack.size())
        heldStack[(size_t) heldCount++] = note;

    Synth::Voice* v = monoSlot >= 0 ? &voices[(size_t) monoSlot] : nullptr;
    if (v != nullptr && v->isPlaying())
    {
        if (lastMode == Synth::VoiceMode::legato && otherKeyHeld)
            v->glideTo (note, glideOn);                                         // tied: no new attack
        else
            v->start (note, velocity, true, glideOn ? v->getPitch() : (float) note, ++ageCounter, seedCounter, playingSet);
    }
    else
    {
        monoSlot = findFreeSlot();
        const float start = (lastMode == Synth::VoiceMode::mono) ? from : (float) note;   // legato glides only between tied notes
        voices[(size_t) monoSlot].start (note, velocity, true, start, ++ageCounter, seedCounter, playingSet);
    }
    lastPitch = (float) note;
}

void SynthProcessor::noteOff (int note)
{
    if (lastMode == Synth::VoiceMode::poly)
    {
        for (auto& v : voices)
            if (v.isPlaying() && v.note == note && v.held)
            {
                if (sustainDown) { v.held = false; v.sustained = true; }
                else v.release();
            }
        return;
    }

    for (int i = 0; i < heldCount; ++i)
        if (heldStack[(size_t) i] == note)
        {
            std::copy (heldStack.begin() + i + 1, heldStack.begin() + heldCount, heldStack.begin() + i);
            --heldCount;
            break;
        }

    if (monoSlot < 0) return;
    auto& v = voices[(size_t) monoSlot];
    if (! v.isPlaying() || v.note != note) return;   // a key that was not sounding

    if (heldCount > 0)
    {
        const int back = heldStack[(size_t) heldCount - 1];   // fall back to the key still held
        v.glideTo (back, glide->load() > 0.0005f);
        lastPitch = (float) back;
    }
    else if (sustainDown) { v.held = false; v.sustained = true; }
    else v.release();
}

void SynthProcessor::setSustain (bool down)
{
    sustainDown = down;
    if (! down)
        for (auto& v : voices)
            if (v.isPlaying() && v.sustained && ! v.held)
                v.release();
}

void SynthProcessor::allNotesOff (bool hard)
{
    heldCount = 0;
    sustainDown = false;
    for (auto& v : voices)
        hard ? v.kill() : v.release();
}

void SynthProcessor::handleMidi (const juce::MidiMessage& m)
{
    // STRING THEORY plucks its own string for every note (alongside the voices)
    if (m.isNoteOn())                 strings.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())           strings.noteOff (m.getNoteNumber(), sustainDown);
    else if (m.isAllSoundOff() || m.isAllNotesOff()) strings.allOff (m.isAllSoundOff());
    else if (m.isSustainPedalOff() || m.isResetAllControllers()) strings.pedalUp();

    if (m.isNoteOn())                 noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())           noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())        bendTarget = juce::jlimit (-1.0f, 1.0f, (float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isAllSoundOff())       allNotesOff (true);
    else if (m.isAllNotesOff())       allNotesOff (false);
    else if (m.isResetAllControllers()) { bendTarget = 0.0f; wheel = 0.0f; setSustain (false); }
    else if (m.isSustainPedalOn())    setSustain (true);
    else if (m.isSustainPedalOff())   setSustain (false);
    else if (m.isController() && m.getControllerNumber() == 1)
        wheel = (float) m.getControllerValue() / 127.0f;
}

// =====================================================================
//  Audio
// =====================================================================

void SynthProcessor::updateTick (int n)
{
    const float k = 1.0f - std::exp (-(float) n / (0.02f * (float) sr));   // knobs glide over ~20 ms
    auto& t = tick;

    // γ: the Lorentz boost. Every frequency is multiplied by the Doppler factor D; with TIME, the source's clock
    // (envelopes, LFO, glide, the REYNOLDS flow) is heard at that rate too
    const float logD = boost.advance (n, lzOn->load() > 0.5f, lzBeta->load(), lzAngle->load());
    const float clock = std::exp (logD * lzTime->load() * 0.01f);   // 1 = normal time

    for (int o = 0; o < 2; ++o)
    {
        auto& os = t.osc[o];
        const auto& q = osc[o];
        os.on    = q.on->load() > 0.5f;
        os.wave  = (Synth::Wave) juce::jlimit (0, 3, juce::roundToInt (q.wave->load()));
        os.pitch = (float) juce::roundToInt (q.octave->load()) * 12.0f + (float) juce::roundToInt (q.semi->load())
                 + sOscFine[o].step (q.fine->load(), k) * 0.01f;
        os.pw    = sOscPw[o].step (q.pw->load(), k);
        os.level = sOscLevel[o].step (q.level->load(), k);
    }
    t.unison     = juce::jlimit (1, Synth::maxUnison, juce::roundToInt (uniVoices->load()));
    t.detune     = sDetune.step (uniDetune->load(), k) * 0.5f;   // up to +-50 cents on the outer voices
    t.spread     = sSpread.step (uniSpread->load(), k);
    t.subLevel   = sSub.step (subLevel->load(), k);
    t.noiseLevel = sNoise.step (noiseLevel->load(), k) * 0.5f;

    t.filterType  = (Synth::FilterType) juce::jlimit (0, 3, juce::roundToInt (fltType->load()));
    t.cutoff      = std::exp2 (sLogCutoff.step (std::log2 (juce::jlimit (20.0f, 20000.0f, fltCutoff->load())), k));
    t.q           = 0.707f * std::pow (25.0f, sRes.step (fltRes->load(), k));   // 0.7 .. 17.7
    t.drive       = sDrive.step (fltDrive->load(), k);
    t.envAmount   = sEnvAmt.step (fltEnv->load(), k);
    t.keyTrack    = fltKey->load();
    t.velToCutoff = fltVel->load();
    t.filterEnv   = Synth::EnvCoeffs::make (fenvA->load() / clock, fenvD->load() / clock, fenvS->load(), fenvR->load() / clock, sr);
    t.ampEnv      = Synth::EnvCoeffs::make (ampA->load() / clock, ampD->load() / clock, ampS->load(), ampR->load() / clock, sr);
    t.ampVelocity = ampVel->load();

    // ---- LFO
    lfoPhase += lfoRate->load() * clock * (float) n / (float) sr;
    if (lfoPhase >= 1.0f)
    {
        lfoPhase -= std::floor (lfoPhase);
        lfoHold = lfoRandom.nextFloat() * 2.0f - 1.0f;   // sample & hold: a new random step every cycle
    }
    float lfo = 0.0f;
    switch ((Synth::LfoWave) juce::jlimit (0, 4, juce::roundToInt (lfoWave->load())))
    {
        case Synth::LfoWave::sine:       lfo = std::sin (juce::MathConstants<float>::twoPi * lfoPhase); break;
        case Synth::LfoWave::triangle:   lfo = 1.0f - 4.0f * std::abs (lfoPhase - 0.5f); break;
        case Synth::LfoWave::saw:        lfo = 2.0f * lfoPhase - 1.0f; break;
        case Synth::LfoWave::square:     lfo = lfoPhase < 0.5f ? 1.0f : -1.0f; break;
        case Synth::LfoWave::sampleHold: lfo = lfoHold; break;
    }

    const float bendK = 1.0f - std::exp (-(float) n / (0.005f * (float) sr));
    bendNow += (bendTarget - bendNow) * bendK;
    const float lp = sLfoPitch.step (lfoPitch->load(), k);
    const float vibrato = 12.0f * lp * lp + wheel * lfoWheel->load();   // knob: up to 12 semitones; wheel: up to 1
    t.pitchMod     = bendNow * (float) juce::roundToInt (bendRange->load()) + lfo * vibrato;
    t.cutoffModOct = lfo * sLfoCutoff.step (lfoCutoff->load(), k) * 4.0f;
    t.ampMod       = 1.0f - sLfoAmp.step (lfoAmp->load(), k) * 0.5f * (1.0f - lfo);

    auto& sm = t.smp;
    sm.on        = smpOn->load() > 0.5f;
    sm.level     = sSmpLevel.step (smpLevel->load(), k);
    sm.tune      = (float) juce::roundToInt (smpTune->load()) + smpFine->load() * 0.01f;
    sm.defaultRoot = juce::jlimit (0, 127, juce::roundToInt (smpRoot->load()));
    sm.keyTrack  = smpKeytrack->load() > 0.5f;
    sm.start     = smpStart->load();
    sm.loop      = (Synth::LoopMode) juce::jlimit (0, 2, juce::roundToInt (smpLoop->load()));
    sm.loopStart = juce::jmin (smpLoopStart->load(), smpLoopEnd->load());   // the ends may be dragged past each other
    sm.loopEnd   = juce::jmax (smpLoopStart->load(), smpLoopEnd->load());
    sm.crossfade = smpXfade->load();

    // REYNOLDS: the flow always moves (the editor shows it); it bends the pitch only when the section is on
    const float flowSemis = flow.advance (n, reNumber->load(), reDepth->load(), reSpeed->load() * clock);
    if (reOn->load() > 0.5f)
        t.pitchMod += flowSemis;

    // GOD FREQUENCY: the whole instrument tuned to its A4 (440 Hz = no change at all)
    t.pitchMod += sTuning.step (God::semitonesFor (godA4->load()), k);

    // γ: the whole sound the source makes is shifted by D, its filter too (the timbre keeps its shape)
    t.pitchMod     += logD * 12.0f * 1.44269504f;   // ln -> semitones
    t.cutoffModOct += logD * 1.44269504f;          // ln -> octaves

    const float g = glide->load() / clock;
    t.glideK = g <= 0.0005f ? 1.0f : 1.0f - std::exp (-(float) n / (g / 4.6f * (float) sr));

    masterPrev = masterNow;
    masterNow = juce::Decibels::decibelsToGain (sMaster.step (masterVol->load(), k), -48.0f);
}

void SynthProcessor::render (float* left, float* right, int n)
{
    for (int pos = 0; pos < n; pos += Synth::controlInterval)
    {
        const int len = juce::jmin (Synth::controlInterval, n - pos);
        updateTick (len);
        for (auto& v : voices)
            v.render (left + pos, right + pos, len, tick);

        // GOD FREQUENCY: the drone, while anything is sounding
        bool playing = false;
        for (const auto& v : voices) playing = playing || v.isActive();
        drone.process (left + pos, right + pos, len, God::toneHz[juce::jlimit (0, God::numTones - 1, juce::roundToInt (godTone->load()))],
                       godLevel->load(), playing);

        // STRING THEORY: the plucked strings, following the instrument's pitch (bend, vibrato, tuning, REYNOLDS, γ)
        Strings::Settings st;
        st.on = stOn->load() > 0.5f;
        st.radius = stRadius->load();
        st.dims = juce::roundToInt (stDims->load());
        st.tension = stTension->load();
        st.coupling = stCoupling->load();
        st.decay = stDecay->load();
        st.mix = stMix->load();
        strings.process (left + pos, right + pos, len, st, tick.pitchMod);

        // master volume ramps across the tick, so it never steps (applied after the DRIVE section)
        const float step = (masterNow - masterPrev) / (float) len;
        for (int i = 0; i < len; ++i)
            masterGain[(size_t) (pos + i)] = masterPrev + step * (float) (i + 1);
    }
}

void SynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = buffer.getNumChannels();
    const int n = buffer.getNumSamples();
    buffer.clear();

    if (numCh == 0 || n == 0 || outL.empty())   // nothing to do (or not prepared yet)
        return;

    // newly loaded samples: take them if the loader is not holding the lock this very moment (never wait)
    {
        const juce::SpinLock::ScopedTryLockType lock (setLock);
        if (lock.isLocked() && playingSet != currentSet)
            playingSet = currentSet;   // the old set lives on in the graveyard: this never frees memory here
    }

    // switching Poly / Mono / Legato: let everything fade out and start fresh
    const auto mode = (Synth::VoiceMode) juce::jlimit (0, 2, juce::roundToInt (voiceMode->load()));
    if (mode != lastMode)
    {
        allNotesOff (true);
        monoSlot = -1;
        lastMode = mode;
    }

    // Polyphony turned down while notes sound: fade out the oldest ones
    if (mode == Synth::VoiceMode::poly)
    {
        const int limit = juce::jlimit (1, Synth::maxPolyphony, juce::roundToInt (voiceCount->load()));
        for (;;)
        {
            int playing = 0;
            Synth::Voice* oldest = nullptr;
            for (auto& v : voices)
                if (v.isPlaying()) { ++playing; if (oldest == nullptr || v.age < oldest->age) oldest = &v; }
            if (playing <= limit || oldest == nullptr) break;
            oldest->kill();
        }
    }

    auto& ds = driveSettings;
    ds.on         = distOn->load() > 0.5f;
    ds.type       = (Drive::Type) juce::jlimit (0, 3, juce::roundToInt (distType->load()));
    ds.drive      = distDrive->load();
    ds.aggression = distAggro->load();
    ds.grit       = distGrit->load();
    ds.tone       = distTone->load();
    ds.mix        = distMix->load();
    ds.outputDb   = distOutput->load();
    ds.inferno    = distInferno->load() > 0.5f;

    std::array<VoidEq::BandSettings, VoidEq::numBands> eqSettings;
    for (size_t b = 0; b < (size_t) VoidEq::numBands; ++b)
        eqSettings[b] = { eqFreqPtr[b]->load(), eqGainPtr[b]->load(), eqQPtr[b]->load() };
    eq.setTargets (eqOnPtr->load() > 0.5f, eqSettings);

    auto* left  = buffer.getWritePointer (0);
    auto* right = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    const int maxChunk = (int) outL.size();

    // renders samples [from, to) of this block, in chunks that fit the scratch buffers
    auto renderSpan = [&] (int from, int to)
    {
        while (from < to)
        {
            const int len = juce::jmin (maxChunk, to - from);
            std::fill (outL.begin(), outL.begin() + len, 0.0f);
            std::fill (outR.begin(), outR.begin() + len, 0.0f);
            render (outL.data(), outR.data(), len);
            drive.process (outL.data(), outR.data(), len, driveSettings);
            for (int i = 0; i < len; ++i)
            {
                outL[(size_t) i] *= masterGain[(size_t) i];
                outR[(size_t) i] *= masterGain[(size_t) i];
            }
            eq.process (outL.data(), outR.data(), len);
            pushAnalyser (outL.data(), outR.data(), len);
            for (int i = 0; i < len; ++i)
            {
                const float l = softClip (outL[(size_t) i]), r = softClip (outR[(size_t) i]);
                if (right != nullptr) { left[from + i] = l; right[from + i] = r; }
                else                    left[from + i] = 0.5f * (l + r);
                fourierScratch[(size_t) i] = 0.5f * (l + r);
            }
            fourierRing.push (fourierScratch.data(), len);
            from += len;
        }
    };

    // sample-accurate MIDI: render up to each event, then act on it
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        renderSpan (pos, at);
        pos = juce::jmax (pos, at);
        handleMidi (meta.getMessage());
    }
    renderSpan (pos, n);
}

juce::AudioProcessorEditor* SynthProcessor::createEditor()
{
    return new SynthEditor (*this);
}

void SynthProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", stateVersion, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void SynthProcessor::setStateInformation (const void* data, int size)
{
    // Parameters missing from an older session come back at their defaults (APVTS does that),
    // so new parameters can be added at any time. Changes that alter what a saved value means are
    // converted here, by the session's 'stateVersion'.
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);
    const int version = tree.getProperty ("stateVersion", 1);

    if (version < 2)
    {
        // Version 1 had 5 EQ bands: low shelf, three bells, high shelf. Now there are 10: low shelf,
        // eight bells, high shelf. Bands 1-4 keep their place; the old high shelf (band 5) becomes band 10,
        // and the new bands 5-9 start flat. So an old session sounds exactly as it did.
        auto param = [&tree] (const juce::String& pid)
        {
            for (auto child : tree)
                if (child.getProperty ("id").toString() == pid) return child;
            return juce::ValueTree();
        };
        for (const auto* key : { "freq", "gain", "q" })
        {
            auto oldShelf = param (VoidEq::paramId (4, key));
            if (! oldShelf.isValid()) continue;
            auto newShelf = param (VoidEq::paramId (9, key));
            if (! newShelf.isValid())
            {
                newShelf = juce::ValueTree ("PARAM");
                newShelf.setProperty ("id", VoidEq::paramId (9, key), nullptr);
                tree.appendChild (newShelf, nullptr);
            }
            newShelf.setProperty ("value", oldShelf.getProperty ("value"), nullptr);
            tree.removeChild (oldShelf, nullptr);   // band 5 is now a bell: back to its default
        }
    }
    tree.setProperty ("stateVersion", stateVersion, nullptr);

    apvts.replaceState (tree);
    startLoading (getSamplePaths(), false);   // the session's samples (none: the sampler is emptied)
}

// =====================================================================
//  Sampler
// =====================================================================

juce::StringArray SynthProcessor::getSamplePaths() const
{
    juce::StringArray paths;
    for (auto f : apvts.state.getChildWithName ("SAMPLER"))
        paths.add (f.getProperty ("path").toString());
    return paths;
}

void SynthProcessor::loadSamples (const juce::StringArray& paths, bool waitUntilLoaded)
{
    // remembered in the state, so the session reopens with the same samples
    auto node = apvts.state.getOrCreateChildWithName ("SAMPLER", nullptr);
    node.removeAllChildren (nullptr);
    for (const auto& path : paths)
    {
        juce::ValueTree f ("FILE");
        f.setProperty ("path", path, nullptr);
        node.appendChild (f, nullptr);
    }
    startLoading (paths, waitUntilLoaded);
}

void SynthProcessor::clearSamples()
{
    loadSamples ({});
}

void SynthProcessor::startLoading (const juce::StringArray& paths, bool wait)
{
    const int generation = ++loadGeneration;   // a newer request makes older ones stop early
    lastZone = -1;

    auto install = [this] (Sampler::SampleSet::Ptr set)
    {
        Sampler::SampleSet::Ptr old;
        {
            const juce::SpinLock::ScopedLockType lock (setLock);
            old = currentSet;
            currentSet = set;
        }
        if (old != nullptr)
        {
            const juce::ScopedLock g (graveyardLock);
            graveyard.add (old);
        }
    };

    if (paths.isEmpty())
    {
        install (nullptr);
        return;
    }

    const int root = juce::roundToInt (smpRoot->load());
    ++loading;
    loader.addJob ([this, paths, root, generation, install]
    {
        auto set = Sampler::build (paths, root, [this, generation] { return loadGeneration.load() != generation; });
        if (set != nullptr && loadGeneration.load() == generation)
            install (set);
        else if (set != nullptr)
        {
            const juce::ScopedLock g (graveyardLock);   // never freed on this thread while the audio might hold it
            graveyard.add (set);
        }
        --loading;
    });

    if (wait)
        waitForSamples (60000);
}

bool SynthProcessor::waitForSamples (int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (isLoadingSamples() && juce::Time::getMillisecondCounter() < end)
        juce::Thread::sleep (2);
    return ! isLoadingSamples();
}

Sampler::SampleSet::Ptr SynthProcessor::getSampleSet() const
{
    const juce::SpinLock::ScopedLockType lock (setLock);
    return currentSet;
}

void SynthProcessor::timerCallback()
{
    // a set nobody else holds (no voice, not the audio thread, not current) can go
    const juce::ScopedLock g (graveyardLock);
    for (int i = graveyard.size(); --i >= 0;)
        if (graveyard.getReference (i)->getReferenceCount() == 1)
            graveyard.remove (i);
}

void SynthProcessor::pushAnalyser (const float* l, const float* r, int n)
{
    const auto w = analyserFifo.write (juce::jmin (n, analyserFifo.getFreeSpace()));
    auto put = [&] (int start, int size, int offset)
    {
        for (int i = 0; i < size; ++i)
        {
            const int k = offset + i;
            analyserBuffer[(size_t) (start + i)] = softClip (0.5f * (l[k] + r[k]));
        }
    };
    put (w.startIndex1, w.blockSize1, 0);
    put (w.startIndex2, w.blockSize2, w.blockSize1);
}

int SynthProcessor::readAnalyser (float* dest, int maxSamples)
{
    const auto rd = analyserFifo.read (juce::jmin (maxSamples, analyserFifo.getNumReady()));
    std::copy_n (analyserBuffer.data() + rd.startIndex1, rd.blockSize1, dest);
    std::copy_n (analyserBuffer.data() + rd.startIndex2, rd.blockSize2, dest + rd.blockSize1);
    return rd.blockSize1 + rd.blockSize2;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SynthProcessor();
}
