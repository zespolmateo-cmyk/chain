#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"

namespace mateo::ui
{
using APVTS = juce::AudioProcessorValueTreeState;

/** Rotary knob with a caption on top and the value underneath. */
class Knob : public juce::Component
{
public:
    enum Size { small, medium, large };

    Knob (APVTS& state, const juce::String& paramID, const juce::String& caption, Size size = medium);

    void bind (const juce::String& paramID);
    void setCaption (const juce::String& c) { caption = c; repaint(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override { slider.sendLookAndFeelChange(); }

    static int preferredHeight (Size s) { return s == small ? 74 : (s == medium ? 94 : 128); }
    static int preferredWidth (Size s)  { return s == small ? 62 : (s == medium ? 78 : 108); }

    juce::Slider slider;

private:
    APVTS& apvts;
    juce::String caption;
    Size size;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

/** LED toggle bound to a bool parameter. */
class LedToggle : public juce::ToggleButton
{
public:
    LedToggle (APVTS& state, const juce::String& paramID, const juce::String& text);
    void bind (const juce::String& paramID);
private:
    APVTS& apvts;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

/** Round power switch bound to a bool parameter. */
class PowerToggle : public juce::ToggleButton
{
public:
    explicit PowerToggle (APVTS& state, const juce::String& paramID = {});
    void bind (const juce::String& paramID);
private:
    APVTS& apvts;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

/** Text button that toggles a bool parameter. */
class ParamButton : public juce::TextButton
{
public:
    ParamButton (APVTS& state, const juce::String& paramID, const juce::String& text);
    void bind (const juce::String& paramID);
private:
    APVTS& apvts;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

/** Row of connected buttons; works for choice parameters or with a plain callback. */
class Segments : public juce::Component
{
public:
    Segments (const juce::StringArray& labels);
    Segments (APVTS& state, const juce::String& paramID, const juce::StringArray& labels);

    void bind (APVTS& state, const juce::String& paramID);
    void setSelected (int index, bool notify);
    int getSelected() const { return selected; }
    void resized() override;

    std::function<void (int)> onChange;

private:
    void build (const juce::StringArray& labels);
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int selected = -1;
};

/** Combo box bound to a choice parameter. */
class ParamCombo : public juce::ComboBox
{
public:
    ParamCombo (APVTS& state, const juce::String& paramID);
    void bind (const juce::String& paramID);
private:
    APVTS& apvts;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

/** "<  [preset name]  >" navigator. */
class PresetBar : public juce::Component
{
public:
    PresetBar();
    void setItems (const juce::StringArray& names, int current, int sectionAt = -1, const juce::String& heading = {});
    void resized() override;

    std::function<void (int)> onSelect;

private:
    void step (int delta);
    juce::TextButton prev { "<" }, next { ">" };
    juce::ComboBox box;
    juce::StringArray items;
    int section = -1;
};

/** Small caption painted inside a component. */
void drawCaption (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text,
                  juce::Justification j = juce::Justification::centred, float size = 10.5f);
} // namespace mateo::ui
