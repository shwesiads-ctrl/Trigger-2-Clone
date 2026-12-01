#pragma once
#include <juce_audio_formats/juce_audio_formats.h>

// Creates the library directory structure. Samples are downloaded from the server on demand.
namespace FactorySamples
{
    juce::File factoryDir (const juce::File& libraryRoot);
    void install (const juce::File& libraryRoot);
}
