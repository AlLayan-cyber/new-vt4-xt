#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "ui/LicensePanel.h"
#include "ui/Faceplate.h"
#include "ui/LookAndFeel.h"
#include "ui/RearPanel.h"
#include "ui/Screen.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

// Builds display models off the message thread (a new unit or sample rate
// means a complete device, ≈ 0.1 s of computation). Only the latest request
// is built; while a knob keeps turning nothing is built (debounce), and a
// build that is overtaken is cancelled. take() hands over the finished model.
class DisplayModelBuilder
{
public:
    struct Key
    {
        double osRate = 0.0, hostRate = 0.0;
        int osOrder = 0;
        uint32_t serial = 0;
        double tolerance = -1.0;
        bool matched = false;
        int amp = 0;
        bool operator== (const Key& o) const noexcept
        {
            return osRate == o.osRate && hostRate == o.hostRate && osOrder == o.osOrder
                && serial == o.serial && tolerance == o.tolerance && matched == o.matched && amp == o.amp;
        }
        bool operator!= (const Key& o) const noexcept { return ! (*this == o); }
    };

    DisplayModelBuilder() : worker ([this] { run(); }) {}
    ~DisplayModelBuilder()
    {
        cancel.store (true);
        { std::lock_guard<std::mutex> l (m); quit = true; }
        cv.notify_all();
        worker.join();
    }

    void request (const Key& k, const vt4::DeviceParams& p, bool immediate)
    {
        {
            std::lock_guard<std::mutex> l (m);
            wantKey = k; wantParams = p; pending = true; wantNow = immediate; ++seq;
            if (building) cancel.store (true);
        }
        cv.notify_all();
    }

    std::unique_ptr<vt4::DisplayModel> take (Key& k)
    {
        std::lock_guard<std::mutex> l (m);
        k = doneKey;
        return std::move (done);
    }

private:
    void run()
    {
        vt4diag::lowerCurrentThreadPriority();
        vt4::tlBuildCancel = &cancel;
        for (;;)
        {
            Key k; vt4::DeviceParams p;
            {
                std::unique_lock<std::mutex> l (m);
                cv.wait (l, [this] { return quit || pending; });
                if (quit) return;
                // debounce: wait until the knob rests
                unsigned seen = seq;
                while (! wantNow && cv.wait_for (l, std::chrono::milliseconds (120), [&] { return quit || seq != seen; }))
                {
                    if (quit) return;
                    seen = seq;
                }
                if (quit) return;
                k = wantKey; p = wantParams; pending = false; wantNow = false;
                cancel.store (false);
                building = true;
            }
            const double t0 = vt4diag::nowMs();
            auto model = std::make_unique<vt4::DisplayModel>();
            model->prepare (k.osRate, k.hostRate, p);
            if (! cancel.load())
                model->setOversamplingResponse (VT4AudioProcessor::oversamplingResponseFor (k.hostRate, k.osOrder, *model));
            const double ms = vt4diag::nowMs() - t0;
            std::lock_guard<std::mutex> l (m);
            building = false;
            if (quit) return;
            if (cancel.load()) { vt4diag::log ("display: build cancelled after " + juce::String (juce::roundToInt (ms)) + " ms"); continue; }
            done = std::move (model);
            doneKey = k;
            vt4diag::log ("display: model built in " + juce::String (juce::roundToInt (ms)) + " ms");
        }
    }

    std::mutex m;
    std::condition_variable cv;
    Key wantKey, doneKey;
    vt4::DeviceParams wantParams;
    bool pending = false, quit = false, wantNow = false, building = false;
    unsigned seq = 0;
    std::atomic<bool> cancel { false };
    std::unique_ptr<vt4::DisplayModel> done;
    std::thread worker;
};

class VT4AudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    void setRearShown (bool shown);
    void showLicensePanel() { licensePanel.show (proc.licenceStatus); }
    explicit VT4AudioProcessorEditor (VT4AudioProcessor&);
    ~VT4AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;

    // the screen's model is built and matches the processor's unit (tests)
    bool screenModelCurrent() const { return model.ready() && model.sameUnit (proc.currentParams()); }

private:
    void timerCallback() override;
    void chooseRenderer();
    void setScreenOpen (bool open);
    void copyAtoB();
    void updateAudition (const vt4::DeviceParams&);

    VT4AudioProcessor& proc;
    vt4ui::VT4LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 700 };

    vt4::DisplayModel model;
    juce::Component content;                  // design space, scaled to the window
    vt4ui::Faceplate faceplate;
    vt4ui::Screen screen;
    vt4ui::RearPanel rear;
    vt4ui::LicenseLine licenseLine;
    vt4ui::LicensePanel licensePanel;

    bool screenOpen = true, rearShown = false;
    bool resizeSettlePending = false;
    DisplayModelBuilder modelBuilder;
    juce::ComponentPeer* rendererPeer = nullptr;
    double lastTick = 0.0;
    DisplayModelBuilder::Key modelKey, requestedKey;
    int lastAudMode = -1, lastAudSet = -1, lastAudBand = -1;
    vt4::DeviceParams lastSoloParams;
    float vuL = 0.0f, vuR = 0.0f;
    int peakHoldL = 0, peakHoldR = 0;
    float stressLamp = 0.0f;
    std::unique_ptr<juce::ComponentBoundsConstrainer> constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VT4AudioProcessorEditor)
};
