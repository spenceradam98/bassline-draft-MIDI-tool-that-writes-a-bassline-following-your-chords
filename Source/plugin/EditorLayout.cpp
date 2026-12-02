// Editor layout, painting, preset menu and file dialogs.
#include "PluginEditor.h"

namespace bld
{

namespace
{
    void frame (juce::Graphics& g, juce::Rectangle<int> r, const Theme& t, const juce::String& title)
    {
        g.setColour (t.panel);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (t.edge);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.0f, 1.0f);
        g.setColour (t.accent2);
        g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
        g.drawText (title.toUpperCase(), r.reduced (12, 6).removeFromTop (14), juce::Justification::topLeft);
    }
}

void BasslineEditor::paint (juce::Graphics& g)
{
    const auto& t = theme();
    g.fillAll (t.bg);

    auto h = headerArea;
    g.setColour (t.text);
    g.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
    g.drawText ("BASSLINE DRAFT", h.removeFromLeft (230).withTrimmedLeft (16), juce::Justification::centredLeft);
    // output activity light
    auto led = juce::Rectangle<float> (232.0f, (float) headerArea.getCentreY() - 5.0f, 10.0f, 10.0f);
    g.setColour (t.cellOff);
    g.fillEllipse (led);
    g.setColour (t.accent.withAlpha (juce::jlimit (0.0f, 1.0f, glow)));
    g.fillEllipse (led);

    frame (g, chordArea, t, "Chord");
    frame (g, styleArea, t, "Style");
    frame (g, feelArea, t, "Feel");
    frame (g, pitchArea, t, "Pitch");
    frame (g, playArea, t, "Play");
    frame (g, clipArea, t, "Clip");
}

void BasslineEditor::layoutChoice (Choice& c, juce::Rectangle<int> r)
{
    c.label.setBounds (r.removeFromLeft (84));
    c.box.setBounds (r.reduced (0, 2));
}

void BasslineEditor::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    headerArea = r.removeFromTop (44);
    {
        auto h = headerArea;
        h.removeFromLeft (256);
        enableBtn.setBounds (h.removeFromLeft (52).reduced (0, 8));
        h.removeFromLeft (16);
        prevBtn.setBounds (h.removeFromLeft (28).reduced (0, 8));
        presetBox.setBounds (h.removeFromLeft (240).reduced (4, 8));
        nextBtn.setBounds (h.removeFromLeft (28).reduced (0, 8));
        h.removeFromLeft (6);
        saveBtn.setBounds (h.removeFromLeft (56).reduced (0, 8));
        themeBox.setBounds (h.removeFromRight (160).reduced (0, 8));
    }
    r.removeFromTop (6);

    auto top = r.removeFromTop (300);
    chordArea = top.removeFromLeft (260);
    top.removeFromLeft (10);
    styleArea = top;
    {
        auto c = chordArea.reduced (14, 10);
        c.removeFromTop (18);
        chordPanel.setBounds (c.removeFromTop (136));
        c.removeFromTop (8);
        layoutChoice (*choices["octave"], c.removeFromTop (28));
        c.removeFromTop (4);
        layoutChoice (*choices["rootSource"], c.removeFromTop (28));
        c.removeFromTop (4);
        layoutChoice (*choices["demo"], c.removeFromTop (28));
    }
    {
        auto s = styleArea.reduced (14, 10);
        auto row = s.removeFromTop (18);
        styleInfo.setBounds (row.removeFromRight (240));
        s.removeFromTop (4);
        auto buttons = s.removeFromTop (34);
        const int bw = buttons.getWidth() / juce::jmax (1, styleButtons.size());
        for (auto* b : styleButtons) b->setBounds (buttons.removeFromLeft (bw).reduced (3, 2));
        s.removeFromTop (8);
        pattern.setBounds (s);
    }

    r.removeFromTop (10);
    auto mid = r.removeFromTop (130);
    feelArea = mid;
    {
        auto f = feelArea.reduced (14, 10);
        f.removeFromTop (16);
        const char* ids[] = { "octaveJumps", "rests", "variation", "gate", "swing", "velocity", "accent", "humanise" };
        const int kw = f.getWidth() / 8;
        for (auto* id : ids)
        {
            auto cell = f.removeFromLeft (kw);
            auto& k = *knobs[id];
            k.label.setBounds (cell.removeFromBottom (16));
            k.slider.setBounds (cell.reduced (8, 0));
        }
    }

    r.removeFromTop (10);
    auto bottom = r;
    pitchArea = bottom.removeFromLeft (300);
    bottom.removeFromLeft (10);
    playArea = bottom.removeFromLeft (300);
    bottom.removeFromLeft (10);
    clipArea = bottom;
    {
        auto p = pitchArea.reduced (14, 10);
        p.removeFromTop (18);
        for (auto* id : { "scale", "scaleRoot", "grid", "phrase" })
        {
            layoutChoice (*choices[id], p.removeFromTop (28));
            p.removeFromTop (3);
        }
    }
    {
        auto p = playArea.reduced (14, 10);
        p.removeFromTop (18);
        auto left = p.removeFromLeft (p.getWidth() / 2);
        for (auto* id : { "glide", "hold", "through" })
            toggles[id]->button.setBounds (left.removeFromTop (26));
        for (auto* id : { "sync", "preview" })
            toggles[id]->button.setBounds (p.removeFromTop (26));
        auto ch = p.removeFromTop (28);
        channelLabel.setBounds (ch.removeFromLeft (70));
        channelSlider.setBounds (ch.reduced (0, 2));
        auto rest = playArea.reduced (14, 10);
        rest.removeFromTop (18 + 26 * 3 + 6);
        bpmLabel.setBounds (rest.removeFromTop (16));
        bpmSlider.setBounds (rest.removeFromTop (22));
    }
    {
        auto c = clipArea.reduced (14, 10);
        c.removeFromTop (18);
        auto right = c.removeFromRight (120);
        clipBarsBox.setBounds (right.removeFromTop (28).reduced (0, 2));
        right.removeFromTop (4);
        saveMidiBtn.setBounds (right.removeFromTop (28).reduced (0, 2));
        right.removeFromTop (8);
        seedBtn.setBounds (right.removeFromTop (28).reduced (0, 2));
        seedLabel.setBounds (right.removeFromTop (18));
        c.removeFromRight (10);
        dragClip.setBounds (c);
    }
}

// ---- presets ----------------------------------------------------------------------------------

void BasslineEditor::rebuildPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    presetIds.clear();
    const auto& fp = factoryPresets();
    std::string lastCat;
    for (int i = 0; i < (int) fp.size(); ++i)
    {
        if (fp[(size_t) i].category != lastCat)
        {
            lastCat = fp[(size_t) i].category;
            presetBox.addSectionHeading (lastCat);
        }
        presetBox.addItem (fp[(size_t) i].name, i + 1);
        presetIds.push_back (i + 1);
    }
    userFiles = proc.userPresetFiles();
    if (! userFiles.isEmpty())
    {
        presetBox.addSectionHeading ("User");
        for (int i = 0; i < userFiles.size(); ++i)
        {
            presetBox.addItem (userFiles[i].getFileNameWithoutExtension(), 1000 + i);
            presetIds.push_back (1000 + i);
        }
    }
    presetBox.setText (proc.presetName, juce::dontSendNotification);
}

void BasslineEditor::presetChosen()
{
    const int id = presetBox.getSelectedId();
    if (id <= 0) return;
    if (id >= 1000)
    {
        if (juce::isPositiveAndBelow (id - 1000, userFiles.size())) proc.loadPresetFile (userFiles[id - 1000]);
    }
    else
        proc.setCurrentProgram (id - 1);
    refreshNow();
}

void BasslineEditor::stepPreset (int delta)
{
    if (presetIds.empty()) return;
    auto it = std::find (presetIds.begin(), presetIds.end(), presetBox.getSelectedId());
    int idx = it == presetIds.end() ? (delta > 0 ? -1 : 0) : (int) (it - presetIds.begin());
    idx = (idx + delta + (int) presetIds.size()) % (int) presetIds.size();
    presetBox.setSelectedId (presetIds[(size_t) idx], juce::sendNotificationSync);
}

void BasslineEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name for this preset:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presetName);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<BasslineEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result) {
        if (result == 1 && safe != nullptr)
        {
            safe->proc.saveUserPreset (w->getTextEditorContents ("name"));
            safe->rebuildPresetMenu();
        }
    }), true);
}

void BasslineEditor::saveMidiFile()
{
    const auto f = proc.exportClip (clipBars());
    chooser = std::make_unique<juce::FileChooser> ("Save MIDI clip",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (f.getFileName()), "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [f] (const juce::FileChooser& fc) {
                              auto dest = fc.getResult();
                              if (dest != juce::File()) f.copyFileTo (dest.withFileExtension ("mid"));
                          });
}

} // namespace bld
