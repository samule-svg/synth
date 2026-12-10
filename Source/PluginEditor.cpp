#include "PluginEditor.h"
#include <set>
#include <map>

namespace
{
    const juce::Colour gold   { 0xfff2e2a6 }, sky { 0xff8fb8e0 }, jade { 0xff7cc9a0 }, violet { 0xffb48ee0 },
                       amber  { 0xffd08a5a }, sand { 0xffe0b25a }, teal { 0xff3fa7b5 }, rose { 0xffe07ab0 },
                       silver { 0xffe4e6ea };

    constexpr int margin = 13, cell = 58, pad = 6, gap = 8, titleH = 18, buttonRowH = 20;
    constexpr int bigKnobW = 96, bigKnobH = 112;   // the knobs on page 2
    constexpr int rowATop = 62, rowBTop = 206, rowCTop = 350, rowH = 136, bottomTop = 494;
    const juce::Colour ice { 0xff9fd8e8 };   // the sampler
    const juce::Colour fire { 0xffff6a3d };  // DRIVE
}

SynthEditor::SynthEditor (SynthProcessor& p)
    : juce::AudioProcessorEditor (&p), processor (p),
      eqGraph (p.apvts,
               [&p] (float* dest, int n) { return p.readAnalyser (dest, n); },
               [&p] { return p.getSampleRate(); })
{
    setLookAndFeel (&lnf);   // every child uses the V/O/I/D look

    panels = { { { "OSC 1", gold, 5, {} }, { "OSC 2", sky, 5, {} }, { "UNISON  /  SUB  /  NOISE", jade, 5, {} },
                 { "VOICE", violet, 4, {} }, { "FILTER", amber, 6, {} }, { "FILTER ENVELOPE", sand, 4, {} },
                 { "AMP ENVELOPE", teal, 4, {} }, { "LFO", rose, 5, {} }, { "SAMPLER", ice, 8, {} },
                 { "DRIVE", fire, 6, {} }, { "REYNOLDS", FlowGraph::colourOf (Reynolds::Regime::laminar), 3, {} },
                 { "WIND TUNNEL", FlowGraph::colourOf (Reynolds::Regime::laminar), 0, {} },
                 { "\xce\xb3", BoostView::colourOf (Lorentz::Shift::none), 3, {} },   // γ, the Lorentz factor
                 { "FOURIER", FourierView::accent(), 4, {} },
                 { "GOD FREQUENCY", CymaticsView::gold(), 3, {} },
                 { "STRING THEORY", StringTheoryView::accent(), 6, {} }, { "MASTER", silver, 1, {} } } };

    auto& s = processor.apvts;

    // ---- oscillators
    for (int o = 0; o < 2; ++o)
    {
        const juce::String pre = "osc" + juce::String (o + 1) + "_";
        const auto panel = o == 0 ? PanelId::osc1 : PanelId::osc2;
        const auto colour = panels[(size_t) panel].colour;
        addKnob (pre + "octave", "OCT",   panel, true);
        addKnob (pre + "semi",   "SEMI",  panel, true);
        addKnob (pre + "fine",   "FINE",  panel, true);
        addKnob (pre + "pw",     "PW",    panel);
        addKnob (pre + "level",  "LEVEL", panel);
        knobs[knobs.size() - 2]->slider.setTooltip ("Pulse width (Square wave only)");

        oscWave[o] = std::make_unique<ChoiceButtons> (s, pre + "wave", juce::StringArray { "SIN", "TRI", "SAW", "SQR" }, colour);
        addAndMakeVisible (*oscWave[o]);

        auto& on = oscOn[o];
        on.setButtonText ("ON");
        on.setClickingTogglesState (true);
        on.setColour (juce::TextButton::buttonOnColourId, colour);
        on.setTooltip ("Oscillator " + juce::String (o + 1) + " on/off");
        addAndMakeVisible (on);
        oscOnAttachment[o] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, pre + "on", on);
    }

    // ---- unison, sub, noise
    addKnob ("uni_voices", "UNISON", PanelId::mix);
    addKnob ("uni_detune", "DETUNE", PanelId::mix);
    addKnob ("uni_spread", "SPREAD", PanelId::mix);
    addKnob ("sub_level",  "SUB",    PanelId::mix);
    addKnob ("noise_level", "NOISE", PanelId::mix);
    mixHint.setText ("stacked voices per note  /  sine one octave down  /  white noise", juce::dontSendNotification);
    mixHint.setFont (juce::FontOptions (10.0f));
    mixHint.setColour (juce::Label::textColourId, juce::Colour (0xff7d818a));
    mixHint.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (mixHint);

    // ---- voicing
    addKnob ("voice_count", "VOICES",   PanelId::voice);
    addKnob ("glide",       "GLIDE",    PanelId::voice);
    addKnob ("bend_range",  "BEND",     PanelId::voice);
    addKnob ("amp_vel",     "VELOCITY", PanelId::voice);
    knobs[knobs.size() - 1]->slider.setTooltip ("How much softer quiet notes play (0 % = every note full volume)");
    knobs[knobs.size() - 2]->slider.setTooltip ("Pitch bend range in semitones");
    voiceModeButtons = std::make_unique<ChoiceButtons> (s, "voice_mode", juce::StringArray { "POLY", "MONO", "LEGATO" }, violet);
    addAndMakeVisible (*voiceModeButtons);

    // ---- filter
    addKnob ("flt_cutoff", "CUTOFF", PanelId::filter);
    addKnob ("flt_res",    "RES",    PanelId::filter);
    addKnob ("flt_drive",  "DRIVE",  PanelId::filter);
    addKnob ("flt_env",    "ENV",    PanelId::filter, true);
    addKnob ("flt_key",    "KEY",    PanelId::filter);
    addKnob ("flt_vel",    "VEL",    PanelId::filter);
    knobs[knobs.size() - 3]->slider.setTooltip ("How far the filter envelope moves the cutoff (up or down)");
    knobs[knobs.size() - 2]->slider.setTooltip ("Key tracking: higher notes open the filter");
    knobs[knobs.size() - 1]->slider.setTooltip ("Velocity: softer notes play darker");
    filterTypeButtons = std::make_unique<ChoiceButtons> (s, "flt_type", juce::StringArray { "LP 24", "LP 12", "HP 12", "BP 12" }, amber);
    addAndMakeVisible (*filterTypeButtons);

    // ---- envelopes
    for (auto [prefix, panel] : { std::pair<const char*, PanelId> { "fenv", PanelId::filterEnv }, { "amp", PanelId::ampEnv } })
    {
        const juce::String pre (prefix);
        addKnob (pre + "_attack",  "A", panel);
        addKnob (pre + "_decay",   "D", panel);
        addKnob (pre + "_sustain", "S", panel);
        addKnob (pre + "_release", "R", panel);
    }
    filterEnvView = std::make_unique<EnvelopeView> (s, "fenv", sand);
    ampEnvView    = std::make_unique<EnvelopeView> (s, "amp", teal);
    addAndMakeVisible (*filterEnvView);
    addAndMakeVisible (*ampEnvView);

    // ---- LFO
    addKnob ("lfo_rate",   "RATE",   PanelId::lfo);
    addKnob ("lfo_pitch",  "PITCH",  PanelId::lfo);
    addKnob ("lfo_cutoff", "CUTOFF", PanelId::lfo);
    addKnob ("lfo_amp",    "VOLUME", PanelId::lfo);
    addKnob ("lfo_wheel",  "WHEEL",  PanelId::lfo);
    knobs[knobs.size() - 1]->slider.setTooltip ("Vibrato added by the mod wheel");
    lfoWaveButtons = std::make_unique<ChoiceButtons> (s, "lfo_wave", juce::StringArray { "SIN", "TRI", "SAW", "SQR", "S&H" }, rose);
    addAndMakeVisible (*lfoWaveButtons);

    // ---- sampler
    addKnob ("smp_level",      "LEVEL",   PanelId::sampler);
    addKnob ("smp_root",       "ROOT",    PanelId::sampler);
    addKnob ("smp_tune",       "TUNE",    PanelId::sampler, true);
    addKnob ("smp_fine",       "FINE",    PanelId::sampler, true);
    addKnob ("smp_start",      "START",   PanelId::sampler);
    addKnob ("smp_loop_start", "LOOP IN", PanelId::sampler);
    addKnob ("smp_loop_end",   "LOOP OUT", PanelId::sampler);
    addKnob ("smp_xfade",      "X-FADE",  PanelId::sampler);
    knobs[knobs.size() - 7]->slider.setTooltip ("Root note for samples that do not name their own (C4 = middle C)");
    knobs[knobs.size() - 1]->slider.setTooltip ("Loop crossfade (Forward loops): smooths the jump back to the loop start");

    sampleView = std::make_unique<SampleView> (processor, ice);
    sampleView->onEmptyClick = [this] { chooseSampleFiles(); };
    addAndMakeVisible (*sampleView);

    loopModeButtons = std::make_unique<ChoiceButtons> (s, "smp_loop", juce::StringArray { "NO LOOP", "LOOP", "PING-PONG" }, ice);
    addAndMakeVisible (*loopModeButtons);

    samplerOn.setButtonText ("ON");
    samplerOn.setClickingTogglesState (true);
    samplerOn.setColour (juce::TextButton::buttonOnColourId, ice);
    samplerOn.setTooltip ("Sampler on/off");
    addAndMakeVisible (samplerOn);
    samplerOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "smp_on", samplerOn);

    keyTrackButton.setClickingTogglesState (true);
    keyTrackButton.setColour (juce::TextButton::buttonOnColourId, ice);
    keyTrackButton.setTooltip ("On: the sample follows the keyboard. Off: every key plays it at its own pitch (drums, effects)");
    addAndMakeVisible (keyTrackButton);
    keyTrackAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "smp_keytrack", keyTrackButton);

    loadButton.setTooltip ("Load one sample, or several to spread over the keyboard (you can also drop files or a folder on the window)");
    loadButton.onClick = [this] { chooseSampleFiles(); };
    addAndMakeVisible (loadButton);
    clearButton.setTooltip ("Remove the samples");
    clearButton.onClick = [this] { processor.clearSamples(); };
    addAndMakeVisible (clearButton);

    // ---- DRIVE
    addKnob ("dist_drive",  "DRIVE",  PanelId::drive);
    addKnob ("dist_aggro",  "AGGRO",  PanelId::drive);
    addKnob ("dist_grit",   "GRIT",   PanelId::drive);
    addKnob ("dist_tone",   "TONE",   PanelId::drive);
    addKnob ("dist_mix",    "MIX",    PanelId::drive);
    addKnob ("dist_output", "OUTPUT", PanelId::drive, true);
    knobs[knobs.size() - 6]->slider.setTooltip ("Drive: how hard the sound is pushed into the distortion (the level is kept steady)");
    knobs[knobs.size() - 5]->slider.setTooltip ("Aggression: brighter and lopsided into the distortion, so it bites and snarls");
    knobs[knobs.size() - 4]->slider.setTooltip ("Grit: fewer bits and a lower sample rate, for digital dirt");
    knobs[knobs.size() - 3]->slider.setTooltip ("Tone: low-pass after the distortion, to tame the fizz");
    knobs[knobs.size() - 2]->slider.setTooltip ("Mix: clean (0 %) to fully distorted (100 %)");
    driveTypeButtons = std::make_unique<ChoiceButtons> (s, "dist_type", juce::StringArray { "SOFT", "HARD", "TUBE", "FOLD" }, fire);
    driveTypeButtons->getButton (0)->setTooltip ("Soft: smooth saturation, like tape");
    driveTypeButtons->getButton (1)->setTooltip ("Hard: hard clipping, buzzy and loud");
    driveTypeButtons->getButton (2)->setTooltip ("Tube: lopsided and warm, adds even harmonics");
    driveTypeButtons->getButton (3)->setTooltip ("Fold: wavefolding, metallic and aggressive");
    addAndMakeVisible (*driveTypeButtons);
    driveOn.setButtonText ("ON");
    driveOn.setClickingTogglesState (true);
    driveOn.setColour (juce::TextButton::buttonOnColourId, fire);
    driveOn.setTooltip ("Drive on/off");
    addAndMakeVisible (driveOn);
    driveOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "dist_on", driveOn);

    infernoButton.setClickingTogglesState (true);
    infernoButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffd81e05));
    infernoButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xffffe08a));
    infernoButton.setTooltip ("INFERNO: a second, rectifying stage after the distortion. High gain, octave-up fuzz, tight lows "
                              "(switch DRIVE on to hear it)");
    addAndMakeVisible (infernoButton);
    infernoAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "dist_inferno", infernoButton);
    infernoGlow = std::make_unique<juce::ParameterAttachment> (*s.getParameter ("dist_inferno"),
                                                               [this] (float v) { infernoLit = v > 0.5f; repaint(); });
    infernoGlow->sendInitialUpdate();

    // ---- REYNOLDS
    addKnob ("re_number", "RE",    PanelId::reynolds);
    addKnob ("re_depth",  "DEPTH", PanelId::reynolds);
    addKnob ("re_speed",  "SPEED", PanelId::reynolds);
    knobs[knobs.size() - 3]->slider.setTooltip ("Reynolds number: below 2,300 laminar (smooth), 2,300 to 4,000 transitional (bursts), "
                                                "above 4,000 turbulent (chaotic)");
    knobs[knobs.size() - 2]->slider.setTooltip ("Depth: how far the flow can move the pitch, in cents");
    knobs[knobs.size() - 1]->slider.setTooltip ("Speed: the flow velocity (how fast it moves)");
    flowGraph = std::make_unique<FlowGraph> (processor);
    flowGraph->onRegimeChange = [this] (Reynolds::Regime r) { setRegime (r); };
    addAndMakeVisible (*flowGraph);
    windTunnel = std::make_unique<WindTunnel> (processor);
    addAndMakeVisible (*windTunnel);
    reynoldsOn.setButtonText ("ON");
    reynoldsOn.setClickingTogglesState (true);
    reynoldsOn.setTooltip ("Reynolds on/off");
    addAndMakeVisible (reynoldsOn);
    reynoldsOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "re_on", reynoldsOn);
    setRegime (Reynolds::regimeOf (s.getRawParameterValue ("re_number")->load()));

    // ---- γ: the Lorentz boost
    addKnob ("lz_beta",  juce::String::fromUTF8 ("\xce\xb2"), PanelId::lorentz);   // β
    addKnob ("lz_angle", juce::String::fromUTF8 ("\xce\xb8"), PanelId::lorentz);   // θ
    addKnob ("lz_time",  "TIME", PanelId::lorentz);
    knobs[knobs.size() - 3]->slider.setTooltip ("Speed of the source, as a fraction of the speed of light");
    knobs[knobs.size() - 2]->slider.setTooltip (juce::String::fromUTF8 ("Direction of motion against the line of sight: 0\xc2\xb0 coming at you (blueshift), "
                                                                         "180\xc2\xb0 going away (redshift), 90\xc2\xb0 passing across (time dilation only)"));
    knobs[knobs.size() - 1]->slider.setTooltip ("How much of the source's clock is boosted too: envelopes, LFO, glide and the REYNOLDS flow");
    boostView = std::make_unique<BoostView> (processor);
    boostView->onShiftChange = [this] (Lorentz::Shift sh) { setShift (sh); };
    addAndMakeVisible (*boostView);
    lorentzOn.setButtonText ("ON");
    lorentzOn.setClickingTogglesState (true);
    lorentzOn.setTooltip ("Lorentz boost on/off");
    addAndMakeVisible (lorentzOn);
    lorentzOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "lz_on", lorentzOn);
    setShift (Lorentz::shiftOf (Lorentz::doppler (s.getRawParameterValue ("lz_beta")->load(), s.getRawParameterValue ("lz_angle")->load())));

    // ---- STRING THEORY (page 3)
    addKnob ("st_radius",   "RADIUS",   PanelId::strings);
    addKnob ("st_dims",     "DIMS",     PanelId::strings);
    addKnob ("st_tension",  "TENSION",  PanelId::strings);
    addKnob ("st_coupling", "COUPLING", PanelId::strings);
    addKnob ("st_decay",    "DECAY",    PanelId::strings);
    addKnob ("st_mix",      "MIX",      PanelId::strings);
    knobs[knobs.size() - 6]->slider.setTooltip ("Compactification radius R (string units): R and 1/R give the same string (T-duality); 1 is self-dual");
    knobs[knobs.size() - 5]->slider.setTooltip ("How many dimensions are curled up (1 to 6)");
    knobs[knobs.size() - 4]->slider.setTooltip ("String tension: brighter, with louder high partials, as it rises");
    knobs[knobs.size() - 3]->slider.setTooltip ("String coupling g: interactions split each level in two, so partials beat and spread in stereo");
    knobs[knobs.size() - 2]->slider.setTooltip ("How long the string rings (the lowest partial; higher ones die sooner)");
    knobs[knobs.size() - 1]->slider.setTooltip ("How loud the string is against the synth");
    stringView = std::make_unique<StringTheoryView> (processor);
    addAndMakeVisible (*stringView);
    stringOn.setButtonText ("ON");
    stringOn.setClickingTogglesState (true);
    stringOn.setColour (juce::TextButton::buttonOnColourId, StringTheoryView::accent());
    stringOn.setTooltip ("String theory on/off");
    addAndMakeVisible (stringOn);
    stringOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "st_on", stringOn);

    // ---- GOD FREQUENCY: the tuning and the drone
    addKnob ("god_a4",    "A4",    PanelId::god);
    addKnob ("god_tone",  "TONE",  PanelId::god);
    addKnob ("god_level", "LEVEL", PanelId::god);
    knobs[knobs.size() - 3]->slider.setTooltip ("Tuning of the whole instrument: the A above middle C, 440 Hz (standard) or 432 Hz (the God frequency)");
    knobs[knobs.size() - 2]->slider.setTooltip ("The drone's frequency: 432 Hz or a Solfeggio frequency (174, 285, 396 UT, 417 RE, 528 MI, 639 FA, 741 SOL, 852 LA, 963 SI)");
    knobs[knobs.size() - 1]->slider.setTooltip ("How loud the drone is (it sounds while notes play)");
    cymatics = std::make_unique<CymaticsView> (processor);
    addAndMakeVisible (*cymatics);
    for (auto* b : { &tune440, &tune432 })
    {
        const float hz = b == &tune440 ? God::standardA4 : God::godA4;
        b->setButtonText (b == &tune440 ? "440" : "432");
        b->setColour (juce::TextButton::buttonOnColourId, CymaticsView::gold());
        b->setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        b->setTooltip (b == &tune440 ? "Tune to A = 440 Hz (concert pitch)" : "Tune to A = 432 Hz (the God frequency)");
        b->onClick = [this, hz]
        {
            if (auto* prm = processor.apvts.getParameter ("god_a4"))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (prm->convertTo0to1 (hz));
                prm->endChangeGesture();
            }
        };
        addAndMakeVisible (*b);
    }
    tuneWatcher = std::make_unique<juce::ParameterAttachment> (*s.getParameter ("god_a4"), [this] (float v)
    {
        tune440.setToggleState (std::abs (v - God::standardA4) < 0.05f, juce::dontSendNotification);
        tune432.setToggleState (std::abs (v - God::godA4) < 0.05f, juce::dontSendNotification);
    });
    tuneWatcher->sendInitialUpdate();

    // ---- FOURIER: the spectrum and the spectrogram of the output
    fourierView = std::make_unique<FourierView> (processor);
    addAndMakeVisible (*fourierView);

    // ---- master
    addKnob ("master_volume", "VOLUME", PanelId::master);
    logo.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (logo);

    // ---- presets
    presetBox.setTextWhenNothingSelected ("PRESETS");
    for (int cat = 0; cat < Presets::numCategories; ++cat)
    {
        presetBox.addSectionHeading (Presets::categoryNames[cat]);
        for (int i = 0; i < Presets::numPresets; ++i)
            if (Presets::presets[i].category == cat)
                presetBox.addItem (Presets::presets[i].name, i + 1);
    }
    presetBox.onChange = [this] { choosePreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);
    for (auto* b : { &prevPreset, &nextPreset })
        addAndMakeVisible (*b);
    prevPreset.onClick = [this] { stepPreset (-1); };
    nextPreset.onClick = [this] { stepPreset (+1); };

    // show the preset saved with the session (without re-applying it), and follow it when it changes
    // outside this menu (FL reopening a project, undo, ...)
    processor.apvts.state.addListener (this);
    handleAsyncUpdate();

   #if JUCE_DEBUG
    for (const auto& problem : Presets::problems (processor.apvts))
        DBG ("preset problem: " << problem);
   #endif

    // ---- output EQ: graph at the bottom, band controls under it
    addAndMakeVisible (eqGraph);
    eqGraph.setAccent (sky);
    eqGraph.onBandSelected = [this] (int b) { selectBand (b); };

    eqOnButton.setClickingTogglesState (true);
    eqOnButton.setColour (juce::TextButton::buttonOnColourId, silver);
    eqOnButton.setTooltip ("Output EQ on/off");
    addAndMakeVisible (eqOnButton);
    eqOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "eq_on", eqOnButton);

    eqFlatButton.setTooltip ("Put every band back to 0 dB");
    eqFlatButton.onClick = [this] { flattenEq(); };
    addAndMakeVisible (eqFlatButton);

    for (int b = 0; b < VoidEq::numBands; ++b)
    {
        auto& bb = bandButtons[(size_t) b];
        bb.setButtonText (juce::String (b + 1));
        bb.setRadioGroupId (2);
        bb.setClickingTogglesState (true);
        bb.setColour (juce::TextButton::buttonOnColourId, EqGraph::bandColour (b));
        bb.setColour (juce::TextButton::textColourOffId, EqGraph::bandColour (b));
        bb.setTooltip ("Band " + juce::String (b + 1) + ": " + juce::String (VoidEq::typeName[(int) VoidEq::bandType[b]]).toLowerCase());
        bb.onClick = [this, b] { eqGraph.selectBand (b); };
        addAndMakeVisible (bb);
    }

    bandLabel.setJustificationType (juce::Justification::centredLeft);
    bandLabel.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    addAndMakeVisible (bandLabel);

    const char* bandKnobNames[3] = { "FREQ", "GAIN", "Q" };
    for (size_t i = 0; i < bandKnobs.size(); ++i)
    {
        auto& k = bandKnobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 18);
        k.slider.setColour (juce::Slider::textBoxTextColourId, VoidColours::text);
        k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (k.slider);
        k.label.setText (bandKnobNames[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centredLeft);
        k.label.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        k.label.setColour (juce::Label::textColourId, VoidColours::textDim);
        addAndMakeVisible (k.label);
    }
    bandKnobs[1].slider.getProperties().set ("bipolar", true);
    bandKnobs[2].slider.setTooltip ("Q (width): scroll over a node on the graph to change it too");
    selectBand (1);

    // ---- the two pages: 1 = the synth, 2 = REYNOLDS (with the wind tunnel) and γ, large
    const char* tabNames[numPages] = { "1  SYNTH", "2  REYNOLDS + \xce\xb3", "3  STRING THEORY" };
    for (int i = 0; i < numPages; ++i)
    {
        auto& t = pageTabs[(size_t) i];
        t.setButtonText (juce::String::fromUTF8 (tabNames[i]));
        t.setColour (juce::TextButton::buttonOnColourId, VoidColours::text);
        t.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        t.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < numPages - 1 ? juce::Button::ConnectedOnRight : 0));
        t.setTooltip (i == 0 ? "Page 1: the synth" : i == 1 ? "Page 2: the REYNOLDS section with its wind tunnel, and the Lorentz boost"
                                                         : "Page 3: STRING THEORY, a closed string on curled-up dimensions");
        t.onClick = [this, i] { setPage (i + 1); };
        addAndMakeVisible (t);
    }
    setPage ((int) processor.apvts.state.getProperty ("editorPage", 1));

    // resizable, keeping the shape: from half to twice the design size, and the corner can be dragged
    setResizable (true, true);
    setResizeLimits (editorWidth / 2, editorHeight / 2, editorWidth * 2, editorHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) editorWidth / (double) editorHeight);
    const double scale = juce::jlimit (0.5, 2.0, (double) processor.apvts.state.getProperty ("editorScale", 1.0));
    setSize (juce::roundToInt (editorWidth * scale), juce::roundToInt (editorHeight * scale));
    sizeRestored = true;
}

// which page a panel is on
int SynthEditor::pageOf (int id)
{
    return id == reynolds || id == tunnel || id == lorentz ? 2 : id == strings ? 3 : 1;
}

// show one page: its panels' controls appear, the other page's hide; the header (presets, tabs) stays
void SynthEditor::setPage (int newPage)
{
    page = juce::jlimit (1, numPages, newPage);
    processor.apvts.state.setProperty ("editorPage", page, nullptr);
    std::map<juce::Component*, int> onPage { { flowGraph.get(), 2 }, { windTunnel.get(), 2 }, { boostView.get(), 2 }, { &reynoldsOn, 2 }, { &lorentzOn, 2 },
                                             { stringView.get(), 3 }, { &stringOn, 3 } };
    for (auto& k : knobs)
        if (pageOf (k->panel) != 1) { onPage[&k->slider] = pageOf (k->panel); onPage[&k->label] = pageOf (k->panel); }
    std::set<juce::Component*> header { &presetBox, &prevPreset, &nextPreset, resizableCorner.get() };
    for (auto& t : pageTabs) header.insert (&t);
    for (auto* c : getChildren())
        if (header.count (c) == 0)
        {
            const auto it = onPage.find (c);
            c->setVisible ((it == onPage.end() ? 1 : it->second) == page);
        }
    for (int i = 0; i < numPages; ++i)
        pageTabs[(size_t) i].setToggleState (page == i + 1, juce::dontSendNotification);
    repaint();
}

// repaint one panel (its bounds are at the design size; the window may be scaled)
void SynthEditor::repaintPanel (int id)
{
    const float scale = (float) getWidth() / (float) editorWidth;
    repaint (panels[(size_t) id].bounds.toFloat().transformedBy (juce::AffineTransform::scale (scale)).getSmallestIntegerContainer().expanded (2));
}

SynthEditor::~SynthEditor()
{
    processor.apvts.state.removeListener (this);
    setLookAndFeel (nullptr);
}

// (may be called from any thread: the menu is updated later, on the message thread)
void SynthEditor::valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier& property)
{
    if (property.toString() == "presetIndex")
        triggerAsyncUpdate();
}

void SynthEditor::valueTreeRedirected (juce::ValueTree&)   // the host loaded a whole new state
{
    triggerAsyncUpdate();
}

void SynthEditor::handleAsyncUpdate()
{
    const int saved = (int) processor.apvts.state.getProperty ("presetIndex", -1);
    if (saved >= 0 && saved < Presets::numPresets)
        presetBox.setSelectedId (saved + 1, juce::dontSendNotification);
    else
        presetBox.setSelectedId (0, juce::dontSendNotification);
}

void SynthEditor::styleKnob (Knob& k, juce::Colour colour)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, cell, 15);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
    k.slider.setColour (juce::Slider::textBoxTextColourId, VoidColours::text);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    k.label.setColour (juce::Label::textColourId, VoidColours::textDim);
}

void SynthEditor::addKnob (const juce::String& paramId, const juce::String& label, PanelId panel, bool bipolar)
{
    auto k = std::make_unique<Knob>();
    k->panel = panel;
    styleKnob (*k, panels[(size_t) panel].colour);
    k->label.setText (label, juce::dontSendNotification);
    if (bipolar)
        k->slider.getProperties().set ("bipolar", true);

    auto* param = processor.apvts.getParameter (paramId);
    jassert (param != nullptr);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, paramId, k->slider);
    if (param != nullptr)
    {
        // double-click a knob to put it back to its default
        k->slider.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
        k->slider.setTooltip (param->getName (64));
    }

    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    knobs.push_back (std::move (k));
}

// ---- sampler: choosing and dropping files

juce::StringArray SynthEditor::audioFilesIn (const juce::StringArray& filesOrFolders)
{
    const juce::String patterns = "*.wav;*.wave;*.aif;*.aiff;*.flac;*.ogg";
    juce::StringArray out;
    for (const auto& path : filesOrFolders)
    {
        const juce::File f (path);
        if (f.isDirectory())   // a folder: its audio files (and those of its subfolders)
        {
            for (const auto& entry : juce::RangedDirectoryIterator (f, true, patterns, juce::File::findFiles))
                if (out.size() < Sampler::maxFiles)
                    out.add (entry.getFile().getFullPathName());
        }
        else if (f.hasFileExtension ("wav;wave;aif;aiff;flac;ogg"))
            out.add (f.getFullPathName());
    }
    out.sortNatural();   // "Piano C2, C3 ... C10" in a sensible order
    return out;
}

bool SynthEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& path : files)
        if (juce::File (path).isDirectory() || juce::File (path).hasFileExtension ("wav;wave;aif;aiff;flac;ogg"))
            return true;
    return false;
}

void SynthEditor::filesDropped (const juce::StringArray& files, int, int)
{
    loadIntoSampler (audioFilesIn (files));
}

void SynthEditor::loadIntoSampler (const juce::StringArray& files)
{
    if (files.isEmpty()) return;
    processor.loadSamples (files);
    if (auto* on = processor.apvts.getParameter ("smp_on"); on != nullptr && on->getValue() < 0.5f)
    {
        on->beginChangeGesture();
        on->setValueNotifyingHost (1.0f);   // loading samples means you want to hear them
        on->endChangeGesture();
    }
}

void SynthEditor::chooseSampleFiles()
{
    const auto paths = processor.getSamplePaths();
    const auto start = paths.isEmpty() ? juce::File::getSpecialLocation (juce::File::userMusicDirectory) : juce::File (paths[0]).getParentDirectory();
    chooser = std::make_unique<juce::FileChooser> ("Load samples (choose several to spread them over the keyboard)", start,
                                                   "*.wav;*.wave;*.aif;*.aiff;*.flac;*.ogg");
    juce::Component::SafePointer<SynthEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr) return;
                              juce::StringArray files;
                              for (const auto& f : fc.getResults()) files.add (f.getFullPathName());
                              safe->loadIntoSampler (audioFilesIn (files));
                          });
}

// The REYNOLDS panel takes the regime's colour: its title, knobs and ON button
void SynthEditor::setRegime (Reynolds::Regime r)
{
    const auto c = FlowGraph::colourOf (r);
    panels[(size_t) reynolds].colour = c;
    panels[(size_t) tunnel].colour = c;
    repaintPanel (tunnel);
    for (auto& k : knobs)
        if (k->panel == reynolds)
        {
            k->slider.setColour (juce::Slider::rotarySliderFillColourId, c);
            k->slider.repaint();
        }
    reynoldsOn.setColour (juce::TextButton::buttonOnColourId, c);
    repaintPanel (reynolds);
}

// The γ panel takes the colour of the shift: blue coming closer, red going away
void SynthEditor::setShift (Lorentz::Shift sh)
{
    const auto c = BoostView::colourOf (sh);
    panels[(size_t) lorentz].colour = c;
    for (auto& k : knobs)
        if (k->panel == lorentz)
        {
            k->slider.setColour (juce::Slider::rotarySliderFillColourId, c);
            k->slider.repaint();
        }
    lorentzOn.setColour (juce::TextButton::buttonOnColourId, c);
    repaintPanel (lorentz);
}

void SynthEditor::choosePreset (int index)
{
    if (index >= 0 && index < Presets::numPresets)
        Presets::apply (processor.apvts, index);
}

void SynthEditor::stepPreset (int delta)
{
    const int current = presetBox.getSelectedId() - 1;   // -1 when nothing chosen yet
    const int next = current < 0 ? (delta > 0 ? 0 : Presets::numPresets - 1)
                                 : (current + delta + Presets::numPresets) % Presets::numPresets;
    presetBox.setSelectedId (next + 1, juce::sendNotificationSync);
}

// Point the three band knobs at one EQ band (called when a node or band button is picked)
void SynthEditor::selectBand (int band)
{
    selectedBand = juce::jlimit (0, VoidEq::numBands - 1, band);
    bandButtons[(size_t) selectedBand].setToggleState (true, juce::dontSendNotification);
    bandLabel.setText ("BAND " + juce::String (selectedBand + 1) + "  " + VoidEq::typeName[(int) VoidEq::bandType[selectedBand]],
                       juce::dontSendNotification);
    bandLabel.setColour (juce::Label::textColourId, EqGraph::bandColour (selectedBand));

    const char* keys[3] = { "freq", "gain", "q" };
    for (size_t i = 0; i < bandKnobs.size(); ++i)
    {
        auto& k = bandKnobs[i];
        k.attachment.reset();
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.apvts, VoidEq::paramId (selectedBand, keys[i]), k.slider);
        k.slider.setColour (juce::Slider::rotarySliderFillColourId, EqGraph::bandColour (selectedBand));
        k.slider.repaint();
    }
    if (eqGraph.getSelectedBand() != selectedBand)
        eqGraph.selectBand (selectedBand);
}

// FLAT: every band back to 0 dB (frequencies and Q are kept)
void SynthEditor::flattenEq()
{
    for (int b = 0; b < VoidEq::numBands; ++b)
        if (auto* p = processor.apvts.getParameter (VoidEq::paramId (b, "gain")))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (0.0f));
            p->endChangeGesture();
        }
}

void SynthEditor::paint (juce::Graphics& g)
{
    g.fillAll (VoidColours::background);
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) editorWidth));   // drawn at the design size

    // ---- name, top left
    g.setColour (VoidColours::text);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("#07654", margin + 2, 8, 112, 34, juce::Justification::centredLeft, false);
    g.setColour (VoidColours::textDim);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText ("v2", margin + 106, 17, 40, 22, juce::Justification::centredLeft, false);
    g.setColour (VoidColours::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("BY  V/O/I/D", margin + 4, 40, 240, 14, juce::Justification::centredLeft, false);

    // ---- panels (of the page on show)
    for (size_t id = 0; id < panels.size(); ++id)
    {
        const auto& p = panels[id];
        if (pageOf ((int) id) != page) continue;
        const auto r = p.bounds.toFloat();
        g.setColour (VoidColours::panel.withAlpha (0.85f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (VoidColours::panelOutline);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (p.colour);
        g.fillRect (r.getX() + 8.0f, r.getY() + (float) titleH + 3.0f, 18.0f, 2.0f);
        const auto title = juce::String::fromUTF8 (p.title);
        g.setFont (juce::FontOptions (title.length() == 1 ? 17.0f : 11.0f, juce::Font::bold));   // γ: one letter, drawn larger
        g.drawText (title, p.bounds.getX() + 8, p.bounds.getY() + 4, p.bounds.getWidth() - 50, titleH, juce::Justification::centredLeft, false);
    }

    // ---- INFERNO: the DRIVE panel glows
    if (infernoLit && page == 1)
    {
        const auto r = panels[(size_t) drive].bounds.toFloat();
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (juce::Colour (0xffff4a1c).withAlpha (0.12f * (float) (5 - i)));
            g.drawRoundedRectangle (r.expanded ((float) i * 1.5f), 6.0f + (float) i, 2.0f);
        }
        g.setColour (juce::Colour (0xffff6a3d));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.5f);
    }

    // ---- "#07654" in ASCII, bottom right: hexadecimal on top, binary below (two characters per line)
    if (page != 1) return;
    auto area = nameBox;
    g.setColour (VoidColours::textDim);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain));
    const char* lines[] = { "23 30 37 36 35 34", "00100011 00110000", "00110111 00110110", "00110101 00110100" };
    for (auto* line : lines)
        g.drawText (line, area.removeFromTop (15), juce::Justification::centred);
}

void SynthEditor::resized()
{
    // The window can be resized (keeping its shape): everything is laid out at the design size, 1600 x 860,
    // then drawn scaled to the window. The size is saved with the session.
    static constexpr int W = editorWidth, H = editorHeight;   // static: usable inside the lambdas below without capturing (MSVC)
    const float scale = (float) getWidth() / (float) W;
    for (auto* c : getChildren())
        if (c != resizableCorner.get())   // the corner is placed by JUCE in window pixels
            c->setTransform (juce::AffineTransform::scale (scale));
    if (sizeRestored)
        processor.apvts.state.setProperty ("editorScale", scale, nullptr);

    // ---- header: preset browser, top right
    const int pw = 380, px = W - margin - pw;
    prevPreset.setBounds (px, 16, 30, 28);
    presetBox.setBounds (px + 34, 16, pw - 68, 28);
    nextPreset.setBounds (px + pw - 30, 16, 30, 28);

    // ---- the two rows of panels
    // the panels share the row's whole width, in proportion to their knobs (the knobs spread out to fill it)
    auto placeRow = [this] (std::initializer_list<PanelId> ids, int y)
    {
        int knobsInRow = 0;
        for (auto id : ids) knobsInRow += panels[(size_t) id].numKnobs;
        const int spare = W - 2 * margin - (int) (ids.size() - 1) * gap - (int) ids.size() * 2 * pad;
        const int rowCell = juce::jmax (cell, spare / juce::jmax (1, knobsInRow));
        int x = margin, n = 0;
        for (auto id : ids)
        {
            auto& p = panels[(size_t) id];
            p.cellW = rowCell;
            int w = p.numKnobs * rowCell + 2 * pad;
            if (++n == (int) ids.size()) w = W - margin - x;   // the last one takes the rounding leftover
            p.bounds = { x, y, w, rowH };
            x += w + gap;
        }
    };
    placeRow ({ osc1, osc2, mix, voice }, rowATop);
    placeRow ({ filter, filterEnv, ampEnv, lfo }, rowBTop);
    // third row: the sampler (waveform on the left, its knobs on the right), then DRIVE
    {
        const int driveW = panels[(size_t) drive].numKnobs * cell + 2 * pad;
        panels[(size_t) drive].bounds = { W - margin - driveW, rowCTop, driveW, rowH };
        panels[(size_t) sampler].bounds = { margin, rowCTop, W - 2 * margin - driveW - gap, rowH };
        const auto& db = panels[(size_t) drive].bounds;
        driveOn.setBounds (db.getRight() - pad - 34, db.getY() + 4, 34, 16);
        infernoButton.setBounds (driveOn.getX() - 6 - 74, db.getY() + 4, 74, 16);
        driveTypeButtons->setBounds (db.reduced (pad, 0).withTrimmedTop (titleH + 8).withHeight (buttonRowH));
    }

    // the button row under each panel's title
    auto buttonRow = [this] (PanelId id)
    {
        return panels[(size_t) id].bounds.reduced (pad, 0).withTrimmedTop (titleH + 8).withHeight (buttonRowH);
    };
    for (int o = 0; o < 2; ++o)
    {
        const auto id = o == 0 ? osc1 : osc2;
        oscWave[o]->setBounds (buttonRow (id));
        const auto& b = panels[(size_t) id].bounds;
        oscOn[o].setBounds (b.getRight() - pad - 34, b.getY() + 4, 34, 16);
    }
    mixHint.setBounds (buttonRow (mix));
    voiceModeButtons->setBounds (buttonRow (voice));
    filterTypeButtons->setBounds (buttonRow (filter));
    filterEnvView->setBounds (buttonRow (filterEnv));
    ampEnvView->setBounds (buttonRow (ampEnv));
    lfoWaveButtons->setBounds (buttonRow (lfo));

    {
        const auto& b = panels[(size_t) sampler].bounds;
        samplerOn.setBounds (b.getRight() - pad - 34, b.getY() + 4, 34, 16);
        const int knobsW = 8 * cell;
        const int knobsX = b.getRight() - pad - knobsW;
        auto row = juce::Rectangle<int> (knobsX, b.getY() + titleH + 8, knobsW, buttonRowH);
        keyTrackButton.setBounds (row.removeFromRight (2 * cell - 4));
        row.removeFromRight (8);
        loopModeButtons->setBounds (row);
        auto left = juce::Rectangle<int> (b.getX() + pad, b.getY() + titleH + 8, knobsX - 14 - (b.getX() + pad), b.getHeight() - titleH - 14);
        auto top = left.removeFromTop (buttonRowH);
        loadButton.setBounds (top.removeFromLeft (80));
        top.removeFromLeft (6);
        clearButton.setBounds (top.removeFromLeft (60));
        left.removeFromTop (6);
        sampleView->setBounds (left);
    }

    // ---- page tabs, in the header
    pageTabs[0].setBounds (300, 16, 110, 28);
    pageTabs[1].setBounds (pageTabs[0].getRight(), 16, 150, 28);
    pageTabs[2].setBounds (pageTabs[1].getRight(), 16, 150, 28);

    // ---- page 1, bottom: EQ on the left, then FOURIER (GOD FREQUENCY under it), and master on the right
    const int masterW = 220;
    auto& mp = panels[(size_t) master];
    mp.bounds = { W - margin - masterW, bottomTop, masterW, H - margin - bottomTop };
    const int columnW = 438;
    auto& fp = panels[(size_t) fourier];
    constexpr int topH = 233;
    fp.bounds = { mp.bounds.getX() - gap - columnW, bottomTop, columnW, topH };
    fourierView->setBounds (fp.bounds.reduced (pad).withTrimmedTop (titleH + 8));
    auto& gp = panels[(size_t) god];
    gp.bounds = { fp.bounds.getX(), fp.bounds.getBottom() + gap, columnW, mp.bounds.getBottom() - fp.bounds.getBottom() - gap };
    tune432.setBounds (gp.bounds.getRight() - pad - 38, gp.bounds.getY() + 4, 38, 16);
    tune440.setBounds (tune432.getX() - 4 - 38, gp.bounds.getY() + 4, 38, 16);
    tune440.setConnectedEdges (juce::Button::ConnectedOnRight);
    tune432.setConnectedEdges (juce::Button::ConnectedOnLeft);
    cymatics->setBounds (gp.bounds.reduced (pad).withTrimmedTop (titleH + 6).withTrimmedLeft (3 * cell + 6));

    // ---- page 2: REYNOLDS (WIND TUNNEL under it) on the left, γ on the right, both large
    const int halfW = (W - 2 * margin - gap) / 2, pageTop = rowATop, pageBottom = H - margin;
    auto& rp = panels[(size_t) reynolds];
    rp.bounds = { margin, pageTop, halfW, 390 };
    reynoldsOn.setBounds (rp.bounds.getRight() - pad - 34, rp.bounds.getY() + 4, 34, 16);
    flowGraph->setBounds (rp.bounds.reduced (pad).withTrimmedTop (titleH + 8 + bigKnobH + 6));
    auto& tp = panels[(size_t) tunnel];
    tp.bounds = { margin, rp.bounds.getBottom() + gap, halfW, pageBottom - rp.bounds.getBottom() - gap };
    windTunnel->setBounds (tp.bounds.reduced (pad).withTrimmedTop (titleH + 4));
    auto& lp = panels[(size_t) lorentz];
    lp.bounds = { rp.bounds.getRight() + gap, pageTop, W - margin - (rp.bounds.getRight() + gap), pageBottom - pageTop };
    lorentzOn.setBounds (lp.bounds.getRight() - pad - 34, lp.bounds.getY() + 4, 34, 16);
    boostView->setBounds (lp.bounds.reduced (pad).withTrimmedTop (titleH + 8 + bigKnobH + 6));

    // ---- page 3: STRING THEORY, the whole page
    auto& sp = panels[(size_t) strings];
    sp.bounds = { margin, pageTop, W - 2 * margin, pageBottom - pageTop };
    stringOn.setBounds (sp.bounds.getRight() - pad - 34, sp.bounds.getY() + 4, 34, 16);
    stringView->setBounds (sp.bounds.reduced (pad + 4).withTrimmedTop (titleH + 8 + bigKnobH + 6));

    // ---- knobs, in their panels, left to right
    std::array<int, numPanels> used {};
    for (auto& k : knobs)
    {
        const auto& p = panels[(size_t) k->panel];
        if (k->panel == master)
        {
            auto r = p.bounds.reduced (pad).withTrimmedTop (titleH + 6);
            auto knobArea = r.removeFromTop (128).withSizeKeepingCentre (120, 128);
            k->label.setBounds (knobArea.removeFromTop (14));
            k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
            k->slider.setBounds (knobArea);
            nameBox = r.withTrimmedTop (4).withHeight (62);
            // the emblem: far right of the MASTER title, beside the knob
            logo.setBounds (p.bounds.getRight() - pad - 56, p.bounds.getY() + 4, 56, 93);
            continue;
        }
        if (k->panel == reynolds || k->panel == lorentz || k->panel == god || k->panel == strings)   // no button row: the knobs right under the title, the graph under them
        {
            const int i = used[(size_t) k->panel]++;
            const bool big = k->panel != god;   // page 2: larger knobs
            const int w = big ? bigKnobW : cell;
            auto r = juce::Rectangle<int> (p.bounds.getX() + pad + i * w, p.bounds.getY() + titleH + 8, w, big ? bigKnobH : 88);
            k->label.setBounds (r.removeFromTop (13));
            k->slider.setBounds (r);
            continue;
        }
        const int i = used[(size_t) k->panel]++;
        const int x0 = k->panel == sampler ? p.bounds.getRight() - pad - p.numKnobs * p.cellW : p.bounds.getX() + pad;   // sampler knobs sit on the right
        auto r = juce::Rectangle<int> (x0 + i * p.cellW, p.bounds.getY() + titleH + 8 + buttonRowH + 6,
                                       p.cellW, rowH - (titleH + 8 + buttonRowH + 6) - 4);
        k->label.setBounds (r.removeFromTop (13));
        k->slider.setBounds (r);
    }

    // ---- output EQ: graph with the band strip under it
    auto body = juce::Rectangle<int> (margin, bottomTop, fp.bounds.getX() - gap - margin, H - margin - bottomTop);
    auto strip = body.removeFromBottom (54);
    eqGraph.setBounds (body.withTrimmedBottom (4));
    auto row = strip.withTrimmedTop (14).withHeight (28);
    eqOnButton.setBounds (row.removeFromLeft (42));
    row.removeFromLeft (4);
    eqFlatButton.setBounds (row.removeFromLeft (48));
    row.removeFromLeft (8);
    for (auto& bb : bandButtons) { bb.setBounds (row.removeFromLeft (27)); row.removeFromLeft (2); }
    row.removeFromLeft (6);
    bandLabel.setBounds (row.removeFromLeft (84));
    const int knobCellW = row.getWidth() / (int) bandKnobs.size();
    for (auto& k : bandKnobs)
    {
        auto c = strip.withX (row.getX()).withWidth (knobCellW);
        row.removeFromLeft (knobCellW);
        k.label.setBounds (c.removeFromTop (14).withTrimmedLeft (6));
        k.slider.setBounds (c);
    }
}
