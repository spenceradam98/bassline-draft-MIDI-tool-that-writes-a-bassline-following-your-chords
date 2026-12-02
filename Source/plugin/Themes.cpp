#include "Themes.h"

namespace bld
{

const juce::Array<Theme>& themes()
{
    using C = juce::Colour;
    static const juce::Array<Theme> t = [] {
        juce::Array<Theme> a;
        const std::initializer_list<Theme> list {
        //       name           bg                panel             edge              text              dim               accent            accent2           cellOff           playhead
        { "Sound System", C (0xff0f1410), C (0xff172019), C (0xff2c3b2e), C (0xffeef3e0), C (0xff8fa38c), C (0xfff2c230), C (0xffe0483c), C (0xff1e2a20), C (0xff7fe07a) },
        { "Garage Night", C (0xff120f1e), C (0xff1c1730), C (0xff342b55), C (0xffefeaff), C (0xff9a90c0), C (0xff38d9f0), C (0xffc86bff), C (0xff241e3d), C (0xffffe36a) },
        { "Jungle Pressure", C (0xff0d0d0d), C (0xff181818), C (0xff333333), C (0xfff4f4f4), C (0xff8d8d8d), C (0xffff3d3d), C (0xffffd23d), C (0xff222222), C (0xff3dff9e) },
        { "Funk Brass",   C (0xff22160e), C (0xff2f2015), C (0xff513823), C (0xfffbead2), C (0xffc0a080), C (0xffff8c2e), C (0xffe8c547), C (0xff3b2a1c), C (0xfffff3dc) },
        { "Paper Sketch", C (0xfff2efe7), C (0xfffbf9f4), C (0xffd4cdbd), C (0xff26231e), C (0xff7d7567), C (0xff2f6fd6), C (0xffd8573a), C (0xffe8e3d7), C (0xff26231e) },
        };
        for (auto& th : list) a.add (th);
        return a;
    }();
    return t;
}

BassLookAndFeel::BassLookAndFeel() { setTheme (themes()[0]); }

void BassLookAndFeel::setTheme (const Theme& t)
{
    current = t;
    setColour (juce::ResizableWindow::backgroundColourId, t.bg);
    setColour (juce::Label::textColourId, t.text);
    setColour (juce::Slider::textBoxTextColourId, t.text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, t.accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, t.edge);
    setColour (juce::Slider::trackColourId, t.accent);
    setColour (juce::Slider::backgroundColourId, t.cellOff);
    setColour (juce::Slider::thumbColourId, t.text);
    setColour (juce::ComboBox::backgroundColourId, t.cellOff);
    setColour (juce::ComboBox::textColourId, t.text);
    setColour (juce::ComboBox::outlineColourId, t.edge);
    setColour (juce::ComboBox::arrowColourId, t.dim);
    setColour (juce::PopupMenu::backgroundColourId, t.panel);
    setColour (juce::PopupMenu::textColourId, t.text);
    setColour (juce::PopupMenu::headerTextColourId, t.accent2);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, t.accent.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, t.text);
    setColour (juce::TextButton::buttonColourId, t.cellOff);
    setColour (juce::TextButton::buttonOnColourId, t.accent);
    setColour (juce::TextButton::textColourOffId, t.text);
    setColour (juce::TextButton::textColourOnId, t.bg);
    setColour (juce::ToggleButton::textColourId, t.text);
    setColour (juce::ToggleButton::tickColourId, t.accent);
    setColour (juce::TextEditor::backgroundColourId, t.cellOff);
    setColour (juce::TextEditor::textColourId, t.text);
    setColour (juce::TextEditor::outlineColourId, t.edge);
    setColour (juce::AlertWindow::backgroundColourId, t.panel);
    setColour (juce::AlertWindow::textColourId, t.text);
    setColour (juce::AlertWindow::outlineColourId, t.edge);
}

juce::Label* BassLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::Font (juce::FontOptions (11.5f)));
    l->setColour (juce::Label::textColourId, current.dim);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}

void BassLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                           float start, float end, juce::Slider&)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, end, true);
    g.setColour (current.edge);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val;
    val.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, angle, true);
    g.setGradientFill (juce::ColourGradient (current.accent, c.x - r, c.y, current.accent2, c.x + r, c.y, false));
    g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (current.panel.brighter (0.08f));
    g.fillEllipse (juce::Rectangle<float> (r * 1.2f, r * 1.2f).withCentre (c));
    juce::Path tick;
    tick.addRoundedRectangle (-1.25f, -r * 0.6f, 2.5f, r * 0.38f, 1.0f);
    g.setColour (current.text);
    g.fillPath (tick, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void BassLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto fill = b.getToggleState() ? current.accent : current.cellOff;
    if (over) fill = fill.brighter (0.12f);
    if (down) fill = fill.darker (0.15f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (b.getToggleState() ? current.accent : current.edge);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

void BassLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto box = r.removeFromLeft (r.getHeight()).reduced (4.0f);
    g.setColour (b.getToggleState() ? current.accent : current.cellOff);
    g.fillRoundedRectangle (box, 3.0f);
    g.setColour (over ? current.text : current.edge);
    g.drawRoundedRectangle (box, 3.0f, 1.0f);
    g.setColour (current.text);
    g.setFont (juce::Font (juce::FontOptions (12.5f)));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (3.0f), juce::Justification::centredLeft, true);
}

void BassLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (current.cellOff);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (true) ? current.accent : current.edge);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (current.dim);
    g.fillPath (arrow);
}

} // namespace bld
