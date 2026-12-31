#pragma once

#include <juce_events/juce_events.h>

#include "Envelope.h"
#include "PerfMonitor.h"

// One modulatable parameter of a layer (speed or level): either a knob value or an envelope
// that plays over the length of the sound. Message thread edits, audio thread reads.
class ModParam
{
public:
    enum class Kind { Speed, Level };

    ModParam (Kind, perf::Monitor&);

    Kind getKind() const noexcept         { return kind; }
    // The knob and the envelope axis work in "units": speed as a ratio (x0.25 .. x4, logarithmic) and
    // level in dB (-60 .. 0, the bottom of the range is silence). Level positions (knob travel and
    // envelope height, 0..1) follow an amplitude taper: every halving of the position is -6 dB
    // (100 % = 0 dB, 50 % = -6 dB, 25 % = -12 dB, 12.5 % = -18 dB). The audio thread only
    // ever sees the converted value: the speed ratio or a linear gain.
    // Set to 6.0206 for "gain = position" exactly.
    static constexpr double kDbPerHalving = 6.0;
    static double levelDbFromPosition (double p) noexcept;      // 0..1 -> -60..0 dB
    static double levelPositionFromDb (double db) noexcept;     // inverse

    float getMin() const noexcept         { return kind == Kind::Speed ? 0.25f : -60.0f; }
    float getMax() const noexcept         { return kind == Kind::Speed ? 4.0f : 0.0f; }
    float getDefault() const noexcept     { return kind == Kind::Speed ? 1.0f : 0.0f; }
    // The knob travels getMin() .. getMax(); a typed LEVEL may go higher (a boost).
    float getKnobMax() const noexcept     { return kind == Kind::Speed ? 4.0f : kMaxBoostDb; }
    static constexpr float kMaxBoostDb = 24.0f;

    // Randomisation on each play: +/- this much (level in dB, speed in semitones). 0 = none.
    static constexpr float kMaxRandomRange = 24.0f;
    float getRandomRange() const noexcept      { return randomRange.load (std::memory_order_relaxed); }
    void setRandomRange (float r) noexcept     { randomRange.store (juce::jlimit (0.0f, kMaxRandomRange, r), std::memory_order_relaxed); }
    float unitsFromNorm (double p) const noexcept;                                          // envelope height 0..1 -> units
    double toNorm (float units) const noexcept;
    float toAudio (float units) const noexcept;                                             // units -> speed ratio / linear gain
    float fromNorm (double p) const noexcept { return toAudio (unitsFromNorm (p)); }        // envelope height -> audio value

    // knob and mode: single atomics, readable from any thread
    float getKnob() const noexcept        { return knob.load (std::memory_order_relaxed); }                // in units
    float getAudioValue() const noexcept  { return audioValue.load (std::memory_order_relaxed); }          // what the engine uses
    void setKnob (float units) noexcept
    {
        units = juce::jlimit (getMin(), getKnobMax(), units);
        if (knob.exchange (units, std::memory_order_relaxed) != units)
            revision.fetch_add (1, std::memory_order_relaxed);
        audioValue.store (toAudio (units), std::memory_order_relaxed);
    }
    bool isEnvelopeMode() const noexcept  { return envelopeMode.load (std::memory_order_relaxed); }
    void setEnvelopeMode (bool b) noexcept
    {
        if (envelopeMode.exchange (b, std::memory_order_relaxed) != b)
            revision.fetch_add (1, std::memory_order_relaxed);
    }

    // Changes whenever the knob, the mode or the envelope changes. Lets the UI rebuild only what is stale.
    juce::uint32 getRevision() const noexcept { return revision.load (std::memory_order_relaxed); }

    // Message thread only: a copy of the table the engine plays, for drawing.
    const mod::EnvTable& getUiTable() const noexcept { return uiTable; }

    // envelope: edited on the message thread; rebuilds the table and publishes it lock-free
    mod::Envelope getDefaultEnvelope() const;               // flat at x1 (speed) / gate (level)
    mod::Envelope getEnvelope() const;
    void setEnvelope (const mod::Envelope&);

    // audio thread: newest table. Call once per block.
    const mod::EnvTable& readTable() noexcept { return table.read(); }

private:
    Kind kind;
    perf::Monitor& perfMon;
    std::atomic<float> knob { 1.0f }, audioValue { 1.0f };
    std::atomic<bool> envelopeMode { false };
    std::atomic<float> randomRange { 0.0f };
    std::atomic<juce::uint32> revision { 0 };
    mod::EnvTable uiTable;                              // message thread
    mutable juce::CriticalSection lock;                 // message-thread side only (never taken by the audio thread)
    mod::Envelope envelope;
    mod::TripleBuffer<mod::EnvTable> table;
};

// Everything one layer exposes for modulation. A layer is one bank of samples; today the plugin
// has a single layer, and each future layer simply owns its own LayerParams.
class LayerParams : public juce::ChangeBroadcaster
{
public:
    explicit LayerParams (perf::Monitor& pm) : speed (ModParam::Kind::Speed, pm), level (ModParam::Kind::Level, pm) {}

    ModParam speed, level;
    std::atomic<bool> mute { false }, solo { false };        // of this cell

    void saveTo (juce::XmlElement& layerElement) const;     // adds <Speed> and <Level> children
    void loadFrom (const juce::XmlElement& layerElement);   // message thread; notifies listeners
};
