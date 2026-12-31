#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Layer.h"
#include "PerfMonitor.h"

#include <array>
#include <memory>

class SamplerProcessor : public juce::AudioProcessor,
                         public juce::ChangeBroadcaster,      // play settings were loaded from a project
                         private SampleLibrary::Listener
{
public:
    SamplerProcessor();
    ~SamplerProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Sample Drop"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // used by the editor (layer 0 is the default, so single-layer code keeps working)
    SamplerEngine& getEngine (int i) noexcept      { return layers[(size_t) i]->engine; }
    void pressPlay() noexcept;                                        // the "Play" button goes down
    void releasePlay() noexcept       { sequencer.release(); }        // ... and up
    void triggerFromGui() noexcept    { pressPlay(); releasePlay(); } // a click

    bool isRandomSample() const noexcept       { return randomSample.load(); }
    void setRandomSample (bool b) noexcept     { randomSample.store (b); }
    bool isRandomMod() const noexcept          { return randomMod.load(); }        // level and speed
    void setRandomMod (bool b) noexcept        { randomMod.store (b); }
    bool isTabMuted (int t) const noexcept     { return tabMute[(size_t) t].load(); }
    bool isTabSoloed (int t) const noexcept    { return tabSolo[(size_t) t].load(); }
    void setTabMuted (int t, bool b) noexcept  { tabMute[(size_t) t].store (b); }
    void setTabSoloed (int t, bool b) noexcept { tabSolo[(size_t) t].store (b); }
    // Bit i = cell i is heard. Mute wins; if anything is soloed only soloed cells / tabs play.
    juce::uint32 getAudibleMask() const noexcept;

    static constexpr int kMinBurstMs = 30, kMaxBurstMs = 400;
    bool isBurst() const noexcept              { return burst.load(); }
    void setBurst (bool b) noexcept            { burst.store (b); }
    int getBurstMs() const noexcept            { return burstMs.load(); }
    void setBurstMs (int ms) noexcept          { burstMs.store (juce::jlimit (kMinBurstMs, kMaxBurstMs, ms)); }
    bool isTailOnRelease() const noexcept      { return tailOnRelease.load(); }
    void setTailOnRelease (bool b) noexcept    { tailOnRelease.store (b); }
    SampleLibrary& getLibrary (int layer = 0) noexcept   { return layers[(size_t) layer]->library; }
    LayerParams& getLayer (int layer = 0) noexcept       { return layers[(size_t) layer]->params; }   // speed + level
    perf::Monitor& getPerf() noexcept                    { return perfMonitor; }
    int getEditorWidth() const noexcept     { return editorWidth.load(); }
    int getEditorHeight() const noexcept    { return editorHeight.load(); }
    void setEditorSize (int w, int h) noexcept { editorWidth.store (w); editorHeight.store (h); }
    int getScaleMs() const noexcept         { return scaleMs.load(); }       // timeline zoom, saved with the project
    void setScaleMs (int ms) noexcept       { scaleMs.store (ms); }
    int getActiveTab() const noexcept       { return activeTab.load(); }     // which layer's tab is showing
    void setActiveTab (int i) noexcept      { activeTab.store (i); }

private:
    struct LayerRestore
    {
        std::vector<SampleLibrary::FileState> files;
        int selected = 0;
        std::shared_ptr<juce::XmlElement> xml;        // the layer's <Speed>/<Level> parameters
    };

    void sampleLibraryChanged() override;   // keeps a copy of the state that is safe to read from any thread
    void restoreOnMessageThread (const std::vector<LayerRestore>&);

    // Declaration order matters: the monitor must outlive the layers.
    perf::Monitor perfMonitor;
    std::array<std::unique_ptr<Layer>, (size_t) layercfg::kCount> layers;

    std::atomic<int> editorWidth { 1200 }, editorHeight { 860 }, scaleMs { 1000 }, activeTab { 0 };

    TriggerSequencer sequencer;
    TriggerList mainEvents, tailEvents;                       // audio thread
    std::atomic<bool> burst { false }, tailOnRelease { false };
    std::atomic<bool> randomSample { false }, randomMod { false };
    std::array<std::atomic<bool>, (size_t) layercfg::kTabs> tabMute {}, tabSolo {};
    void applyPlayOptions() noexcept;                         // hands toggles and mute / solo to the engines
    std::atomic<int> burstMs { 100 };
    std::atomic<juce::int64> pressTicks { 0 };
    double sampleRate = 44100.0;                              // audio thread / prepare

    juce::CriticalSection stateLock;       // never taken on the audio thread
    std::array<std::vector<SampleLibrary::FileState>, (size_t) layercfg::kCount> stateFiles;
    std::array<int, (size_t) layercfg::kCount> stateSelected {};

    JUCE_DECLARE_WEAK_REFERENCEABLE (SamplerProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SamplerProcessor)
};
