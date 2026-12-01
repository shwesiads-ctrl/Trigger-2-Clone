#include "FactorySamples.h"

namespace FactorySamples
{
juce::File factoryDir (const juce::File& root) { return root.getChildFile ("B Trigger Factory"); }

void install (const juce::File& root)
{
    root.createDirectory();
    root.getChildFile ("My Library").createDirectory();
}
} // namespace FactorySamples
