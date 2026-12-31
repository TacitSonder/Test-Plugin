#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <bitset>

// When do sounds start? MIDI notes and the Play button both act as a "gate": pressing fires,
// burst mode keeps firing at a fixed rate while held, and the tail tab can wait for the release.
// Everything is sample-accurate on the audio thread; no timers, no locks, no allocation.

struct TriggerEvent
{
    int offset = 0;       // sample position in the block
    int velocity = 0;     // 0 = stop all sound
};

struct TriggerList
{
    static constexpr int kMax = 256;
    std::array<TriggerEvent, kMax> events;
    int size = 0;

    void add (int offset, int velocity) noexcept
    {
        if (size < kMax)
            events[(size_t) size++] = { offset, velocity };
    }
};

class TriggerSequencer
{
public:
    static constexpr int kGuiVelocity = 100;

    struct Settings
    {
        bool burst = false;
        double intervalSamples = 4800.0;
        bool tailOnRelease = false;
    };

    // Message thread. One counter holds the whole button history: odd = down.
    void press() noexcept     { if ((gui.load() & 1u) == 0) gui.fetch_add (1); }
    void release() noexcept   { if ((gui.load() & 1u) != 0) gui.fetch_add (1); }

    void reset() noexcept
    {
        lastGui = gui.load();
        guiHeld = false;
        clearNotes();
    }

    // Audio thread. `main` is for the normal tabs, `tail` for the tail tab.
    // Returns true if the Play button was pressed since the previous block.
    bool process (const juce::MidiBuffer& midi, int numSamples, const Settings& s,
                  TriggerList& main, TriggerList& tail) noexcept
    {
        main.size = tail.size = 0;
        countdown = juce::jmin (countdown, s.intervalSamples);
        bool clicked = false;

        const auto now = gui.load();
        for (auto n = juce::jmin (now - lastGui, 8u); n > 0; --n)
        {
            const bool down = ((now - n + 1) & 1u) != 0;
            const bool wasHeld = held();
            guiHeld = down;

            if (down)          { clicked = true; fire (0, kGuiVelocity, s, main, tail); }
            else if (wasHeld)  released (0, s, tail);
        }
        lastGui = now;

        int pos = 0;

        for (const auto meta : midi)
        {
            const int at = juce::jlimit (pos, numSamples, meta.samplePosition);
            repeat (pos, at, s, main, tail);
            pos = at;

            if (meta.numBytes < 3)
                continue;

            const int type = meta.data[0] & 0xF0;
            const auto note = (size_t) (((meta.data[0] & 0x0F) << 7) | (meta.data[1] & 0x7F));

            if (type == 0x90 && meta.data[2] > 0)
            {
                if (! notes[note]) { notes[note] = true; ++numNotes; }
                fire (at, meta.data[2], s, main, tail);
            }
            else if ((type == 0x80 || type == 0x90) && notes[note])
            {
                notes[note] = false;
                --numNotes;
                if (! held()) released (at, s, tail);
            }
            else if (type == 0xB0 && (meta.data[1] == 120 || meta.data[1] == 123))
            {
                guiHeld = false;              // panic: stop everything, and no tail
                clearNotes();
                main.add (at, 0);
                tail.add (at, 0);
            }
        }

        repeat (pos, numSamples, s, main, tail);
        return clicked;
    }

private:
    bool held() const noexcept    { return guiHeld || numNotes > 0; }
    void clearNotes() noexcept    { notes.reset(); numNotes = 0; }

    void fire (int at, int vel, const Settings& s, TriggerList& main, TriggerList& tail) noexcept
    {
        velocity = vel;
        countdown = s.intervalSamples;
        main.add (at, vel);
        if (! s.tailOnRelease) tail.add (at, vel);
    }

    void released (int at, const Settings& s, TriggerList& tail) noexcept
    {
        if (s.tailOnRelease) tail.add (at, velocity);
    }

    // Burst repeats in [from, to).
    void repeat (int from, int to, const Settings& s, TriggerList& main, TriggerList& tail) noexcept
    {
        if (! s.burst || ! held())
            return;

        double t = from + countdown;

        for (; t < to; t += juce::jmax (1.0, s.intervalSamples))
        {
            main.add ((int) t, velocity);
            if (! s.tailOnRelease) tail.add ((int) t, velocity);
        }

        countdown = t - to;
    }

    std::atomic<juce::uint32> gui { 0 };
    juce::uint32 lastGui = 0;
    bool guiHeld = false;
    std::bitset<16 * 128> notes;
    int numNotes = 0, velocity = kGuiVelocity;
    double countdown = 0.0;
};
