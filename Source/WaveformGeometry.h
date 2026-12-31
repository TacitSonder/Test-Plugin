#pragma once

#include <juce_graphics/juce_graphics.h>

#include "Envelope.h"
#include "SampleData.h"

#include <cmath>
#include <vector>

namespace waveform
{
    // Core: filled min/max outline of the audio from `firstFrame` to `endFrame`, one pixel column
    // per `framesPerColumn` frames, starting at area.getX(). Zoomed out (>= 2 peak buckets per
    // column) it reads the precomputed peaks: O(columns + visible/256). Zoomed in it reads the
    // audio itself with SIMD: O(visible frames), at most ~512 x width. Either way the cost never
    // depends on the file length. `scratch*` are reused between calls (no allocation).
    void buildOutline (const SampleData& sample, double firstFrame, int endFrame, double framesPerColumn,
                       juce::Rectangle<float> area, juce::Path& outline,
                       std::vector<float>& scratchTop, std::vector<float>& scratchBottom);

    // Whole file stretched over the area.
    void buildOutline (const SampleData& sample, juce::Rectangle<float> area, juce::Path& outline,
                       std::vector<float>& scratchTop, std::vector<float>& scratchBottom);

    // The part of the file that plays, on a time axis: x = 0 is the trigger moment and the area's
    // width spans `scaleMs`. No delay applied (the caller shifts the outline).
    void buildTimelineOutline (const SampleData& sample, int regionStart, int regionEnd, double scaleMs,
                               juce::Rectangle<float> area, juce::Path& outline,
                               std::vector<float>& scratchTop, std::vector<float>& scratchBottom);

    // The timeline outline with SPEED and LEVEL applied, in two stages so that each change costs
    // only what it has to:
    //   1. buildTimelineColumns  reads the audio. Depends on sample, region, scale, width and SPEED.
    //   2. buildModulatedOutline scales those columns by the LEVEL and makes the path. No audio access.
    struct TimelineColumns
    {
        std::vector<float> min, max;     // audio range of each pixel column, before LEVEL
        std::vector<float> pos;          // position in the region (0..1) at each column edge: size() + 1 values
        int size() const noexcept        { return (int) min.size(); }
    };

    // speedTable == nullptr: knob mode, `speed` is used. Otherwise the envelope drives the speed.
    void buildTimelineColumns (const SampleData& sample, int regionStart, int regionEnd, double scaleMs, double areaWidth,
                               double speed, const mod::EnvTable* speedTable, TimelineColumns& columns,
                               double envelopeSpeedScale = 1.0);     // multiplies the envelope (not `speed`)

    // levelTable == nullptr: knob mode, `gain` is used. Otherwise the envelope drives the gain.
    void buildModulatedOutline (const TimelineColumns& columns, float gain, const mod::EnvTable* levelTable,
                                juce::Rectangle<float> area, juce::Path& outline,
                                std::vector<float>& scratchTop, std::vector<float>& scratchBottom,
                                float envelopeGainScale = 1.0f);     // multiplies the envelope (not `gain`)

    // Smallest "nice" ruler step (1, 2, 5 x 10^n ms) that keeps ticks >= minSpacingPx apart.
    inline double niceTickStepMs (double scaleMs, double widthPx, double minSpacingPx) noexcept
    {
        const double minStep = scaleMs * minSpacingPx / juce::jmax (1.0, widthPx);
        const double p = std::pow (10.0, std::floor (std::log10 (minStep)));

        for (const double m : { 1.0, 2.0, 5.0 })
            if (m * p >= minStep)
                return m * p;

        return 10.0 * p;
    }
}
