#include "PluginEditor.h"

namespace
{
    const juce::Colour gold   { 0xfff2e2a6 }, sky { 0xff8fb8e0 }, jade { 0xff7cc9a0 }, violet { 0xffb48ee0 },
                       amber  { 0xffd08a5a }, sand { 0xffe0b25a }, teal { 0xff3fa7b5 }, rose { 0xffe07ab0 },
                       silver { 0xffe4e6ea };

    constexpr int margin = 13, cell = 58, pad = 6, gap = 8, titleH = 18, buttonRowH = 20;
    constexpr int rowATop = 62, rowBTop = 206, rowH = 136, bottomTop = 350;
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
                 { "AMP ENVELOPE", teal, 4, {} }, { "LFO", rose, 5, {} }, { "MASTER", silver, 1, {} } } };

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

    // ---- master
    addKnob ("master_volume", "VOLUME", PanelId::master);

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
        k.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 66, 18);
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

    setSize (editorWidth, editorHeight);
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
    g.setGradientFill (juce::ColourGradient (VoidColours::background1, 0.0f, 0.0f,
                                             VoidColours::background2, 0.0f, (float) getHeight(), false));
    g.fillAll();

    // ---- name, top left
    g.setColour (VoidColours::text);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("#07654", margin + 2, 8, 160, 34, juce::Justification::centredLeft, false);
    g.setColour (VoidColours::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("SYNTHESIZER  BY  V/O/I/D", margin + 4, 40, 240, 14, juce::Justification::centredLeft, false);

    // ---- panels
    for (const auto& p : panels)
    {
        const auto r = p.bounds.toFloat();
        g.setColour (VoidColours::panel.withAlpha (0.85f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (VoidColours::panelOutline);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (p.colour);
        g.fillRect (r.getX() + 8.0f, r.getY() + (float) titleH + 3.0f, 18.0f, 2.0f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (p.title, p.bounds.getX() + 8, p.bounds.getY() + 4, p.bounds.getWidth() - 50, titleH, juce::Justification::centredLeft, false);
    }

    // ---- "#07654" in ASCII, bottom right: hexadecimal on top, binary below (two characters per line)
    auto area = nameBox;
    g.setColour (VoidColours::textDim);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain));
    const char* lines[] = { "23 30 37 36 35 34", "00100011 00110000", "00110111 00110110", "00110101 00110100" };
    for (auto* line : lines)
        g.drawText (line, area.removeFromTop (15), juce::Justification::centred);
}

void SynthEditor::resized()
{
    // ---- header: preset browser, top right
    const int pw = 380, px = getWidth() - margin - pw;
    prevPreset.setBounds (px, 16, 30, 28);
    presetBox.setBounds (px + 34, 16, pw - 68, 28);
    nextPreset.setBounds (px + pw - 30, 16, 30, 28);

    // ---- the two rows of panels
    auto placeRow = [this] (std::initializer_list<PanelId> ids, int y)
    {
        int x = margin;
        for (auto id : ids)
        {
            auto& p = panels[(size_t) id];
            const int w = p.numKnobs * cell + 2 * pad;
            p.bounds = { x, y, w, rowH };
            x += w + gap;
        }
    };
    placeRow ({ osc1, osc2, mix, voice }, rowATop);
    placeRow ({ filter, filterEnv, ampEnv, lfo }, rowBTop);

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

    // ---- bottom: EQ on the left, master on the right
    const int masterW = 220;
    auto& mp = panels[(size_t) master];
    mp.bounds = { getWidth() - margin - masterW, bottomTop, masterW, getHeight() - margin - bottomTop };

    // ---- knobs, in their panels, left to right
    std::array<int, numPanels> used {};
    for (auto& k : knobs)
    {
        const auto& p = panels[(size_t) k->panel];
        if (k->panel == master)
        {
            auto r = p.bounds.reduced (pad).withTrimmedTop (titleH + 6);
            auto knobArea = r.removeFromTop (150).withSizeKeepingCentre (130, 150);
            k->label.setBounds (knobArea.removeFromTop (14));
            k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
            k->slider.setBounds (knobArea);
            nameBox = r.withTrimmedTop (8).withHeight (64);
            continue;
        }
        const int i = used[(size_t) k->panel]++;
        auto r = juce::Rectangle<int> (p.bounds.getX() + pad + i * cell, p.bounds.getY() + titleH + 8 + buttonRowH + 6,
                                       cell, rowH - (titleH + 8 + buttonRowH + 6) - 4);
        k->label.setBounds (r.removeFromTop (13));
        k->slider.setBounds (r);
    }

    // ---- output EQ: graph with the band strip under it
    auto body = juce::Rectangle<int> (margin, bottomTop, getWidth() - 2 * margin - masterW - gap, getHeight() - margin - bottomTop);
    auto strip = body.removeFromBottom (54);
    eqGraph.setBounds (body.withTrimmedBottom (4));
    auto row = strip.withTrimmedTop (14).withHeight (28);
    eqOnButton.setBounds (row.removeFromLeft (44));
    row.removeFromLeft (6);
    eqFlatButton.setBounds (row.removeFromLeft (52));
    row.removeFromLeft (14);
    for (auto& bb : bandButtons) { bb.setBounds (row.removeFromLeft (28)); row.removeFromLeft (4); }
    row.removeFromLeft (8);
    bandLabel.setBounds (row.removeFromLeft (128));
    const int knobCellW = row.getWidth() / (int) bandKnobs.size();
    for (auto& k : bandKnobs)
    {
        auto c = strip.withX (row.getX()).withWidth (knobCellW);
        row.removeFromLeft (knobCellW);
        k.label.setBounds (c.removeFromTop (14).withTrimmedLeft (6));
        k.slider.setBounds (c);
    }
}
