#include "SamplerEngine.h"

#include <cmath>

namespace
{
    // Scalar renderer with linear interpolation and a per-sample gain ramp.
    // Used for rate conversion and for the (very short) fade-in / fade-out parts.
    // The source is padded with zero frames, so reading idx + 1 is always safe.
    template <bool Stereo>
    double renderScalar (const float* srcL, const float* srcR, double pos, double inc, int count,
                         float gain, float dGain, float* outL, float* outR) noexcept
    {
        for (int i = 0; i < count; ++i)
        {
            const int idx = (int) pos;
            const float frac = (float) (pos - (double) idx);
            const float l = srcL[idx] + frac * (srcL[idx + 1] - srcL[idx]);

            if constexpr (Stereo)
            {
                const float r = srcR[idx] + frac * (srcR[idx + 1] - srcR[idx]);
                outL[i] += gain * l;
                outR[i] += gain * r;
            }
            else
            {
                const float x = gain * l;
                outL[i] += x;
                outR[i] += x;
            }

            gain += dGain;
            pos += inc;
        }

        return pos;
    }
}

SamplerEngine::SamplerEngine (SampleLibrary& lib, LayerParams& lp, perf::Monitor& pm) : library (lib), params (lp), perfMon (pm) {}

void SamplerEngine::prepare (double sampleRate) noexcept
{
    hostSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    reset();
    levelPrev = params.level.getAudioValue();                                  // no ramp on the first block
    mutePrev = audible ? 1.0f : 0.0f;
    lastTriggerCount = triggerCount.load (std::memory_order_acquire);   // ignore clicks from before
}

void SamplerEngine::reset() noexcept
{
    for (auto& v : voices)
        v.sample = nullptr;
    activeVoices = 0;
}

void SamplerEngine::stopVoice (Voice& v) noexcept
{
    if (v.sample != nullptr)
    {
        v.sample = nullptr;
        --activeVoices;
    }
}

// A sample that was removed from the library must never be read again.
void SamplerEngine::dropStaleVoices() noexcept
{
    if (activeVoices == 0)
        return;

    for (auto& v : voices)
        if (v.sample != nullptr && v.sample->removed.load (std::memory_order_acquire))
            stopVoice (v);
}

// The selected file, or (random mode) any loaded one, not the same one twice in a row.
const SampleData* SamplerEngine::chooseSample (int& slot) noexcept
{
    slot = library.getSelectedForAudio();

    if (! randomSample)
        return library.getForAudio (slot);

    int candidates[SampleLibrary::kMaxSamples];
    int n = 0;

    for (int i = 0; i < SampleLibrary::kMaxSamples; ++i)
        if (const auto* s = library.getForAudio (i))
            if (s != lastRandom)
                candidates[n++] = i;

    slot = n > 0 ? candidates[random.nextInt (n)] : 0;        // n == 0: only one file (or none)
    return lastRandom = library.getForAudio (slot);
}

// bit 63: valid | 32..39: slot | 16..31: level, 0.01 dB | 0..15: pitch, 0.01 semitones
SamplerEngine::Shot SamplerEngine::unpackShot (juce::uint64 v) noexcept
{
    Shot shot;
    shot.valid = (v >> 63) != 0;
    shot.slot = (int) ((v >> 32) & 0xff);
    shot.levelDb = (float) (juce::int16) (juce::uint16) (v >> 16) * 0.01f;
    shot.semitones = (float) (juce::int16) (juce::uint16) v * 0.01f;
    return shot;
}

void SamplerEngine::fadeOutStolen (const Voice& v, float* left, float* right, int offset, int room) noexcept
{
    const SampleData& s = *v.sample;
    const float* srcL = s.audio.getReadPointer (0);
    const float* srcR = s.numChannels > 1 ? s.audio.getReadPointer (1) : srcL;
    const double x = (v.pos - v.startPos) * v.invRegion;
    const double inc = v.baseInc * juce::jmax (0.01, bm.speedAt (x));
    const int fade = juce::jmin (room, kStealFrames);
    const int count = juce::jmin (fade, (int) std::ceil ((v.end - v.pos) / inc));

    if (count <= 0)
        return;

    const float gain = v.gain * (mutePrev + muteSlope * (float) offset) * (bm.levelTable != nullptr ? bm.levelTable->at (x) : levelPrev + bm.levelSlope * (float) offset);

    if (s.numChannels > 1)
        renderScalar<true> (srcL, srcR, v.pos, inc, count, gain, -gain / (float) fade, left, right);
    else
        renderScalar<false> (srcL, srcR, v.pos, inc, count, gain, -gain / (float) fade, left, right);
}

void SamplerEngine::startVoice (int velocity, float* left, float* right, int offset, int room) noexcept
{
    int slot = 0;
    const SampleData* s = chooseSample (slot);

    if (s == nullptr || s->numFrames <= 0)
        return;

    int start = 0, end = 0;
    s->getRegion (start, end);

    if (end - start < 1)
        return;

    Voice* target = nullptr;

    for (auto& v : voices)
        if (v.sample == nullptr) { target = &v; break; }

    if (target == nullptr)
    {
        // Steal the oldest voice that is already sounding. One that is still waiting for its delay
        // is never cut: with a long delay and a fast burst nothing would ever be heard.
        for (auto& v : voices)
            if (v.delay == 0 && (target == nullptr || v.age < target->age))
                target = &v;

        if (target == nullptr)
            return;

        fadeOutStolen (*target, left, right, offset, room);
    }
    else
    {
        ++activeVoices;
    }

    double baseInc = s->sampleRate / hostSampleRate;
    float gain = (float) velocity * (1.0f / 127.0f);
    float levelDb = 0.0f, pitch = 0.0f;                  // this shot's random offsets

    if (randomMod)          // folded into the voice's constants: no cost while it plays
    {
        if (const float db = params.level.getRandomRange(); db > 0.0f)
        {
            levelDb = (2.0f * random.nextFloat() - 1.0f) * db;
            gain *= std::pow (10.0f, levelDb * 0.05f);
        }

        if (const float semitones = params.speed.getRandomRange(); semitones > 0.0f)
        {
            pitch = (2.0f * random.nextFloat() - 1.0f) * semitones;
            baseInc *= std::pow (2.0, (double) pitch / 12.0);
        }
    }

    const double step = baseInc * bm.speedAt (0.0);                      // fade length follows the starting speed

    // Fade only where the region cuts into the audio (not at the true file start/end).
    const bool fadeIn  = start > 0;
    const bool fadeOut = end < s->numFrames;
    const double fadeSrc = (fadeIn || fadeOut)
                               ? juce::jmin ((double) kFadeFrames * step, 0.5 * (double) (end - start))
                               : 0.0;

    target->sample       = s;
    target->pos          = (double) start;
    target->startPos     = (double) start;
    target->end          = (double) end;
    target->invRegion    = 1.0 / (double) (end - start);
    target->fadeInEnd    = fadeIn  ? (double) start + fadeSrc : (double) start;
    target->fadeOutStart = fadeOut ? (double) end - fadeSrc   : (double) end;
    target->invFade      = fadeSrc > 0.0 ? 1.0 / fadeSrc : 0.0;
    target->baseInc      = baseInc;
    target->gain         = gain;

    if (randomSample || randomMod)
    {
        const auto q = [] (float x) { return (juce::uint64) (juce::uint16) (juce::int16) juce::roundToInt (x * 100.0f); };
        lastShot.store ((1ull << 63) | ((juce::uint64) slot << 32) | (q (levelDb) << 16) | q (pitch), std::memory_order_relaxed);
    }
    target->delay        = (int) std::lround ((double) s->delayMs.load (std::memory_order_relaxed) * 0.001 * hostSampleRate);
    target->age          = ++ageCounter;
}

void SamplerEngine::renderVoice (Voice& v, float* left, float* right, int n) noexcept
{
    const SampleData& s = *v.sample;
    const float* srcL = s.audio.getReadPointer (0);
    const float* srcR = s.numChannels > 1 ? s.audio.getReadPointer (1) : srcL;
    const bool stereo = s.numChannels > 1;
    int done = 0;                                     // frames of this segment already handled

    if (v.delay > 0)                                  // start delay: stay silent first
    {
        const int skip = juce::jmin (n, v.delay);
        v.delay -= skip;
        left += skip;
        right += skip;
        n -= skip;
        done = skip;
    }

    // With an envelope active the voice is rendered in short chunks so speed and level can follow
    // it; otherwise a chunk is a whole phase (fade-in, body, fade-out) exactly as without modulation.
    // A silent (muted) voice has no level to follow, only its position.
    const bool silent = muteStart == 0.0f && muteSlope == 0.0f;
    const int maxChunk = (bm.speedTable != nullptr || (bm.levelTable != nullptr && ! silent)) ? kModChunk : 1 << 30;

    while (n > 0)
    {
        if (v.pos >= v.end - 1.0e-9)
        {
            stopVoice (v);
            return;
        }

        const double x0 = (v.pos - v.startPos) * v.invRegion;                       // where we are in the sound, 0..1
        const double inc = v.baseInc * juce::jmax (0.01, bm.speedAt (x0));
        float level0 = bm.levelTable != nullptr ? bm.levelTable->at (x0)
                                                      : bm.levelStart + bm.levelSlope * (float) done;

        double boundary;
        float fade0 = 1.0f, dFade = 0.0f;                                           // edge fade: value now, change per frame

        if (v.pos < v.fadeInEnd)
        {
            boundary = v.fadeInEnd;
            fade0 = (float) ((v.pos - v.startPos) * v.invFade);
            dFade = (float) (inc * v.invFade);
        }
        else if (v.pos < v.fadeOutStart)
        {
            boundary = v.fadeOutStart;
        }
        else
        {
            boundary = v.end;
            fade0 = (float) ((v.end - v.pos) * v.invFade);
            dFade = -(float) (inc * v.invFade);
        }

        // pos < boundary here, so count >= 1.
        const int count = juce::jmin (n, maxChunk, (int) std::ceil ((boundary - v.pos) / inc));

        float levelSlope = bm.levelSlope;
        if (bm.levelTable != nullptr)
            levelSlope = (bm.levelTable->at (juce::jmin (1.0, x0 + (double) count * inc * v.invRegion)) - level0) / (float) count;

        if (muteSlope != 0.0f || muteStart != 1.0f)
        {
            const float m0 = muteStart + muteSlope * (float) done;
            const float a = level0 * m0;
            const float b = (level0 + levelSlope * (float) count) * (m0 + muteSlope * (float) count);
            level0 = a;
            levelSlope = (b - a) / (float) count;
        }

        const float gain  = v.gain * level0 * fade0;
        const float dGain = v.gain * (level0 * dFade + fade0 * levelSlope);

        if (gain == 0.0f && dGain == 0.0f)
        {
            v.pos += inc * (double) count;          // silent (muted or -inf): advance without mixing
        }
        else if (std::abs (inc - 1.0) < 1.0e-9 && std::abs (dGain) < 1.0e-9f && std::abs (v.pos - std::floor (v.pos)) < 1.0e-9)
        {
            // Same rate, constant gain, whole-frame position: straight SIMD multiply-add.
            const int start = (int) v.pos;
            juce::FloatVectorOperations::addWithMultiply (left,  srcL + start, gain, count);
            juce::FloatVectorOperations::addWithMultiply (right, srcR + start, gain, count);
            v.pos += count;
        }
        else if (stereo)
        {
            v.pos = renderScalar<true> (srcL, srcR, v.pos, inc, count, gain, dGain, left, right);
        }
        else
        {
            v.pos = renderScalar<false> (srcL, srcR, v.pos, inc, count, gain, dGain, left, right);
        }

        left += count;
        right += count;
        n -= count;
        done += count;
    }

    if (v.pos >= v.end - 1.0e-9)
        stopVoice (v);
}

void SamplerEngine::renderSegment (float* left, float* right, int numSamples, int offsetInBlock) noexcept
{
    muteStart = mutePrev + muteSlope * (float) offsetInBlock;
    bm.levelStart = levelPrev + bm.levelSlope * (float) offsetInBlock;

    for (auto& v : voices)
        if (v.sample != nullptr)
            renderVoice (v, left, right, numSamples);
}

// Raw MIDI bytes are parsed directly: no MidiMessage objects, no allocation.
void SamplerEngine::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, bool clearBuffer) noexcept
{
    scratch.size = 0;

    // "Play" requests: start at the top of this block.
    const auto clicks = triggerCount.load (std::memory_order_acquire);

    if (clicks != lastTriggerCount)
    {
        const int toStart = (int) juce::jmin ((juce::uint32) 4, clicks - lastTriggerCount);
        lastTriggerCount = clicks;
        perfMon.record (perf::Id::TriggerLatency, perf::Monitor::now() - triggerTicks.load (std::memory_order_relaxed));

        for (int i = 0; i < toStart; ++i)
            scratch.add (0, kGuiVelocity);
    }

    for (const auto meta : midi)
    {
        if (meta.numBytes < 3)
            continue;

        const int type = meta.data[0] & 0xF0;

        if (type == 0x90 && meta.data[2] > 0)
            scratch.add (meta.samplePosition, meta.data[2]);
        else if (type == 0xB0 && (meta.data[1] == 120 || meta.data[1] == 123))
            scratch.add (meta.samplePosition, 0);
    }

    process (buffer, scratch, clearBuffer);
}

void SamplerEngine::process (juce::AudioBuffer<float>& buffer, const TriggerList& list, bool clearBuffer) noexcept
{
    library.beginAudioBlock();        // must be first: lets the library know a new block started

    const int numSamples = buffer.getNumSamples();

    if (clearBuffer)
        buffer.clear();

    if (buffer.getNumChannels() < 2 || numSamples <= 0)
        return;

    dropStaleVoices();

    // The layer's parameters, read once for the whole block.
    bm.speedKnob  = (double) params.speed.getAudioValue();
    bm.speedTable = params.speed.isEnvelopeMode() ? &params.speed.readTable() : nullptr;
    bm.levelTable = params.level.isEnvelopeMode() ? &params.level.readTable() : nullptr;
    const float levelNow = params.level.getAudioValue();
    bm.levelSlope = (levelNow - levelPrev) / (float) numSamples;      // knob moves are smoothed across the block

    const float muteNow = audible ? 1.0f : 0.0f;
    if (activeVoices == 0)
        mutePrev = muteNow;                       // nothing sounding: no ramp on the next note
    muteStart = mutePrev;
    muteSlope = (muteNow - mutePrev) / (float) numSamples;

    float* const left  = buffer.getWritePointer (0);
    float* const right = buffer.getWritePointer (1);

    juce::int64 eventTicks = 0, renderTicks = 0;
    bool rendered = false;
    int pos = 0;

    // Split the block at each event so notes start sample-accurately.
    for (int i = 0; i < list.size; ++i)
    {
        const auto event = list.events[(size_t) i];
        const int eventPos = juce::jlimit (pos, numSamples, event.offset);

        if (eventPos > pos && activeVoices > 0)
        {
            const auto t = perf::Monitor::now();
            renderSegment (left + pos, right + pos, eventPos - pos, pos);
            renderTicks += perf::Monitor::now() - t;
            rendered = true;
        }
        pos = eventPos;

        const auto t = perf::Monitor::now();

        if (event.velocity > 0)
            startVoice (event.velocity, left + pos, right + pos, pos, numSamples - pos);
        else
            for (auto& v : voices)
                stopVoice (v);

        eventTicks += perf::Monitor::now() - t;
    }

    if (pos < numSamples && activeVoices > 0)
    {
        const auto t = perf::Monitor::now();
        renderSegment (left + pos, right + pos, numSamples - pos, pos);
        renderTicks += perf::Monitor::now() - t;
        rendered = true;
    }

    levelPrev = levelNow;
    mutePrev = muteNow;

    if (list.size > 0)  perfMon.record (perf::Id::Midi, eventTicks);
    if (rendered)       perfMon.record (perf::Id::VoiceRender, renderTicks);
}
