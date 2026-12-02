#pragma once

#include "PluginProcessor.h"
#include "Themes.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <map>

namespace bld
{

class BasslineEditor;

// Two bars of the line as it will play over the current chord, with the playhead.
class PatternView : public juce::Component
{
public:
    explicit PatternView (BasslineEditor& e) : editor (e) {}
    void paint (juce::Graphics&) override;
private:
    BasslineEditor& editor;
};

// The chord being followed, what it is following, and the held notes.
class ChordPanel : public juce::Component
{
public:
    explicit ChordPanel (BasslineEditor& e) : editor (e) {}
    void paint (juce::Graphics&) override;
private:
    BasslineEditor& editor;
};

// Drag this out to the DAW to get the line as a MIDI clip.
class DragClip : public juce::Component
{
public:
    explicit DragClip (BasslineEditor& e) : editor (e) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
private:
    BasslineEditor& editor;
    bool dragging = false;
};

class BasslineEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int W = 1000, H = 690;

    explicit BasslineEditor (BasslineProcessor&);
    ~BasslineEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    BasslineProcessor& proc;
    const Theme& theme() const { return lnf.theme(); }
    Chord displayChord (bool& example) const;   // the chord to draw (an example one when idle)
    int clipBars() const { return clipBarsBox.getSelectedId() == 2 ? 8 : 4; }
    void refreshNow();                           // for snapshots: update everything at once

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
    };

    Knob& knob (const char* id, const juce::String& label);
    Choice& choice (const char* id, const juce::String& label);
    Toggle& toggle (const char* id, const juce::String& label);

    void timerCallback() override;
    void applyTheme (int index);
    void rebuildPresetMenu();
    void presetChosen();
    void stepPreset (int delta);
    void savePresetDialog();
    void saveMidiFile();
    void layoutChoice (Choice& c, juce::Rectangle<int> r);
    void syncStyleButtons();

    BassLookAndFeel lnf;
    std::map<juce::String, std::unique_ptr<Knob>> knobs;
    std::map<juce::String, std::unique_ptr<Choice>> choices;
    std::map<juce::String, std::unique_ptr<Toggle>> toggles;

    juce::ComboBox presetBox, themeBox, clipBarsBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Save" };
    juce::TextButton enableBtn { "ON" }, seedBtn { "New seed" }, saveMidiBtn { "Save .mid" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableAtt;
    juce::OwnedArray<juce::TextButton> styleButtons;
    juce::Slider channelSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::Label channelLabel, seedLabel, styleInfo;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> channelAtt;
    juce::Slider bpmSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bpmAtt;
    juce::Label bpmLabel;

    PatternView pattern { *this };
    ChordPanel chordPanel { *this };
    DragClip dragClip { *this };

    std::vector<int> presetIds;
    juce::Array<juce::File> userFiles;
    std::unique_ptr<juce::FileChooser> chooser;
    int lastActivity = 0;
    float glow = 0.0f;
    uint32_t lastSeed = 0;

    juce::Rectangle<int> headerArea, chordArea, styleArea, patternArea, feelArea, pitchArea, playArea, clipArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BasslineEditor)
};

} // namespace bld
