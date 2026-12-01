#include "Source/ServerCatalog.h"
#include <chrono>
#include <iostream>
#include <stdexcept>

static void require (bool ok, const char* message)
{
    if (! ok) throw std::runtime_error (message);
}

struct Listener : ServerCatalog::Listener
{
    int updates = 0, downloads = 0;
    bool success = false;
    void catalogUpdated (bool ok) override { ++updates; success = ok; }
    void downloadFinished (const ServerCatalog::Sample&, bool ok) override
    {
        ++downloads;
        success = ok;
    }
};

template <typename Predicate> static void pumpUntil (Predicate done)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds (5);
    while (! done() && std::chrono::steady_clock::now() < deadline)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
    require (done(), "worker did not complete within five seconds");
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    try
    {
        require (argc == 2, "pass the local fixture server URL");
        ServerCatalog catalog (argv[1]);
        Listener listener;
        catalog.addListener (&listener);
        require (! catalog.hasCatalog() && catalog.getCategories().isEmpty(),
                 "categories must stay hidden before Refresh");
        catalog.refreshCatalog();
        pumpUntil ([&] { return listener.updates == 1; });
        require (listener.success && catalog.getCategories().size() == 3,
                 "successful Refresh must expose all three categories, including empty ones");
        require (catalog.getSamplesInCategory ("Toms").empty(), "empty category mismatch");

        // Give the worker time to enter its idle wait, then exercise the UI APIs.
        juce::Thread::sleep (50);
        const auto start = std::chrono::steady_clock::now();
        auto samples = catalog.getSamples();
        catalog.refreshCatalog();
        require (std::chrono::steady_clock::now() - start < std::chrono::milliseconds (500),
                 "idle worker blocked the UI catalog lock");
        pumpUntil ([&] { return listener.updates == 2; });
        require (samples.size() == 2 && samples[0].filename != samples[1].filename,
                 "same-name samples must have distinct cache files");
        require (samples[1].filename.endsWith (".mp3"), "download format was lost");

        const auto cache = juce::File::getSpecialLocation (juce::File::tempDirectory)
                               .getNonexistentChildFile ("btrigger-catalog-test", "", false);
        catalog.downloadSample (samples[0], cache);
        pumpUntil ([&] { return listener.downloads == 1; });
        require (listener.success && catalog.isDownloaded (samples[0], cache), "download failed");
        require (ServerCatalog::localFile (samples[0], cache).getSize() == 256,
                 "downloaded file size mismatch");
        auto missing = samples[0];
        missing.id = 404;
        missing.filename = "missing.wav";
        catalog.downloadSample (missing, cache);
        pumpUntil ([&] { return listener.downloads == 2; });
        require (! listener.success && ! catalog.isDownloaded (missing, cache),
                 "HTTP errors must not be cached as samples");
        auto shortFile = samples[0];
        shortFile.id = 3;
        shortFile.filename = "short.wav";
        catalog.downloadSample (shortFile, cache);
        pumpUntil ([&] { return listener.downloads == 3; });
        require (! listener.success && ! catalog.isDownloaded (shortFile, cache),
                 "incomplete downloads must not be cached");
        auto tci = samples[0];
        tci.filename = "9_Legacy.tci";
        const auto raw = ServerCatalog::localFile (tci, cache);
        const auto wav = ServerCatalog::playbackFile (tci, cache);
        require (wav.hasFileExtension ("wav") && wav.getParentDirectory() == cache.getChildFile ("Kicks"),
                 "converted WAV must stay inside the server category");
        const auto library = cache.getChildFile ("My Library");
        library.createDirectory();
        const auto legacy = library.getChildFile (wav.getFileName());
        legacy.replaceWithText ("legacy converted audio");
        const auto ownSample = library.getChildFile ("own.wav");
        ownSample.replaceWithText ("user recording");
        ServerCatalog::migrateConvertedSample (tci, cache, library);
        require (legacy.existsAsFile(), "must not move files without a corresponding cached TCI");
        raw.replaceWithText ("cached tci");
        ServerCatalog::migrateConvertedSample (tci, cache, library);
        require (! legacy.exists() && wav.loadFileAsString() == "legacy converted audio",
                 "legacy conversion must move from My Library into Kicks");
        require (ownSample.loadFileAsString() == "user recording", "user recordings must stay untouched");
        legacy.replaceWithText ("keep this extra file");
        ServerCatalog::migrateConvertedSample (tci, cache, library);
        require (legacy.existsAsFile() && wav.loadFileAsString() == "legacy converted audio",
                 "migration must not overwrite existing category audio");
        cache.deleteRecursively();
        catalog.removeListener (&listener);
        ServerCatalog unavailable (juce::String (argv[1]) + "/unavailable");
        Listener failure;
        unavailable.addListener (&failure);
        unavailable.refreshCatalog();
        pumpUntil ([&] { return failure.updates == 1; });
        require (! failure.success && ! unavailable.hasCatalog() && unavailable.getCategories().isEmpty(),
                 "failed Refresh must not expose categories");
        unavailable.removeListener (&failure);
        std::cout << "PASS: refresh gating, empty categories, idle wakeup, cache names, download\n";
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
