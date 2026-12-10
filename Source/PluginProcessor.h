#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>
#include "Equalizer.h"
#include "SynthVoice.h"
#include "Distortion.h"
#include "Reynolds.h"
#include "Fourier.h"
#include "Lorentz.h"
#include "GodFrequency.h"
#include "StringTheory.h"

// Choice lists, in parameter order. Presets refer to choices by these names (never by position),
// so a new entry can be added at the end without changing any preset.
namespace Choices
{
    inline const juce::StringArray waves       { "Sine", "Triangle", "Saw", "Square" };
    inline const juce::StringArray filterTypes { "LP 24", "LP 12", "HP 12", "BP 12" };
    inline const juce::StringArray lfoWaves    { "Sine", "Triangle", "Saw", "Square", "S&H" };
    inline const juce::StringArray voiceModes  { "Poly", "Mono", "Legato" };
    inline const juce::StringArray loopModes   { "Off", "Forward", "Ping-Pong" };
    inline const juce::StringArray driveTypes  { "Soft", "Hard", "Tube", "Fold" };
}

// MIDI note name, C4 = 60 (middle C)
inline juce::String noteName (int midi)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    midi = juce::jlimit (0, 127, midi);
    return juce::String (names[midi % 12]) + juce::String (midi / 12 - 1);
}

class SynthProcessor : public juce::AudioProcessor,
                       private juce::Timer
{
public:
    SynthProcessor();
    ~SynthProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;   // the double-precision version stays JUCE's default

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "#07654 v2"; }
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
    // 2: the EQ went from 5 to 10 bands (setStateInformation converts version 1 sessions).
    static constexpr int stateVersion = 2;

    // ---- sampler (message thread). The files are read on a background thread; the audio keeps
    // playing the previous sounds until the new ones are ready. The paths are saved with the session.
    void loadSamples (const juce::StringArray& paths, bool waitUntilLoaded = false);
    void clearSamples();
    juce::StringArray getSamplePaths() const;
    Sampler::SampleSet::Ptr getSampleSet() const;     // what is loaded now (nullptr: nothing)
    bool isLoadingSamples() const                     { return loading.load() > 0; }
    int getLastZone() const                           { return lastZone.load(); }   // the zone the last note played
    bool waitForSamples (int timeoutMs);              // for the tests

    // Spectrum feed for the editor's graph: the output after the EQ (mono).
    // The audio thread writes, the editor reads; lock-free, and if the editor is closed the
    // oldest samples are simply not written (nothing blocks or allocates).
    int readAnalyser (float* dest, int maxSamples);

    // for the tests: how many voices are sounding right now
    int getNumActiveVoices() const;

    // the REYNOLDS flow, for the editor's graph (reading it is safe from any thread)
    const Reynolds::Flow& getFlow() const { return flow; }

    // the STRING THEORY strings, for the editor's graphs (reading is safe from any thread)
    const Strings::Bank& getStrings() const { return strings; }

    // the FOURIER panel's feed: the last moments of what the host hears (mono), readable at any time
    const Fourier::Ring& getFourierRing() const { return fourierRing; }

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

    void startLoading (const juce::StringArray& paths, bool wait);
    void timerCallback() override;   // frees sample sets nobody plays any more (message thread)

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
                       *masterVol = nullptr,
                       *reOn = nullptr, *reNumber = nullptr, *reDepth = nullptr, *reSpeed = nullptr,
                       *lzOn = nullptr, *lzBeta = nullptr, *lzAngle = nullptr, *lzTime = nullptr,
                       *godA4 = nullptr, *godTone = nullptr, *godLevel = nullptr,
                       *stOn = nullptr, *stRadius = nullptr, *stDims = nullptr, *stTension = nullptr, *stCoupling = nullptr,
                       *stDecay = nullptr, *stMix = nullptr,
                       *smpOn = nullptr, *smpLevel = nullptr, *smpRoot = nullptr, *smpTune = nullptr, *smpFine = nullptr,
                       *smpStart = nullptr, *smpLoop = nullptr, *smpLoopStart = nullptr, *smpLoopEnd = nullptr,
                       *smpXfade = nullptr, *smpKeytrack = nullptr,
                       *distOn = nullptr, *distType = nullptr, *distDrive = nullptr, *distAggro = nullptr,
                       *distGrit = nullptr, *distTone = nullptr, *distMix = nullptr, *distOutput = nullptr, *distInferno = nullptr;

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
             sLogCutoff, sRes, sDrive, sEnvAmt, sLfoPitch, sLfoCutoff, sLfoAmp, sMaster, sSmpLevel;
    float masterNow = 0.0f, masterPrev = 0.0f;

    // LFO (one for the whole instrument, free running)
    float lfoPhase = 0.0f, lfoHold = 0.0f;
    juce::Random lfoRandom { 7654 };

    std::vector<float> outL, outR, masterGain;   // masterGain: the master volume per sample (applied after the DRIVE section)
    Drive::Processor drive;
    Drive::Settings driveSettings;
    Strings::Bank strings; // STRING THEORY: a plucked closed string per note
    God::Drone drone;      // GOD FREQUENCY: the drone
    Smoothed sTuning;      // GOD FREQUENCY: the A4 tuning, as a pitch offset (glides)
    Lorentz::Boost boost;  // γ: the Lorentz boost (relativistic Doppler)
    Reynolds::Flow flow;   // REYNOLDS: the chaotic pitch flow (runs always, so the editor can show it)

    // sampler sets: 'currentSet' is the newest (written by the loader, under setLock); the audio thread
    // copies it into 'playingSet' when it can take the lock without waiting. Replaced sets wait in the
    // graveyard until no voice plays them, and are then freed on the message thread, never on the audio thread.
    Sampler::SampleSet::Ptr currentSet, playingSet;
    mutable juce::SpinLock setLock;
    juce::Array<Sampler::SampleSet::Ptr> graveyard;
    juce::CriticalSection graveyardLock;
    std::atomic<int> loading { 0 }, loadGeneration { 0 }, lastZone { -1 };

    VoidEq::Equalizer eq;
    std::atomic<float>* eqOnPtr = nullptr;
    std::array<std::atomic<float>*, VoidEq::numBands> eqFreqPtr {}, eqGainPtr {}, eqQPtr {};

    juce::AbstractFifo analyserFifo { 16384 };
    std::vector<float> analyserBuffer = std::vector<float> (16384, 0.0f);
    void pushAnalyser (const float* left, const float* right, int n);
    Fourier::Ring fourierRing;
    std::vector<float> fourierScratch;

    juce::ThreadPool loader { 1 };   // last member: destroyed first, so no load runs on a half-destroyed processor

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthProcessor)
};
