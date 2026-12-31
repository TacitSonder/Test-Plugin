#include "PluginProcessor.h"
#include "PluginEditor.h"

SamplerProcessor::SamplerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (auto& l : layers)
    {
        l = std::make_unique<Layer> (perfMonitor);
        l->library.addListener (this);
    }
}

SamplerProcessor::~SamplerProcessor()
{
    for (auto& l : layers)
        l->library.removeListener (this);
}

void SamplerProcessor::prepareToPlay (double rate, int)
{
    sampleRate = rate > 0.0 ? rate : 44100.0;
    sequencer.reset();
    perfMonitor.prepare (sampleRate);

    applyPlayOptions();

    for (auto& l : layers)
        l->engine.prepare (sampleRate);
}

bool SamplerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet().isDisabled();
}

void SamplerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const auto start = perf::Monitor::now();

    TriggerSequencer::Settings settings;
    settings.burst = burst.load (std::memory_order_relaxed);
    settings.intervalSamples = (double) burstMs.load (std::memory_order_relaxed) * 0.001 * sampleRate;
    settings.tailOnRelease = tailOnRelease.load (std::memory_order_relaxed);

    if (sequencer.process (midi, buffer.getNumSamples(), settings, mainEvents, tailEvents))
        perfMonitor.record (perf::Id::TriggerLatency, perf::Monitor::now() - pressTicks.load (std::memory_order_relaxed));

    applyPlayOptions();

    // The first cell clears the buffer, every other cell adds its sound on top.
    int voices = 0;

    for (int i = 0; i < layercfg::kCount; ++i)
    {
        auto& engine = layers[(size_t) i]->engine;
        engine.process (buffer, layercfg::tabOf (i) == layercfg::kTailTab ? tailEvents : mainEvents, i == 0);
        voices += engine.getNumActiveVoices();
    }

    perfMonitor.recordAudioBlock (perf::Monitor::now() - start, buffer.getNumSamples(), voices);
}

juce::uint32 SamplerProcessor::getAudibleMask() const noexcept
{
    juce::uint32 muted = 0, soloed = 0;

    for (int i = 0; i < layercfg::kCount; ++i)
    {
        const auto& p = layers[(size_t) i]->params;
        const auto t = (size_t) layercfg::tabOf (i);

        if (p.mute.load (std::memory_order_relaxed) || tabMute[t].load (std::memory_order_relaxed))  muted |= 1u << i;
        if (p.solo.load (std::memory_order_relaxed) || tabSolo[t].load (std::memory_order_relaxed))  soloed |= 1u << i;
    }

    const juce::uint32 all = (1u << layercfg::kCount) - 1u;
    return (soloed != 0 ? soloed : all) & ~muted;
}

void SamplerProcessor::applyPlayOptions() noexcept
{
    const bool samples = randomSample.load (std::memory_order_relaxed), mods = randomMod.load (std::memory_order_relaxed);
    const auto mask = getAudibleMask();

    for (int i = 0; i < layercfg::kCount; ++i)
        layers[(size_t) i]->engine.setPlayOptions (samples, mods, (mask & (1u << i)) != 0);
}

void SamplerProcessor::pressPlay() noexcept
{
    pressTicks.store (perf::Monitor::now(), std::memory_order_relaxed);
    sequencer.press();
}

juce::AudioProcessorEditor* SamplerProcessor::createEditor()
{
    return new SamplerEditor (*this);
}

// ---- project state: files + selection + speed/level per layer, window size, zoom, active tab ----
void SamplerProcessor::sampleLibraryChanged()
{
    const juce::ScopedLock sl (stateLock);

    for (size_t i = 0; i < layers.size(); ++i)
    {
        stateFiles[i] = layers[i]->library.getState();
        stateSelected[i] = layers[i]->library.getSelected();
    }
}

void SamplerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement xml ("SampleDropState");
    xml.setAttribute ("version", 3);
    xml.setAttribute ("burst", burst.load());
    xml.setAttribute ("burstMs", burstMs.load());
    xml.setAttribute ("tailOnRelease", tailOnRelease.load());
    xml.setAttribute ("randomSample", randomSample.load());
    xml.setAttribute ("randomMod", randomMod.load());

    for (int t = 0; t < layercfg::kTabs; ++t)
    {
        xml.setAttribute ("mute" + juce::String (t), isTabMuted (t));
        xml.setAttribute ("solo" + juce::String (t), isTabSoloed (t));
    }
    xml.setAttribute ("width", editorWidth.load());
    xml.setAttribute ("height", editorHeight.load());
    xml.setAttribute ("scale", scaleMs.load());
    xml.setAttribute ("tab", activeTab.load());

    {
        const juce::ScopedLock sl (stateLock);

        for (size_t i = 0; i < layers.size(); ++i)
        {
            auto* layer = xml.createNewChildElement ("Layer");
            layer->setAttribute ("index", layercfg::tabOf ((int) i));     // index = tab (as in older projects)
            layer->setAttribute ("cell", layercfg::cellOf ((int) i));
            layer->setAttribute ("selected", stateSelected[i]);

            for (const auto& f : stateFiles[i])
            {
                auto* e = layer->createNewChildElement ("Sample");
                e->setAttribute ("path", f.path);
                e->setAttribute ("start", f.start);
                e->setAttribute ("end", f.end);
                e->setAttribute ("delay", (double) f.delayMs);
            }
        }
    }

    for (size_t i = 0; i < layers.size(); ++i)                    // parameters have their own lock
        if (auto* layer = xml.getChildElement ((int) i))
            layers[i]->params.saveTo (*layer);

    copyXmlToBinary (xml, destData);
}

void SamplerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml == nullptr || ! xml->hasTagName ("SampleDropState"))
        return;

    editorWidth.store (xml->getIntAttribute ("width", editorWidth.load()));
    editorHeight.store (xml->getIntAttribute ("height", editorHeight.load()));
    scaleMs.store (juce::jlimit (100, 5000, xml->getIntAttribute ("scale", scaleMs.load())));
    activeTab.store (juce::jlimit (0, layercfg::kTabs - 1, xml->getIntAttribute ("tab", 0)));
    setBurst (xml->getBoolAttribute ("burst", false));
    setBurstMs (xml->getIntAttribute ("burstMs", 100));
    setTailOnRelease (xml->getBoolAttribute ("tailOnRelease", false));
    setRandomSample (xml->getBoolAttribute ("randomSample", false));
    setRandomMod (xml->getBoolAttribute ("randomMod", false));

    for (int t = 0; t < layercfg::kTabs; ++t)
    {
        setTabMuted (t, xml->getBoolAttribute ("mute" + juce::String (t), false));
        setTabSoloed (t, xml->getBoolAttribute ("solo" + juce::String (t), false));
    }

    std::vector<LayerRestore> restore (layers.size());

    for (auto* layer : xml->getChildIterator())
    {
        const int tab = layer->getIntAttribute ("index", -1);
        const int cell = layer->getIntAttribute ("cell", 0);       // older projects: one cell per tab

        if (! layer->hasTagName ("Layer") || tab < 0 || tab >= layercfg::kTabs || cell < 0 || cell >= layercfg::kCellsPerTab)
            continue;

        const int index = tab * layercfg::kCellsPerTab + cell;

        auto& r = restore[(size_t) index];
        r.selected = layer->getIntAttribute ("selected", 0);
        r.xml = std::make_shared<juce::XmlElement> (*layer);

        for (auto* child : layer->getChildIterator())
            if (child->hasTagName ("Sample"))
                r.files.push_back ({ child->getStringAttribute ("path"),
                                     child->getIntAttribute ("start", -1),
                                     child->getIntAttribute ("end", -1),
                                     (float) child->getDoubleAttribute ("delay", 0.0) });
    }

    // The libraries and the parameter editors live on the message thread; hosts may call this from elsewhere.
    if (juce::MessageManager::getInstance()->isThisTheMessageThread())
    {
        restoreOnMessageThread (restore);
    }
    else
    {
        juce::MessageManager::callAsync ([weak = juce::WeakReference<SamplerProcessor> (this), restore]
        {
            if (auto* p = weak.get())
                p->restoreOnMessageThread (restore);
        });
    }
}

void SamplerProcessor::restoreOnMessageThread (const std::vector<LayerRestore>& restore)
{
    for (size_t i = 0; i < layers.size() && i < restore.size(); ++i)
    {
        layers[i]->library.restore (restore[i].files, restore[i].selected);

        if (restore[i].xml != nullptr)
            layers[i]->params.loadFrom (*restore[i].xml);
    }

    sendChangeMessage();                    // the editor re-reads toggles and mute / solo
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SamplerProcessor();
}
