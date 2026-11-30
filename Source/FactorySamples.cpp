#include "FactorySamples.h"

namespace FactorySamples
{
juce::File factoryDir (const juce::File& root) { return root.getChildFile ("B Trigger Factory"); }

void install (const juce::File& root)
{
    root.getChildFile ("User Samples").createDirectory();
    root.getChildFile ("My Library").createDirectory();

    const auto dir = factoryDir (root);
    dir.getChildFile ("Kicks").createDirectory();
    dir.getChildFile ("Snares").createDirectory();
    dir.getChildFile ("Toms").createDirectory();
}
} // namespace FactorySamples
