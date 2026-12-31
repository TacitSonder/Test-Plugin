#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include "LayerParams.h"
#include "PerfMonitor.h"
#include "SampleLibrary.h"
#include "Trigger.h"

#include <array>
#include <atomic>

// The real-time part. Everything here runs on the audio thread: no locks, no
// allocation, no reference counting, no virtual calls.
//
// Behaviour:
//  * Any MIDI note-on starts the currently selected file at its original speed
//    (the note number does not change the pitch).
//  * Only the selected region of the file plays. If the region starts or ends
//    inside the file, a very short fade (kFadeFrames) hides the cut.
//  * The layer's SPEED and LEVEL are applied live: each is a knob value or an envelope over the sound.
//  * Velocity scales the volume.
//  * Note-off is ignored: one-shot, the region plays to its end.
//  * CC 120 / CC 123 (all sound off / all notes off) stop everything.
//  * 32 voices; when all are busy the oldest audible voice is faded out (~5 ms) and reused.
//  * In the plugin, TriggerSequencer decides when to start (burst, fire on release); the
//    MidiBuffer overload of process() is the plain one-shot behaviour.
//  * The GUI "Play" button calls requestTrigger(): same as a note-on of kGuiNote.
class SamplerEngine
{
public:
    static constexpr int kMaxVoices  = 32;
    static constexpr int kFadeFrames = 64;     // ~1.3 ms at 48 kHz
    static constexpr int kGuiNote    = 60;     // middle C
    static constexpr int kGuiVelocity = 100;
    static constexpr int kStealFrames = 256;
    static constexpr int kModChunk   = 32;     // frames between envelope look-ups while an envelope is active

    SamplerEngine (SampleLibrary&, LayerParams&, perf::Monitor&);

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    // clearBuffer = false adds this layer's sound to what is already in the buffer (layers are summed).
    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, bool clearBuffer = true) noexcept;
    // The same with ready-made events (sorted by offset).
    void process (juce::AudioBuffer<float>& buffer, const TriggerList&, bool clearBuffer) noexcept;

    // Any thread, lock-free. The note starts at the beginning of the next audio block.
    void requestTrigger() noexcept
    {
        triggerTicks.store (perf::Monitor::now(), std::memory_order_relaxed);
        triggerCount.fetch_add (1, std::memory_order_release);
    }

    // Audio thread, before process(). Random choices are made once per voice, when it starts.
    void setPlayOptions (bool pickRandomSample, bool randomiseLevelAndSpeed, bool isAudible) noexcept
    {
        randomSample = pickRandomSample;
        randomMod = randomiseLevelAndSpeed;
        audible = isAudible;                    // false: voices keep running silently (mute / solo)
    }

    // What the latest voice started with, for the UI: written by the audio thread as one atomic
    // word (no lock, no message posted). Only written while a random option is on.
    struct Shot
    {
        bool valid = false;
        int slot = 0;                               // which file of the bank
        float levelDb = 0.0f, semitones = 0.0f;     // random offsets
    };
    juce::uint64 getLastShot() const noexcept      { return lastShot.load (std::memory_order_relaxed); }
    void clearLastShot() noexcept                  { lastShot.store (0, std::memory_order_relaxed); }
    static Shot unpackShot (juce::uint64) noexcept;

    int getNumActiveVoices() const noexcept { return activeVoices; }

private:
    struct Voice
    {
        const SampleData* sample = nullptr;   // nullptr = free
        double pos = 0.0;                     // read position, in source frames
        double end = 0.0;                     // end of the region (exclusive)
        double startPos = 0.0;                // start of the region
        double invRegion = 0.0;               // 1 / region length: position -> 0..1 for the envelopes
        double fadeInEnd = 0.0;               // fade-in runs startPos .. fadeInEnd (== startPos: none)
        double fadeOutStart = 0.0;            // fade-out runs fadeOutStart .. end   (== end: none)
        double invFade = 0.0;                 // 1 / fade length in source frames
        double baseInc = 1.0;                 // file rate / host rate; multiplied by the speed
        float gain = 1.0f;                    // velocity
        int delay = 0;                        // output frames still to wait before the sound starts
        juce::uint64 age = 0;
    };

    // Layer parameters as read at the start of the current block.
    struct BlockMod
    {
        double speedKnob = 1.0;
        const mod::EnvTable* speedTable = nullptr;   // non-null = envelope mode
        const mod::EnvTable* levelTable = nullptr;
        float levelStart = 1.0f;                     // knob level at the first frame of the current segment
        float levelSlope = 0.0f;                     // knob level change per output frame (smooths knob moves)

        double speedAt (double x) const noexcept { return speedTable != nullptr ? (double) speedTable->at (x) : speedKnob; }
    };

    // `left` / `right` point at the event's position, with `room` samples after it.
    void startVoice (int velocity, float* left, float* right, int offset, int room) noexcept;
    void fadeOutStolen (const Voice&, float* left, float* right, int offset, int room) noexcept;
    void stopVoice (Voice&) noexcept;
    const SampleData* chooseSample (int& slot) noexcept;
    void dropStaleVoices() noexcept;
    void renderSegment (float* left, float* right, int numSamples, int offsetInBlock) noexcept;
    void renderVoice (Voice&, float* left, float* right, int numSamples) noexcept;

    SampleLibrary& library;
    LayerParams& params;
    perf::Monitor& perfMon;
    BlockMod bm;
    float levelPrev = 1.0f;
    std::array<Voice, kMaxVoices> voices;
    double hostSampleRate = 44100.0;
    juce::uint64 ageCounter = 0;
    int activeVoices = 0;

    std::atomic<juce::uint32> triggerCount { 0 };
    std::atomic<juce::int64> triggerTicks { 0 };
    juce::uint32 lastTriggerCount = 0;
    bool randomSample = false, randomMod = false, audible = true;
    float mutePrev = 1.0f, muteStart = 1.0f, muteSlope = 0.0f;     // mute / solo gain, ramped over one block
    juce::Random random;
    const SampleData* lastRandom = nullptr;      // only compared, never read
    std::atomic<juce::uint64> lastShot { 0 };
    TriggerList scratch;                        // used by the MidiBuffer overload
};
