#pragma once
#include "Displays.h"

class MateoAudioProcessor;

namespace mateo::ui
{
/** Body of one module editor (shown in the centre of the window). */
class ModulePanel : public juce::Component
{
public:
    virtual void tick() {}
};

std::unique_ptr<ModulePanel> createModulePanel (int module, MateoAudioProcessor& proc, SpectrumData& spectrum);
} // namespace mateo::ui
