#include "PluginEditor.h"
#include "FxPage.h"

using namespace BTUI;

namespace
{
constexpr int kDesignW = 1180;
constexpr int kDesignH = 577;     // 44 px top bar + the 533 px main area
constexpr int kBarH = 44;
}

// A transparent page that paints its own panels and lets mouse clicks fall through to what is under it.
struct OverlayPage : public juce::Component
{
    std::function<void (juce::Graphics&)> paintFn;
    OverlayPage() { setInterceptsMouseClicks (false, true); }
    void paint (juce::Graphics& g) override { if (paintFn) paintFn (g); }
};

// Everything is laid out at a fixed 1180 x 533 design size; the editor scales this component
// to whatever window size the host gives it.
class BTriggerEditor::Content : public juce::Component, private juce::Timer
{
public:
    Content (BTriggerProcessor& p, BLook& look)
        : proc (p), library (p), wave (p)
    {
        setLookAndFeel (&look);
        setSize (kDesignW, kDesignH);
        auto& vt = proc.apvts;

        // ---- top bar: A/B, Reset, Basic / Advanced
        for (auto* b : { &abA, &abB })
        {
            addAndMakeVisible (*b);
            b->setRadioGroupId (101);
            b->setClickingTogglesState (true);
        }
        abA.setBounds (24, 10, 36, 28);
        abB.setBounds (64, 10, 36, 28);
        abA.onClick = [this] { if (abA.getToggleState()) proc.selectAB (0); };
        abB.onClick = [this] { if (abB.getToggleState()) proc.selectAB (1); };

        addAndMakeVisible (copyBtn);
        copyBtn.setBounds (110, 10, 96, 28);
        copyBtn.onClick = [this] { proc.copyToOtherAB(); };

        addAndMakeVisible (resetBtn);
        resetBtn.setBounds (222, 10, 80, 28);
        // No confirmation dialog: a pop-up window from a plugin can open behind the host and lock the UI.
        // Clicking RESET once asks on the button itself, and a second click within a few seconds does it.
        resetBtn.onClick = [this]
        {
            if (resetArmed)
            {
                resetArmed = false;
                resetBtn.setButtonText ("RESET");
                proc.resetAll();
                return;
            }
            resetArmed = true;
            resetBtn.setButtonText ("SURE?");
            SafePointer<Content> sp (this);
            Timer::callAfterDelay (3000, [sp]
                                   {
                                       if (sp != nullptr && sp->resetArmed)
                                       {
                                           sp->resetArmed = false;
                                           sp->resetBtn.setButtonText ("RESET");
                                       }
                                   });
        };

        // ---- BYPASS: passes the audio through and plays no samples
        addAndMakeVisible (bypassBtn);
        bypassBtn.setBounds (310, 10, 92, 28);
        bypassBtn.setClickingTogglesState (true);
        bypassAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (vt, "bypass", bypassBtn);
        bypassBtn.onStateChange = [this]
        {
            bypassBtn.setButtonText (bypassBtn.getToggleState() ? "BYPASSED" : "BYPASS");
        };
        bypassBtn.onStateChange();

        addAndMakeVisible (aboutBtn);
        aboutBtn.setBounds (410, 10, 84, 28);
        aboutBtn.onClick = [this] { about.showIt(); };

        // The Advanced page is hidden until Ctrl+Alt+V is pressed. Ctrl+Alt+click on the top bar also toggles it.
        addChildComponent (basicBtn);
        basicBtn.setButtonText ("BACK TO BASIC");
        basicBtn.setBounds (1040, 10, 120, 28);
        basicBtn.onClick = [this] { setAdvanced (false); };
        setWantsKeyboardFocus (true);

        // ---- library stays visible on both pages
        addAndMakeVisible (library);
        library.setBounds (12, 12 + kBarH, 208, 508);

        // ---- pages sit on top of the library's neighbours and let clicks through
        addAndMakeVisible (basicPage);
        basicPage.setBounds (0, kBarH, kDesignW, 533);
        basicPage.paintFn = [this] (Graphics& g) { paintBasic (g); };

        addChildComponent (about);
        about.setBounds (0, 0, kDesignW, kDesignH);

        addChildComponent (advPage);
        advPage.setBounds (236, 12 + kBarH, AdvancedPage::kPageW, AdvancedPage::kPageH);

        // input
        basicPage.addAndMakeVisible (inMeter);
        inMeter.setBounds (244, 40, 68, 112);
        kIn.setup (basicPage, vt, "inGain", kGreen, [] (double v) { return String (v, 2) + " dB"; });
        kIn.slider.setBounds (263, 174, 30, 30);
        kIn.pill.setBounds (245, 208, 66, 20);

        // the detection band and crosstalk suppression, beside the waveform
        auto hz = [] (double v) { return v >= 1000.0 ? String (v / 1000.0, 1) + " kHz" : String ((int) std::round (v)) + " Hz"; };
        auto pct = [] (double v) { return String ((int) std::round (v)) + "%"; };
        kLow.setup (basicPage, vt, "lowcut", kOrange, hz);
        kHigh.setup (basicPage, vt, "highcut", kOrange, hz);
        kSup.setup (basicPage, vt, "suppress", kOrange, pct);
        KnobUnit* det[3] = { &kLow, &kHigh, &kSup };
        for (int r = 0; r < 3; ++r)
        {
            det[r]->slider.setBounds (339, 36 + r * 76, 30, 30);
            det[r]->pill.setBounds (322, 68 + r * 76, 64, 20);
        }

        // waveform and trigger button
        basicPage.addAndMakeVisible (wave);
        wave.setBounds (400, 22, 468, 232);

        basicPage.addAndMakeVisible (trigBtn);
        trigBtn.getProperties().set ("primary", true);
        trigBtn.setBounds (574, 259, 120, 26);
        trigBtn.onClick = [this] { proc.manualTrigger (0.85f); };

        // REPLACE: on = the original drum is removed and only the samples play. Off = blend using MIX.
        basicPage.addAndMakeVisible (replaceBtn);
        replaceBtn.setClickingTogglesState (true);
        replaceBtn.setBounds (404, 259, 150, 26);
        replaceAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (vt, "replace", replaceBtn);

        basicPage.addAndMakeVisible (addLayerBtn);
        addLayerBtn.setBounds (714, 259, 150, 26);
        addLayerBtn.onClick = [this] { proc.addLayer(); };

        // detection knobs
        kSens.setup (basicPage, vt, "sens", kOrange, [] (double v) { return String ((int) std::round (v)); });
        kRetr.setup (basicPage, vt, "retrig", kOrange, [] (double v) { return String ((int) std::round (v)) + " ms"; });
        kDet.setup (basicPage, vt, "detail", kOrange, [] (double v) { return String ((int) std::round (v)); });
        kVel.setup (basicPage, vt, "velocity", kGreen, [] (double v) { return String ((int) std::round (v)); });
        KnobUnit* rows[4] = { &kSens, &kRetr, &kDet, &kVel };
        for (int r = 0; r < 4; ++r)
        {
            const int y0 = 24 + r * 56;
            rows[r]->slider.setBounds (888, y0 + 20, 34, 34);
            rows[r]->pill.setBounds (934, y0 + 22, 80, 26);
        }

        // output
        basicPage.addAndMakeVisible (outMeter);
        outMeter.setBounds (1080, 38, 68, 80);
        kOut.setup (basicPage, vt, "outGain", kGreen, [] (double v) { return String (v, 2) + " dB"; });
        kOut.slider.setBounds (1099, 140, 30, 30);
        kOut.pill.setBounds (1081, 174, 66, 20);
        kMix.setup (basicPage, vt, "mix", kGreen, [] (double v) { return String ((int) std::round (v)) + "%"; });
        kMix.slider.setBounds (1099, 216, 30, 30);
        kMix.pill.setBounds (1081, 250, 66, 20);

        // sample layers: a scrolling row, so more than four layers still fit
        basicPage.addAndMakeVisible (stripView);
        stripView.setBounds (243, 290, 918, 232);
        stripView.setViewedComponent (&stripHolder, false);
        stripView.setScrollBarsShown (false, true);
        stripView.setScrollBarThickness (8);
        stripView.setColour (ScrollBar::thumbColourId, Colours::white.withAlpha (0.8f));
        rebuildStrips();

        syncTopBar();
        startTimerHz (30);
    }

    ~Content() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth(), h = (float) getHeight();

        ColourGradient base (Colour (0xffd6f23c), 0.0f, 0.0f, Colour (0xfff08a2a), w, h, false);
        base.addColour (0.55, Colour (0xfff4c63a));
        g.setGradientFill (base);
        g.fillAll();

        g.setGradientFill (ColourGradient (Colour (0xffb9f24a), w * 0.12f, h * 0.08f,
                                           Colour (0x00b9f24a), w * 0.12f + 520.0f, h * 0.08f, true));
        g.fillAll();
        g.setGradientFill (ColourGradient (Colour (0xfff58325), w * 0.98f, h, Colour (0x00f58325), w * 0.98f - 520.0f, h, true));
        g.fillAll();
        g.setGradientFill (ColourGradient (Colour (0xfff7e23a), w * 0.7f, -h * 0.05f, Colour (0x00f7e23a), w * 0.7f - 420.0f, -h * 0.05f, true));
        g.fillAll();

        // top bar
        drawGlass (g, { 12.0f, 6.0f, 1156.0f, 36.0f }, 18.0f);
        g.setColour (kInk);
        g.setFont (bFont (13.0f));
        g.drawText ("B TRIGGER", 330, 6, 520, 36, Justification::centred, false);
    }

    void paintBasic (juce::Graphics& g)
    {
        drawGlass (g, { 240.0f, 10.0f, 152.0f, 254.0f }, 20.0f);
        drawGlass (g, { 1066.0f, 10.0f, 96.0f, 272.0f }, 20.0f);

        g.setColour (kInk);
        g.setFont (bFont (16.0f));
        g.drawText ("INPUT", 240, 14, 76, 22, Justification::centred, false);
        g.drawText ("OUTPUT", 1066, 14, 96, 22, Justification::centred, false);

        g.setFont (bFont (12.0f));
        g.drawText ("VOLUME", 240, 156, 76, 16, Justification::centred, false);
        const char* dets[3] = { "LOW CUT", "HIGH CUT", "SUPPRESS" };
        for (int r = 0; r < 3; ++r)
            g.drawText (dets[r], 316, 20 + r * 76, 76, 14, Justification::centred, false);
        g.drawText ("VOLUME", 1066, 122, 96, 16, Justification::centred, false);
        g.drawText ("MIX", 1066, 198, 96, 16, Justification::centred, false);

        g.setFont (bFont (14.0f));
        const char* names[4] = { "SENSITIVITY", "RETRIGGER", "DETAIL", "VELOCITY" };
        for (int r = 0; r < 4; ++r)
            g.drawText (names[r], 886, 24 + r * 56, 178, 18, Justification::centredLeft, false);
    }

private:
    void timerCallback() override
    {
        auto db = [] (float peak) { return Decibels::gainToDecibels (peak, -90.0f); };
        inMeter.setLevels (db (proc.inPeak[0].load()), db (proc.inPeak[1].load()));
        outMeter.setLevels (db (proc.outPeak[0].load()), db (proc.outPeak[1].load()));
        wave.repaint();

        const int rev = proc.layerRevision.load();
        if (rev != seenRevision)
        {
            seenRevision = rev;
            for (auto& s : strips)
                if (s != nullptr)
                    s->repaint();
        }

        const int srev = proc.structureRevision.load();
        if (srev != seenStructure)
            rebuildStrips();

        const bool replace = replaceBtn.getToggleState();
        const float a = replace ? 0.4f : 1.0f;
        if (kMix.slider.getAlpha() != a)
        {
            kMix.slider.setAlpha (a);
            kMix.pill.setAlpha (a);
            kMix.slider.setEnabled (! replace);
        }
        addLayerBtn.setEnabled (proc.activeLayerCount() < BTriggerProcessor::kLayers);
        syncTopBar();
    }

    // keeps the A/B, copy and page buttons in step with the processor (it can change from a project load or the host)
    void syncTopBar()
    {
        const int ab = proc.currentAB();
        abA.setToggleState (ab == 0, dontSendNotification);
        abB.setToggleState (ab == 1, dontSendNotification);
        const String copyText = ab == 0 ? "COPY TO B" : "COPY TO A";
        if (copyBtn.getButtonText() != copyText)
            copyBtn.setButtonText (copyText);

        const bool adv = proc.advancedPage.load();
        basicBtn.setVisible (adv);
        if (basicPage.isVisible() == adv)
        {
            basicPage.setVisible (! adv);
            advPage.setVisible (adv);
        }
    }

    void setAdvanced (bool on)
    {
        proc.advancedPage = on;
        syncTopBar();
    }

    bool keyPressed (const KeyPress& k) override
    {
        const auto m = k.getModifiers();
        if (m.isCtrlDown() && m.isAltDown() && (k.getKeyCode() == 'V' || k.getKeyCode() == 'v' || k.getTextCharacter() == 'v'))
        {
            setAdvanced (! proc.advancedPage.load());
            return true;
        }
        return false;
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (e.mods.isCtrlDown() && e.mods.isAltDown() && e.y < kBarH)
            setAdvanced (! proc.advancedPage.load());
        else
            grabKeyboardFocus();
    }

    void rebuildStrips()
    {
        seenStructure = proc.structureRevision.load();
        const int keepX = stripView.getViewPositionX();
        strips.clear();

        int n = 0;
        for (int slot = 0; slot < BTriggerProcessor::kLayers; ++slot)
        {
            if (! proc.isLayerActive (slot))
                continue;
            auto strip = std::make_unique<LayerStrip> (proc, slot);
            strip->setBounds (n * 231, 0, 225, 224);
            strip->onRemove = [this, slot] { proc.removeLayer (slot); };
            stripHolder.addAndMakeVisible (*strip);
            strips.push_back (std::move (strip));
            ++n;
        }
        for (auto& s : strips)
            s->setRemovable (n > 1);

        stripHolder.setSize (jmax (918, n * 231 - 6), 224);
        stripView.setViewPosition (jmin (keepX, jmax (0, stripHolder.getWidth() - 918)), 0);
    }

    BTriggerProcessor& proc;
    LibraryPanel library;
    LedMeter inMeter, outMeter;
    WaveView wave;
    TextButton abA { "A" }, abB { "B" }, copyBtn { "COPY TO B" }, resetBtn { "RESET" }, basicBtn { "BACK TO BASIC" };
    TextButton bypassBtn { "BYPASS" }, aboutBtn { "ABOUT" };
    AboutPanel about;
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;
    bool resetArmed = false;
    OverlayPage basicPage;
    AdvancedPage advPage { proc };
    TextButton trigBtn { String::fromUTF8 ("\xe2\x96\xb6 TRIGGER") };
    TextButton replaceBtn { "REPLACE ORIGINAL" }, addLayerBtn { String::fromUTF8 ("\xef\xbc\x8b ADD LAYER") };
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> replaceAtt;
    KnobUnit kIn, kSens, kRetr, kDet, kVel, kOut, kMix, kLow, kHigh, kSup;
    Viewport stripView;
    Component stripHolder;
    std::vector<std::unique_ptr<LayerStrip>> strips;
    int seenRevision = -1, seenStructure = -1;
};

// ----------------------------------------------------------------------------------------------

BTriggerEditor::BTriggerEditor (BTriggerProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    content = std::make_unique<Content> (proc, look);
    addAndMakeVisible (*content);

    setResizable (true, true);
    setResizeLimits (kDesignW / 2, kDesignH / 2, kDesignW * 2, kDesignH * 2);
    getConstrainer()->setFixedAspectRatio ((double) kDesignW / (double) kDesignH);
    setSize (kDesignW, kDesignH);
}

BTriggerEditor::~BTriggerEditor() = default;

void BTriggerEditor::resized()
{
    const float scale = (float) getWidth() / (float) kDesignW;
    content->setTransform (juce::AffineTransform::scale (scale));
    content->setBounds (0, 0, kDesignW, kDesignH);
}
