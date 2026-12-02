#include "PluginEditor.h"

namespace bld
{

namespace
{
    bool isNote (Role r) { return r != Role::Rest && r != Role::Tie; }
}

// =============================================================================================
// PatternView

void PatternView::paint (juce::Graphics& g)
{
    const auto& t = editor.theme();
    const auto b = getLocalBounds().toFloat();
    g.setColour (t.bg.withAlpha (0.6f));
    g.fillRoundedRectangle (b, 6.0f);

    const Settings s = editor.proc.currentSettings();
    bool example = false;
    const Chord chord = editor.displayChord (example);
    const long long k = editor.proc.engine().uiStep.load();
    const bool live = k >= 0 && editor.proc.engine().uiRunning.load();
    const long long bar = live ? k / kStepsPerBar : 0;
    const long long firstBar = bar - (bar % 2);
    constexpr int steps = 2 * kStepsPerBar;
    const float cw = b.getWidth() / (float) steps;

    // grid
    for (int i = 0; i < steps; ++i)
    {
        auto col = juce::Rectangle<float> (i * cw, 0, cw, b.getHeight()).reduced (1.0f, 4.0f);
        g.setColour ((i / 4) % 2 == 0 ? t.cellOff.brighter (0.05f) : t.cellOff);
        g.fillRect (col);
    }
    g.setColour (t.edge);
    g.drawVerticalLine ((int) (kStepsPerBar * cw), 2.0f, b.getHeight() - 2.0f);

    const int root = rootPitchFor (s, chord);
    const int lo = root - 14, hi = root + 26;
    auto yFor = [&] (int pitch) {
        const float n = (float) juce::jlimit (lo, hi, pitch) - (float) lo;
        return b.getBottom() - 14.0f - n / (float) (hi - lo) * (b.getHeight() - 34.0f);
    };

    int prev = -1;
    for (int i = 0; i < steps; ++i)
    {
        const long long br = firstBar + i / kStepsPerBar;
        const int st = i % kStepsPerBar;
        const StepNote sn = resolveRole (s, br, st);
        if (! isNote (sn.role)) continue;
        const NoteOut no = resolveNote (s, sn, chord, prev, br, st);
        if (no.pitch < 0) continue;
        prev = no.pitch;
        const int ties = juce::jmin (steps - 1 - i, tieCount (s, br * kStepsPerBar + st));
        const float x = i * cw + 2.0f;
        const float w = (ties + 1) * cw * (sn.ghost ? 0.5f : 1.0f) - 4.0f;
        const float y = yFor (no.pitch);
        auto r = juce::Rectangle<float> (x, y - 6.0f, juce::jmax (4.0f, w), 12.0f);
        auto c = (sn.role == Role::Approach || sn.role == Role::Passing) ? t.accent2 : t.accent;
        if (example) c = c.withSaturation (c.getSaturation() * 0.4f);
        g.setColour (c.withAlpha (sn.ghost ? 0.4f : 0.95f));
        g.fillRoundedRectangle (r, 3.0f);
        if (sn.accent)
        {
            g.setColour (t.text);
            g.drawRoundedRectangle (r, 3.0f, 1.2f);
        }
        if (w > 18.0f || i % 2 == 0)
        {
            g.setColour (t.text.withAlpha (sn.ghost ? 0.5f : 0.9f));
            g.setFont (juce::Font (juce::FontOptions (10.0f)));
            g.drawText (noteName (no.pitch), juce::Rectangle<float> (x - 2.0f, y - 20.0f, 34.0f, 12.0f), juce::Justification::centredLeft);
        }
    }

    if (live)
    {
        const int pos = (int) (k - firstBar * kStepsPerBar);
        if (pos >= 0 && pos < steps)
        {
            g.setColour (t.playhead.withAlpha (0.8f));
            g.fillRect (juce::Rectangle<float> (pos * cw, 2.0f, 2.0f, b.getHeight() - 4.0f));
        }
    }
    g.setColour (t.dim);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText (example ? "Preview over " + juce::String (chord.name()) + " (no chord yet)"
                        : "Bars " + juce::String (firstBar % s.phraseBars() + 1) + "-" + juce::String (firstBar % s.phraseBars() + 2)
                              + " of the phrase",
                b.reduced (8.0f, 2.0f), juce::Justification::bottomRight);
}

// =============================================================================================
// ChordPanel

void ChordPanel::paint (juce::Graphics& g)
{
    const auto& t = editor.theme();
    auto b = getLocalBounds();
    bool example = false;
    const Chord chord = editor.displayChord (example);
    const auto& eng = editor.proc.engine();
    const Settings s = editor.proc.currentSettings();
    const int held = eng.uiHeldMask.load();

    g.setColour (example ? t.dim : t.text);
    g.setFont (juce::Font (juce::FontOptions (40.0f, juce::Font::bold)));
    g.drawText (example ? juce::String ("--") : juce::String (chord.name()), b.removeFromTop (50), juce::Justification::centredLeft);

    juce::String status;
    if (held != 0) status = "Following your chords";
    else if (! s.enabled) status = "Off (input passes through)";
    else if (eng.uiRunning.load() && s.hold && s.demo == 0) status = "Holding the last chord";
    else if (s.demo > 0) status = "Demo chords: " + juce::String (demoProgressions()[(size_t) s.demo].name);
    else status = "Waiting for chords: play or route a chord track in";
    g.setColour (t.dim);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText (status, b.removeFromTop (18), juce::Justification::centredLeft);

    b.removeFromTop (8);
    auto keys = b.removeFromTop (30);
    const float kw = keys.getWidth() / 12.0f;
    for (int pc = 0; pc < 12; ++pc)
    {
        auto r = juce::Rectangle<float> (keys.getX() + pc * kw, (float) keys.getY(), kw, (float) keys.getHeight()).reduced (1.5f);
        const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        const bool tone = chord.valid && ! example && ((chord.notes >> pc) & 1);
        const bool isRoot = chord.valid && ! example && chord.root == pc;
        g.setColour (isRoot ? t.accent : tone ? t.accent2.withAlpha (0.8f) : black ? t.bg : t.cellOff.brighter (0.1f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (t.edge);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setColour (isRoot || tone ? t.bg : t.dim);
        g.setFont (juce::Font (juce::FontOptions (9.5f)));
        g.drawText (pitchClassName (pc), r, juce::Justification::centred);
    }
    b.removeFromTop (6);
    g.setColour (t.dim);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    const int last = eng.uiPitch.load();
    g.drawText ("Last bass note: " + (last >= 0 ? juce::String (noteName (last)) : juce::String ("-")),
                b.removeFromTop (16), juce::Justification::centredLeft);
}

// =============================================================================================
// DragClip

void DragClip::paint (juce::Graphics& g)
{
    const auto& t = editor.theme();
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (t.accent.withAlpha (isMouseOver() ? 0.3f : 0.18f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (t.accent);
    const float dash[] = { 5.0f, 4.0f };
    juce::Path p;
    p.addRoundedRectangle (r, 6.0f);
    juce::Path dashed;
    juce::PathStrokeType (1.2f).createDashedStroke (dashed, p, dash, 2);
    g.fillPath (dashed);
    g.setColour (t.text);
    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    g.drawText ("Drag MIDI clip", r.withTrimmedBottom (r.getHeight() * 0.4f), juce::Justification::centredBottom);
    g.setColour (t.dim);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText ("last " + juce::String (editor.clipBars()) + " bars to your DAW", r.withTrimmedTop (r.getHeight() * 0.6f),
                juce::Justification::centredTop);
}

void DragClip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 5) return;
    dragging = true;
    const auto f = editor.proc.exportClip (editor.clipBars());
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

} // namespace bld
