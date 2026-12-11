#pragma once
#include <juce_core/juce_core.h>
#include <vector>

namespace mateo
{
struct PresetValue { const char* id; float value; };

struct Preset
{
    const char* name; // UTF-8
    std::vector<PresetValue> values;
};

/** Factory presets for one module (index = ModuleIndex). Values are in real units. */
const std::vector<Preset>& modulePresets (int module);

/** Whole-chain presets. Everything not listed returns to its default. */
const std::vector<Preset>& globalPresets();
} // namespace mateo
