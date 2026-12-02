// The main editor window: controls, layout, presets, themes.
#include "PluginEditor.h"

namespace bld
{

BasslineEditor::Knob& BasslineEditor::knob (const char* id, const juce::String& label)
{
    auto k = std::make_unique<Knob>();
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
    k->label.setText (label, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::Font (juce::FontOptions (11.5f)));
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.params, id, k->slider);
    auto& ref = *k;
    knobs[id] = std::move (k);
    return ref;
}

BasslineEditor::Choice& BasslineEditor::choice (const char* id, const juce::String& label)
{
    auto c = std::make_unique<Choice>();
    if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (id)))
        c->box.addItemList (prm->choices, 1);
    c->label.setText (label, juce::dontSendNotification);
    c->label.setFont (juce::Font (juce::FontOptions (11.5f)));
    addAndMakeVisible (c->box);
    addAndMakeVisible (c->label);
    c->att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.params, id, c->box);
    auto& ref = *c;
    choices[id] = std::move (c);
    return ref;
}

BasslineEditor::Toggle& BasslineEditor::toggle (const char* id, const juce::String& label)
{
    auto t = std::make_unique<Toggle>();
    t->button.setButtonText (label);
    addAndMakeVisible (t->button);
    t->att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.params, id, t->button);
    auto& ref = *t;
    toggles[id] = std::move (t);
    return ref;
}

BasslineEditor::BasslineEditor (BasslineProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (enableBtn);
    enableBtn.setClickingTogglesState (true);
    enableAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.params, "enabled", enableBtn);

    addAndMakeVisible (presetBox);
    presetBox.onChange = [this] { presetChosen(); };
    for (auto* b : { &prevBtn, &nextBtn, &saveBtn }) addAndMakeVisible (*b);
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    saveBtn.onClick = [this] { savePresetDialog(); };

    addAndMakeVisible (themeBox);
    for (int i = 0; i < themes().size(); ++i) themeBox.addItem (themes()[i].name, i + 1);
    themeBox.onChange = [this] { applyTheme (themeBox.getSelectedId() - 1); };

    for (int i = 0; i < (int) styles().size(); ++i)
    {
        auto* b = styleButtons.add (new juce::TextButton (styles()[(size_t) i].name));
        b->setClickingTogglesState (false);
        b->onClick = [this, i] {
            if (auto* prm = proc.params.getParameter ("style"))
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
        };
        addAndMakeVisible (b);
    }
    addAndMakeVisible (styleInfo);
    styleInfo.setFont (juce::Font (juce::FontOptions (11.5f)));
    styleInfo.setJustificationType (juce::Justification::centredRight);

    addAndMakeVisible (pattern);
    addAndMakeVisible (chordPanel);
    addAndMakeVisible (dragClip);

    knob ("octaveJumps", "Octave Jumps");
    knob ("rests", "Rests");
    knob ("variation", "Variation");
    knob ("gate", "Gate");
    knob ("swing", "Swing");
    knob ("velocity", "Velocity");
    knob ("accent", "Accent");
    knob ("humanise", "Humanise");

    choice ("octave", "Octave");
    choice ("rootSource", "Root from");
    choice ("scale", "Scale lock");
    choice ("scaleRoot", "Scale root");
    choice ("grid", "Grid");
    choice ("phrase", "Phrase");
    choice ("demo", "Demo chords");

    toggle ("glide", "Glide");
    toggle ("hold", "Hold chord");
    toggle ("through", "Chords through");
    toggle ("sync", "Host sync");
    toggle ("preview", "Preview synth");

    channelLabel.setText ("Out channel", juce::dontSendNotification);
    channelLabel.setFont (juce::Font (juce::FontOptions (11.5f)));
    addAndMakeVisible (channelLabel);
    addAndMakeVisible (channelSlider);
    channelSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 36, 22);
    channelAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.params, "outChannel", channelSlider);

    bpmLabel.setText ("Tempo when stopped", juce::dontSendNotification);
    bpmLabel.setFont (juce::Font (juce::FontOptions (11.5f)));
    addAndMakeVisible (bpmLabel);
    addAndMakeVisible (bpmSlider);
    bpmSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 18);
    bpmAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.params, "bpm", bpmSlider);

    addAndMakeVisible (seedBtn);
    seedBtn.onClick = [this] { proc.newSeed(); };
    addAndMakeVisible (seedLabel);
    seedLabel.setFont (juce::Font (juce::FontOptions (11.5f)));

    addAndMakeVisible (clipBarsBox);
    clipBarsBox.addItem ("4 bars", 1);
    clipBarsBox.addItem ("8 bars", 2);
    clipBarsBox.setSelectedId (1, juce::dontSendNotification);
    clipBarsBox.onChange = [this] { dragClip.repaint(); };
    addAndMakeVisible (saveMidiBtn);
    saveMidiBtn.onClick = [this] { saveMidiFile(); };

    rebuildPresetMenu();
    applyTheme (proc.themeIndex);
    setSize (W, H);
    refreshNow();
    startTimerHz (30);
}

BasslineEditor::~BasslineEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

Chord BasslineEditor::displayChord (bool& example) const
{
    example = false;
    const Chord c = Chord::unpack (proc.engine().uiChord.load());
    if (c.valid && proc.engine().uiRunning.load()) return c;
    const int held = proc.engine().uiHeldMask.load();
    if (held != 0)
    {
        int lowest = -1;
        for (int pc = 0; pc < 12 && lowest < 0; ++pc) if ((held >> pc) & 1) lowest = 48 + pc;
        return detectChord ((uint16_t) held, lowest);
    }
    example = true;
    return detectChord ((1u << 0) | (1u << 3) | (1u << 7) | (1u << 10), 48);   // Cm7
}

void BasslineEditor::applyTheme (int index)
{
    index = juce::jlimit (0, themes().size() - 1, index);
    proc.themeIndex = index;
    lnf.setTheme (themes()[index]);
    themeBox.setSelectedId (index + 1, juce::dontSendNotification);
    const auto& t = lnf.theme();
    styleInfo.setColour (juce::Label::textColourId, t.dim);
    seedLabel.setColour (juce::Label::textColourId, t.dim);
    for (auto& [id, k] : knobs) k->label.setColour (juce::Label::textColourId, t.dim);
    for (auto& [id, c] : choices) c->label.setColour (juce::Label::textColourId, t.dim);
    channelLabel.setColour (juce::Label::textColourId, t.dim);
    bpmLabel.setColour (juce::Label::textColourId, t.dim);
    sendLookAndFeelChange();
    repaint();
}

void BasslineEditor::syncStyleButtons()
{
    const int st = (int) proc.params.getRawParameterValue ("style")->load();
    for (int i = 0; i < styleButtons.size(); ++i)
        styleButtons[i]->setToggleState (i == st, juce::dontSendNotification);
    styleInfo.setText (juce::String (styles()[(size_t) juce::jlimit (0, (int) styles().size() - 1, st)].genre),
                       juce::dontSendNotification);
}

void BasslineEditor::refreshNow()
{
    syncStyleButtons();
    lastSeed = proc.seed.load();
    seedLabel.setText ("Seed " + juce::String ((juce::int64) lastSeed), juce::dontSendNotification);
    repaint();
}

void BasslineEditor::timerCallback()
{
    syncStyleButtons();
    if (proc.seed.load() != lastSeed)
    {
        lastSeed = proc.seed.load();
        seedLabel.setText ("Seed " + juce::String ((juce::int64) lastSeed), juce::dontSendNotification);
    }
    const int act = proc.outputActivity.load();
    if (act != lastActivity) { lastActivity = act; glow = 1.0f; }
    else glow *= 0.85f;
    pattern.repaint();
    chordPanel.repaint();
    repaint (headerArea);
}

} // namespace bld
