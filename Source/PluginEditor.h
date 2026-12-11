#pragma once

#include "PluginProcessor.h"
#include "GUI/Theme.h"

namespace mateo::ui { class MainView; }

class MateoAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int baseWidth = 1336;
    static constexpr int baseHeight = 836;

    explicit MateoAudioProcessorEditor (MateoAudioProcessor&);
    ~MateoAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void setUiScale (float scale);

    /** Test helper: switch the visible module. */
    void selectModule (int module);
    void tickForTest() { timerCallback(); }
    void openSaveDialogForTest();

private:
    void timerCallback() override;

    MateoAudioProcessor& proc;
    mateo::ui::LookAndFeel lnf;
    std::unique_ptr<mateo::ui::MainView> view;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MateoAudioProcessorEditor)
};
