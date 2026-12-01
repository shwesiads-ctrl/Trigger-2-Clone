#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <vector>
#include <functional>
#include <memory>
#include <atomic>

class ServerCatalog : private juce::Thread
{
public:
    static constexpr const char* kServerBase = "https://trigger.bartists.info";

    struct Sample
    {
        int id = 0;
        juce::String name;
        juce::String category;
        juce::String filename;
        int size = 0;
    };

    struct Listener
    {
        virtual ~Listener() = default;
        virtual void catalogUpdated (bool success) = 0;
        virtual void downloadFinished (const Sample& sample, bool success) = 0;
    };

    explicit ServerCatalog (juce::String base = kServerBase)
        : Thread ("ServerCatalog"), serverBase (std::move (base)),
          alive (std::make_shared<std::atomic<bool>> (true)) {}

    ~ServerCatalog() override
    {
        alive->store (false);
        stopThread (5000);
    }

    void refreshCatalog()
    {
        {
            const juce::ScopedLock sl (lock);
            pendingRefresh = true;
        }
        if (! isThreadRunning())
            startThread (juce::Thread::Priority::low);
        else
            notify();
    }

    std::vector<Sample> getSamples() const
    {
        const juce::ScopedLock sl (lock);
        return samples;
    }

    std::vector<Sample> getSamplesInCategory (const juce::String& cat) const
    {
        const juce::ScopedLock sl (lock);
        std::vector<Sample> out;
        for (const auto& s : samples)
            if (s.category.equalsIgnoreCase (cat))
                out.push_back (s);
        return out;
    }

    juce::StringArray getCategories() const
    {
        const juce::ScopedLock sl (lock);
        return catalogFetched ? juce::StringArray { "Kicks", "Snares", "Toms" }
                              : juce::StringArray {};
    }

    void downloadSample (const Sample& s, const juce::File& factoryDir)
    {
        {
            const juce::ScopedLock sl (lock);
            pendingDownloads.push_back ({ s, factoryDir });
        }
        if (! isThreadRunning())
            startThread (juce::Thread::Priority::low);
        else
            notify();
    }

    bool isDownloaded (const Sample& s, const juce::File& factoryDir) const
    {
        return localFile (s, factoryDir).existsAsFile();
    }

    static juce::File localFile (const Sample& s, const juce::File& factoryDir)
    {
        return factoryDir.getChildFile (s.category).getChildFile (s.filename);
    }

    static juce::File playbackFile (const Sample& s, const juce::File& factoryDir)
    {
        const auto file = localFile (s, factoryDir);
        return file.hasFileExtension ("tci") ? file.withFileExtension ("wav") : file;
    }

    static void migrateConvertedSample (const Sample& s, const juce::File& factoryDir,
                                       const juce::File& myLibrary)
    {
        const auto source = localFile (s, factoryDir);
        if (! source.hasFileExtension ("tci") || ! source.existsAsFile())
            return;
        const auto dest = playbackFile (s, factoryDir);
        const auto legacy = myLibrary.getChildFile (dest.getFileName());
        if (! dest.exists() && legacy.existsAsFile())
        {
            dest.getParentDirectory().createDirectory();
            legacy.moveFileTo (dest);
        }
    }

    void addListener (Listener* l)
    {
        const juce::ScopedLock sl (listenerLock);
        listeners.addIfNotAlreadyThere (l);
    }

    void removeListener (Listener* l)
    {
        const juce::ScopedLock sl (listenerLock);
        listeners.removeFirstMatchingValue (l);
    }

    bool hasCatalog() const
    {
        const juce::ScopedLock sl (lock);
        return catalogFetched;
    }

private:
    struct DownloadJob { Sample sample; juce::File factoryDir; };

    void run() override
    {
        while (! threadShouldExit())
        {
            bool doRefresh = false;
            DownloadJob dl;
            bool haveDl = false;

            {
                const juce::ScopedLock sl (lock);
                doRefresh = pendingRefresh;
                pendingRefresh = false;
                if (! pendingDownloads.empty())
                {
                    dl = pendingDownloads.front();
                    pendingDownloads.erase (pendingDownloads.begin());
                    haveDl = true;
                }
            }

            if (doRefresh)
                doFetchCatalog();

            if (haveDl)
                doDownload (dl);

            bool idle = false;
            {
                const juce::ScopedLock sl (lock);
                idle = ! pendingRefresh && pendingDownloads.empty();
            }
            // Thread::notify is latched, so work queued between the check and wait
            // still wakes us. Never hold the catalog lock while sleeping.
            if (idle)
                wait (60000);
        }
    }

    void doFetchCatalog()
    {
        if (threadShouldExit()) return;

        juce::URL url (serverBase + "/api/catalog.php");
        auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                        .withConnectionTimeoutMs (3000)
                        .withNumRedirectsToFollow (1);

        std::unique_ptr<juce::InputStream> stream;
        try { stream = url.createInputStream (opts); }
        catch (...) { stream = nullptr; }

        if (stream == nullptr || threadShouldExit())
        {
            notifyCatalogUpdated();
            return;
        }

        const auto text = stream->readEntireStreamAsString();
        auto json = juce::JSON::parse (text);
        auto* obj = json.getDynamicObject();
        if (obj == nullptr)
        {
            notifyCatalogUpdated();
            return;
        }

        std::vector<Sample> parsed;
        for (const auto& cat : { "Kicks", "Snares", "Toms" })
        {
            auto arr = obj->getProperty (cat);
            if (! arr.isArray())
            {
                notifyCatalogUpdated();
                return;
            }
            for (int i = 0; i < arr.size(); ++i)
            {
                auto item = arr[i];
                Sample s;
                s.id       = (int) item.getProperty ("id", 0);
                s.name     = item.getProperty ("name", "").toString();
                s.category = cat;
                s.size     = (int) item.getProperty ("size", 0);
                auto format = item.getProperty ("format", "wav").toString().toLowerCase();
                if (format != "wav" && format != "wave" && format != "mp3" && format != "tci")
                    continue;
                // IDs avoid collisions when two server samples share a display name.
                s.filename = juce::String (s.id) + "_" + juce::File::createLegalFileName (s.name) + "." + format;

                if (s.id > 0 && s.name.isNotEmpty())
                    parsed.push_back (s);
            }
        }

        {
            const juce::ScopedLock sl (lock);
            samples = std::move (parsed);
            catalogFetched = true;
        }
        notifyCatalogUpdated (true);
    }

    void doDownload (const DownloadJob& job)
    {
        const auto dest = localFile (job.sample, job.factoryDir);
        dest.getParentDirectory().createDirectory();

        juce::URL url (serverBase + "/api/download.php?id=" + juce::String (job.sample.id));
        int statusCode = 0;
        auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                        .withConnectionTimeoutMs (15000)
                        .withStatusCode (&statusCode)
                        .withNumRedirectsToFollow (3);
        auto stream = url.createInputStream (opts);

        bool ok = false;
        if (stream != nullptr && statusCode == 200)
        {
            juce::TemporaryFile tmp (dest);
            bool complete = false;
            {
                juce::FileOutputStream fos (tmp.getFile());
                if (fos.openedOk())
                {
                    juce::int64 total = 0;
                    char buf[8192];
                    while (! threadShouldExit())
                    {
                        const int read = stream->read (buf, sizeof (buf));
                        if (read <= 0) break;
                        if (! fos.write (buf, (size_t) read)) break;
                        total += read;
                    }
                    fos.flush();
                    const auto expected = stream->getTotalLength();
                    complete = ! threadShouldExit() && fos.getStatus().wasOk() && total > 100
                               && (expected < 0 || total == expected)
                               && (job.sample.size <= 0 || total == job.sample.size);
                }
            }
            // Windows opens FileOutputStream without FILE_SHARE_DELETE. Its handle
            // must be closed before TemporaryFile can rename it to the cache path.
            if (complete)
                ok = tmp.overwriteTargetFileWithTemporary();
        }

        notifyDownloadFinished (job.sample, ok);
    }

    void notifyCatalogUpdated (bool success = false)
    {
        auto guard = alive;
        juce::MessageManager::callAsync ([this, guard, success]
        {
            if (! guard->load()) return;
            const juce::ScopedLock sl (listenerLock);
            for (auto* l : listeners)
                l->catalogUpdated (success);
        });
    }

    void notifyDownloadFinished (const Sample& s, bool ok)
    {
        auto guard = alive;
        juce::MessageManager::callAsync ([this, guard, s, ok]
        {
            if (! guard->load()) return;
            const juce::ScopedLock sl (listenerLock);
            for (auto* l : listeners)
                l->downloadFinished (s, ok);
        });
    }

    mutable juce::CriticalSection lock;
    juce::CriticalSection listenerLock;
    juce::Array<Listener*> listeners;
    std::vector<Sample> samples;
    bool catalogFetched = false;
    bool pendingRefresh = false;
    std::vector<DownloadJob> pendingDownloads;
    const juce::String serverBase;
    std::shared_ptr<std::atomic<bool>> alive;
};
