#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace mateo::ui
{
namespace colours
{
    const juce::Colour bg        { 0xff130e0f };
    const juce::Colour panel     { 0xff1d1517 };
    const juce::Colour panelHi   { 0xff271c1f };
    const juce::Colour inset     { 0xff0b0708 };
    const juce::Colour line      { 0xff3d2b2f };
    const juce::Colour lineSoft  { 0xff2a1f22 };
    const juce::Colour red       { 0xffe3263b };
    const juce::Colour redHot    { 0xffff5064 };
    const juce::Colour redDeep   { 0xff8a1424 };
    const juce::Colour text      { 0xfff1e7e8 };
    const juce::Colour textDim   { 0xffa8959a };
    const juce::Colour textFaint { 0xff6f5d61 };
    const juce::Colour metal     { 0xff2e2528 };
    const juce::Colour amber     { 0xffffb347 };
}

juce::Font font (float height, bool bold = false);
juce::Font displayFont (float height);

/** Round red badge with the letter M (Mateo logo). */
void drawLogo (juce::Graphics& g, juce::Rectangle<float> area);

/** Procedural walnut frame with mitred corners; the centre is transparent. */
juce::Image makeWoodFrame (int width, int height, int border);

void drawScrew (juce::Graphics& g, juce::Point<float> centre, float radius, float angle);
void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner = 7.0f);
void drawInset (juce::Graphics& g, juce::Rectangle<float> r, float corner = 5.0f);
void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title);

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    juce::Font getLabelFont (juce::Label&) override;
};
} // namespace mateo::ui
