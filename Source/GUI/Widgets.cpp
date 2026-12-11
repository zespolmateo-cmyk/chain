#include "Widgets.h"

namespace mateo::ui
{
void drawCaption (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text, juce::Justification j, float size)
{
    g.setFont (font (size, true).withExtraKerningFactor (0.08f));
    g.setColour (colours::textDim);
    g.drawFittedText (text, r, j, 1, 0.85f);
}

//==============================================================================
Knob::Knob (APVTS& state, const juce::String& paramID, const juce::String& c, Size s)
    : apvts (state), caption (c), size (s)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 90, 16);
    slider.setMouseDragSensitivity (s == large ? 260 : 200);
    slider.setVelocityBasedMode (false);
    addAndMakeVisible (slider);
    bind (paramID);
}

void Knob::bind (const juce::String& paramID)
{
    attachment.reset();
    if (auto* p = apvts.getParameter (paramID))
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p);
        attachment = std::make_unique<APVTS::SliderAttachment> (apvts, paramID, slider);
        const auto range = rp->getNormalisableRange();
        const double def = range.convertFrom0to1 (rp->getDefaultValue());
        slider.getProperties().set ("default", def);
        slider.getProperties().set ("bipolar", range.start < 0.0f && range.end > 0.0f);
        slider.setDoubleClickReturnValue (true, def);
        slider.setPopupDisplayEnabled (false, false, nullptr);
    }
    repaint();
}

void Knob::paint (juce::Graphics& g)
{
    drawCaption (g, getLocalBounds().removeFromTop (14), caption, juce::Justification::centred, size == small ? 9.5f : 10.5f);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (14);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, true, r.getWidth(), 16);
    slider.setBounds (r);
}

//==============================================================================
LedToggle::LedToggle (APVTS& state, const juce::String& paramID, const juce::String& label) : apvts (state)
{
    setButtonText (label);
    getProperties().set ("style", "led");
    bind (paramID);
}

void LedToggle::bind (const juce::String& paramID)
{
    attachment.reset();
    if (apvts.getParameter (paramID) != nullptr)
        attachment = std::make_unique<APVTS::ButtonAttachment> (apvts, paramID, *this);
}

PowerToggle::PowerToggle (APVTS& state, const juce::String& paramID) : apvts (state)
{
    getProperties().set ("style", "power");
    setTooltip ("ON / OFF");
    if (paramID.isNotEmpty()) bind (paramID);
}

void PowerToggle::bind (const juce::String& paramID)
{
    attachment.reset();
    if (apvts.getParameter (paramID) != nullptr)
        attachment = std::make_unique<APVTS::ButtonAttachment> (apvts, paramID, *this);
}

ParamButton::ParamButton (APVTS& state, const juce::String& paramID, const juce::String& label) : apvts (state)
{
    setButtonText (label);
    setClickingTogglesState (true);
    bind (paramID);
}

void ParamButton::bind (const juce::String& paramID)
{
    attachment.reset();
    if (apvts.getParameter (paramID) != nullptr)
        attachment = std::make_unique<APVTS::ButtonAttachment> (apvts, paramID, *this);
}

//==============================================================================
Segments::Segments (const juce::StringArray& labels) { build (labels); }

Segments::Segments (APVTS& state, const juce::String& paramID, const juce::StringArray& labels)
{
    build (labels);
    bind (state, paramID);
}

void Segments::build (const juce::StringArray& labels)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (labels[i]));
        int flags = 0;
        if (i > 0) flags |= juce::Button::ConnectedOnLeft;
        if (i < labels.size() - 1) flags |= juce::Button::ConnectedOnRight;
        b->setConnectedEdges (flags);
        b->onClick = [this, i] { setSelected (i, true); };
        addAndMakeVisible (b);
    }
}

void Segments::bind (APVTS& state, const juce::String& paramID)
{
    attachment.reset();
    if (auto* p = state.getParameter (paramID))
    {
        attachment = std::make_unique<juce::ParameterAttachment> (*p, [this] (float v) { setSelected ((int) std::round (v), false); });
        attachment->sendInitialUpdate();
    }
}

void Segments::setSelected (int index, bool notify)
{
    index = juce::jlimit (0, buttons.size() - 1, index);
    selected = index;
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == index, juce::dontSendNotification);

    if (notify)
    {
        if (attachment) attachment->setValueAsCompleteGesture ((float) index);
        if (onChange) onChange (index);
    }
}

void Segments::resized()
{
    auto r = getLocalBounds();
    const int n = buttons.size();
    for (int i = 0; i < n; ++i)
    {
        const int x0 = r.getX() + r.getWidth() * i / n;
        const int x1 = r.getX() + r.getWidth() * (i + 1) / n;
        buttons[i]->setBounds (x0, r.getY(), x1 - x0 + (i < n - 1 ? 1 : 0), r.getHeight());
    }
}

//==============================================================================
ParamCombo::ParamCombo (APVTS& state, const juce::String& paramID) : apvts (state) { bind (paramID); }

void ParamCombo::bind (const juce::String& paramID)
{
    attachment.reset();
    clear (juce::dontSendNotification);
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (paramID)))
    {
        addItemList (c->choices, 1);
        attachment = std::make_unique<APVTS::ComboBoxAttachment> (apvts, paramID, *this);
    }
}

//==============================================================================
PresetBar::PresetBar()
{
    for (auto* b : { &prev, &next })
    {
        addAndMakeVisible (b);
        b->setConnectedEdges (b == &prev ? juce::Button::ConnectedOnRight : juce::Button::ConnectedOnLeft);
    }
    prev.onClick = [this] { step (-1); };
    next.onClick = [this] { step (1); };
    box.setTextWhenNothingSelected ("Preset...");
    box.onChange = [this]
    {
        const int idx = box.getSelectedItemIndex();
        if (idx >= 0 && onSelect) onSelect (idx);
    };
    addAndMakeVisible (box);
}

void PresetBar::setItems (const juce::StringArray& names, int current, int sectionAt, const juce::String& heading)
{
    if (names != items || sectionAt != section)
    {
        items = names;
        section = sectionAt;
        box.clear (juce::dontSendNotification);
        for (int i = 0; i < items.size(); ++i)
        {
            if (i == section)
            {
                box.addSeparator();
                box.addSectionHeading (heading);
            }
            box.addItem (items[i], i + 1);
        }
    }
    if (current >= 0) box.setSelectedItemIndex (current, juce::dontSendNotification);
    else box.setSelectedId (0, juce::dontSendNotification);
}

void PresetBar::step (int delta)
{
    if (items.isEmpty()) return;
    int idx = box.getSelectedItemIndex();
    idx = idx < 0 ? (delta > 0 ? 0 : items.size() - 1) : (idx + delta + items.size()) % items.size();
    box.setSelectedItemIndex (idx, juce::dontSendNotification);
    if (onSelect) onSelect (idx);
}

void PresetBar::resized()
{
    auto r = getLocalBounds();
    const int bw = r.getHeight();
    prev.setBounds (r.removeFromLeft (bw));
    next.setBounds (r.removeFromRight (bw));
    box.setBounds (r.reduced (2, 0));
}
} // namespace mateo::ui
