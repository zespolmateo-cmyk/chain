#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace mateo
{
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

inline juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

enum ModuleIndex { modHeat = 0, modShape, modGlue, modMulti, modMotion, modEcho, modSpace, modImage, modFinish, numModules };

struct ModuleInfo
{
    const char* name;
    const char* subtitle; // UTF-8
    const char* prefix;
    const char* onParam;
};

const ModuleInfo& moduleInfo (int index);

juce::StringArray heatTypeNames();
juce::StringArray heatCharacterNames();
juce::StringArray eqTypeNames();
juce::StringArray slopeNames();
juce::StringArray motionTypeNames();
juce::StringArray echoDivisionNames();
juce::StringArray spaceTypeNames();
juce::StringArray targetNames();
float targetLufs (int index);

juce::String formatDb (float v);
juce::String formatHz (float v);
juce::String formatMs (float v);
} // namespace mateo
