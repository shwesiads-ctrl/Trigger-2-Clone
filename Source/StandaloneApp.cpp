#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class BTriggerWindow : public juce::DocumentWindow, private juce::Timer
{
public:
    BTriggerWindow()
        : DocumentWindow ("B Trigger",
                          juce::Colour (0xfff4f7e8),
                          DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        processor.reset (static_cast<BTriggerProcessor*> (createPluginFilter()));
        setContentOwned (processor->createEditor(), true);
        setResizable (false, false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
        startTimer (150);
    }

    ~BTriggerWindow() override
    {
        deviceManager.removeAudioCallback (&player);
        player.setProcessor (nullptr);
        setContentOwned (nullptr, false);
        processor.reset();
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    void timerCallback() override
    {
        stopTimer();

        auto props = std::make_unique<juce::PropertiesFile::Options>();
        props->applicationName = "BTrigger";
        props->filenameSuffix = ".settings";
        props->osxLibrarySubFolder = "Application Support";
        settingsFile = std::make_unique<juce::PropertiesFile> (*props);

        std::unique_ptr<juce::XmlElement> savedState;
        if (settingsFile != nullptr)
            savedState = settingsFile->getXmlValue ("audioSetup");

        deviceManager.initialise (2, 2, savedState.get(), true, {}, nullptr);

        player.setProcessor (processor.get());
        deviceManager.addAudioCallback (&player);

        if (settingsFile != nullptr && savedState == nullptr)
            if (auto xml = deviceManager.createStateXml())
                settingsFile->setValue ("audioSetup", xml.get());
    }

    std::unique_ptr<BTriggerProcessor> processor;
    juce::AudioDeviceManager deviceManager;
    juce::AudioProcessorPlayer player;
    std::unique_ptr<juce::PropertiesFile> settingsFile;
};

class BTriggerApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "B Trigger"; }
    const juce::String getApplicationVersion() override { return "1.0.0"; }
    bool moreThanOneInstanceAllowed() override           { return true; }

    void initialise (const juce::String&) override
    {
        mainWindow = std::make_unique<BTriggerWindow>();
    }

    void shutdown() override
    {
        mainWindow.reset();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

private:
    std::unique_ptr<BTriggerWindow> mainWindow;
};

START_JUCE_APPLICATION (BTriggerApp)
