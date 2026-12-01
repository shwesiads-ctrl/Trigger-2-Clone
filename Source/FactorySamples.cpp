#include "FactorySamples.h"

namespace FactorySamples
{
juce::File factoryDir (const juce::File& root) { return root.getChildFile ("B Trigger Factory"); }

void install (const juce::File& root)
{
    root.createDirectory();
    root.getChildFile ("My Library").createDirectory();

    // One-time migration from the bundled factory library. Keep downloads from
    // subsequent runs; only retire the old library when upgrading for the first time.
    const auto migrated = root.getChildFile (".server-library-v1");
    if (! migrated.existsAsFile())
    {
        const auto oldFactory = factoryDir (root);
        if (! oldFactory.exists() || oldFactory.moveToTrash())
            migrated.replaceWithText ("Server library enabled\n");
    }
}
} // namespace FactorySamples
