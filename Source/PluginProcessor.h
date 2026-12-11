#pragma once

#include "Params.h"
#include "Presets.h"
#include "DSP/Common.h"
#include "DSP/Heat.h"
#include "DSP/Shape.h"
#include "DSP/Glue.h"
#include "DSP/Multi6.h"
#include "DSP/Motion.h"
#include "DSP/Echo.h"
#include "DSP/Space.h"
#include "DSP/Image.h"
#include "DSP/Finish.h"
#include "DSP/Loudness.h"
#include <unordered_map>
#include <string>

class MateoAudioProcessor : public juce::AudioProcessor
{
public:
    MateoAudioProcessor();
    ~MateoAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Mateo Studio Chain"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    juce::AudioProcessorValueTreeState apvts;

    float value (const juce::String& id) const;
    void setParam (const juce::String& id, float realValue);

    void resetModule (int module);
    void applyModulePreset (int module, int index);
    void applyGlobalPreset (int index);
    void resetAll();
    int getModulePresetIndex (int module) const { return modulePresetIdx[juce::jlimit (0, mateo::numModules - 1, module)]; }
    int getGlobalPresetIndex() const { return globalPresetIdx; }

    // user presets (whole chain), stored as files in Documents/Mateo Studio Chain/Presets
    juce::File getUserPresetFolder() const;
    juce::StringArray getUserPresetNames() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (int userIndex);

    void switchAB (int slot);
    int getABSlot() const { return abSlot; }

    /** One click: sets the limiter drive so the integrated loudness lands on the chosen target. */
    bool matchLoudness();

    double getCurrentSampleRate() const { return currentRate; }

    //==============================================================================
    // Read by the editor
    struct LevelMeter
    {
        std::atomic<float> peak[2] { { 0.0f }, { 0.0f } };
        std::atomic<float> rms[2] { { 0.0f }, { 0.0f } };
    };
    LevelMeter inMeter, outMeter;
    mateo::FrameFifo<1> analyzerFifo;
    mateo::FrameFifo<2> scopeFifo;
    std::atomic<float> correlation { 1.0f };
    std::atomic<double> currentBpm { 120.0 };

    mateo::Heat heat;
    mateo::Shape shape;
    mateo::Glue glue;
    mateo::Multi6 multi;
    mateo::Motion motion;
    mateo::Echo echo;
    mateo::Space space;
    mateo::Image image;
    mateo::Finish finish;
    mateo::LoudnessMeter loudness;

    // UI state (message thread only), saved with the session
    float uiScale = 1.0f;
    int selectedModule = 0;
    bool eqGraphView = true;
    bool analyzerBars = false;
    int selectedEqBand = 0;

private:
    float rv (const char* id) const { return raw.at (id)->load (std::memory_order_relaxed); }
    bool rb (const char* id) const { return rv (id) > 0.5f; }

    template <typename ProcessFn, typename ResetFn>
    void runModule (int index, bool on, int n, ProcessFn&& process, ResetFn&& reset);

    std::unordered_map<std::string, std::atomic<float>*> raw;
    juce::AudioBuffer<float> work, fade;
    static constexpr int maxChunk = 1024;
    double currentRate = 44100.0;
    bool wasOn[mateo::numModules] {};
    juce::LinearSmoothedValue<float> inGainS, outGainS;

    int abSlot = 0;
    juce::ValueTree abStore[2];
    int modulePresetIdx[mateo::numModules];
    int globalPresetIdx = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MateoAudioProcessor)
};
