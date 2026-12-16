#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace Presets
{
    struct Value { const char* id; float value; };   // natural units; choices use their index

    struct Preset
    {
        const char* name;
        std::vector<Value> values;   // anything not listed goes back to its default
    };

    const std::vector<Preset>& factory();

    // Message thread only.
    void apply (juce::AudioProcessorValueTreeState& apvts, const Preset& p);
}
