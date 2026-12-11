#pragma once
#include "Widgets.h"

class MateoAudioProcessor;

namespace mateo::ui
{
/** Right-hand column: loudness readouts, loudness history and IN / OUT meters. */
class MeterColumn : public juce::Component
{
public:
    explicit MeterColumn (MateoAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick();

private:
    struct Bar { float level = 0.0f, hold = 0.0f, rms = 0.0f; int holdTicks = 0; };
    void drawBar (juce::Graphics& g, juce::Rectangle<float> r, const Bar& b);
    void drawCell (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& name, const juce::String& value, juce::Colour c);

    MateoAudioProcessor& proc;
    juce::TextButton resetButton { "RESET" };
    Bar bars[4];
    float maxPeak[2] { -100.0f, -100.0f };
    std::vector<float> histS, histM;
    int histPos = 0, histDivider = 0;
    juce::Rectangle<int> bigArea, gridArea, historyArea, meterArea;
};
} // namespace mateo::ui
