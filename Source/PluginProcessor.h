#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>
#include "Equalizer.h"
#include "SynthVoice.h"

// Choice lists, in parameter order. Presets refer to choices by these names (never by position),
// so a new entry can be added at the end without changing any preset.
namespace Choices
{
    inline const juce::StringArray waves       { "Sine", "Triangle", "Saw", "Square" };
    inline const juce::StringArray filterTypes { "LP 24", "LP 12", "HP 12", "BP 12" };
    inline const juce::StringArray lfoWaves    { "Sine", "Triangle", "Saw", "Square", "S&H" };
    inline const juce::StringArray voiceModes  { "Poly", "Mono", "Legato" };
}

class SynthProcessor : public juce::AudioProcessor
{
public:
    SynthProcessor();
    ~SynthProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;   // the double-precision version stays JUCE's default

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "#07654"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // Saved with every session. Raise it when a change needs old sessions converted in setStateInformation.
    static constexpr int stateVersion = 1;

    // Spectrum feed for the editor's graph: the output after the EQ (mono).
    // The audio thread writes, the editor reads; lock-free, and if the editor is closed the
    // oldest samples are simply not written (nothing blocks or allocates).
    int readAnalyser (float* dest, int maxSamples);

    // for the tests: how many voices are sounding right now
    int getNumActiveVoices() const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ---- notes (audio thread only)
    void handleMidi (const juce::MidiMessage&);
    void noteOn (int note, float velocity);
    void noteOff (int note);
    void setSustain (bool down);
    void allNotesOff (bool hard);
    int  findFreeSlot();
    void render (float* left, float* right, int n);
    void updateTick (int n);

    struct OscPtrs { std::atomic<float> *on, *wave, *octave, *semi, *fine, *pw, *level; };
    OscPtrs osc[2] {};
    std::atomic<float> *uniVoices = nullptr, *uniDetune = nullptr, *uniSpread = nullptr,
                       *subLevel = nullptr, *noiseLevel = nullptr,
                       *fltType = nullptr, *fltCutoff = nullptr, *fltRes = nullptr, *fltDrive = nullptr,
                       *fltEnv = nullptr, *fltKey = nullptr, *fltVel = nullptr,
                       *fenvA = nullptr, *fenvD = nullptr, *fenvS = nullptr, *fenvR = nullptr,
                       *ampA = nullptr, *ampD = nullptr, *ampS = nullptr, *ampR = nullptr, *ampVel = nullptr,
                       *lfoWave = nullptr, *lfoRate = nullptr, *lfoPitch = nullptr, *lfoCutoff = nullptr,
                       *lfoAmp = nullptr, *lfoWheel = nullptr,
                       *voiceMode = nullptr, *voiceCount = nullptr, *glide = nullptr, *bendRange = nullptr,
                       *masterVol = nullptr;

    std::array<Synth::Voice, Synth::numVoiceSlots> voices;
    Synth::TickParams tick;
    double sr = 44100.0;
    uint32_t ageCounter = 0, seedCounter = 1;

    // mono / legato: the keys held down, oldest first (the newest one sounds)
    std::array<int, 128> heldStack {};
    int heldCount = 0;
    int monoSlot = -1;
    Synth::VoiceMode lastMode = Synth::VoiceMode::poly;
    float lastPitch = -1.0f;   // the last note played (where the next glide starts)
    bool sustainDown = false;

    // MIDI controllers
    float bendTarget = 0.0f, bendNow = 0.0f, wheel = 0.0f;

    // control-rate smoothing of the continuous knobs (click-free turning and automation)
    struct Smoothed
    {
        float v = 0.0f;
        bool primed = false;
        inline float step (float target, float k) { if (! primed) { v = target; primed = true; } v += (target - v) * k; return v; }
    };
    Smoothed sOscLevel[2], sOscPw[2], sOscFine[2], sDetune, sSpread, sSub, sNoise,
             sLogCutoff, sRes, sDrive, sEnvAmt, sLfoPitch, sLfoCutoff, sLfoAmp, sMaster;
    float masterNow = 0.0f, masterPrev = 0.0f;

    // LFO (one for the whole instrument, free running)
    float lfoPhase = 0.0f, lfoHold = 0.0f;
    juce::Random lfoRandom { 7654 };

    std::vector<float> outL, outR;

    VoidEq::Equalizer eq;
    std::atomic<float>* eqOnPtr = nullptr;
    std::array<std::atomic<float>*, VoidEq::numBands> eqFreqPtr {}, eqGainPtr {}, eqQPtr {};

    juce::AbstractFifo analyserFifo { 16384 };
    std::vector<float> analyserBuffer = std::vector<float> (16384, 0.0f);
    void pushAnalyser (const float* left, const float* right, int n);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthProcessor)
};
