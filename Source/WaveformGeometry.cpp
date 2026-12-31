#include "WaveformGeometry.h"

namespace waveform
{
    namespace
    {
        // Min / max of frames [i0, i1) over all channels.
        inline void readRange (const SampleData& sample, int i0, int i1, bool usePeaks, float& mn, float& mx) noexcept
        {
            if (usePeaks)
            {
                const float* pk = sample.peaks.data();
                const int b0 = i0 / SampleData::kPeakFrames;
                const int b1 = juce::jmax (b0 + 1, juce::jmin (sample.numPeakBuckets, (i1 + SampleData::kPeakFrames - 1) / SampleData::kPeakFrames));
                mn = pk[b0 * 2];
                mx = pk[b0 * 2 + 1];

                for (int b = b0 + 1; b < b1; ++b)
                {
                    mn = juce::jmin (mn, pk[b * 2]);
                    mx = juce::jmax (mx, pk[b * 2 + 1]);
                }
                return;
            }

            auto range = juce::FloatVectorOperations::findMinAndMax (sample.audio.getReadPointer (0) + i0, i1 - i0);
            mn = range.getStart();
            mx = range.getEnd();

            if (sample.numChannels > 1)
            {
                auto rr = juce::FloatVectorOperations::findMinAndMax (sample.audio.getReadPointer (1) + i0, i1 - i0);
                mn = juce::jmin (mn, rr.getStart());
                mx = juce::jmax (mx, rr.getEnd());
            }
        }

        inline void toPixels (float mn, float mx, float midY, float halfH, float& top, float& bottom) noexcept
        {
            top = midY - juce::jlimit (-1.0f, 1.0f, mx) * halfH;
            bottom = midY - juce::jlimit (-1.0f, 1.0f, mn) * halfH;

            if (bottom - top < 1.0f)               // keep silence visible as a hairline
            {
                const float m = 0.5f * (top + bottom);
                top = m - 0.5f;
                bottom = m + 0.5f;
            }
        }

        inline void makePath (float x0, const std::vector<float>& top, const std::vector<float>& bottom, juce::Path& outline)
        {
            const int columns = (int) top.size();
            outline.preallocateSpace (6 * columns + 8);
            outline.startNewSubPath (x0, top[0]);

            for (int c = 1; c < columns; ++c)
                outline.lineTo (x0 + (float) c, top[(size_t) c]);

            for (int c = columns - 1; c >= 0; --c)
                outline.lineTo (x0 + (float) c, bottom[(size_t) c]);

            outline.closeSubPath();
        }
    }

    void buildOutline (const SampleData& sample, double firstFrame, int endFrame, double framesPerColumn,
                       juce::Rectangle<float> area, juce::Path& outline,
                       std::vector<float>& columnTop, std::vector<float>& columnBottom)
    {
        outline.clear();

        endFrame = juce::jmin (endFrame, sample.numFrames);     // never read past the audio
        const int w = (int) area.getWidth();

        if (w < 2 || area.getHeight() < 4.0f || framesPerColumn <= 0.0 || (double) endFrame <= firstFrame)
            return;

        const int columns = juce::jmin (w, (int) std::ceil (((double) endFrame - firstFrame) / framesPerColumn));

        if (columns < 2)
            return;

        const bool usePeaks = framesPerColumn >= 2.0 * SampleData::kPeakFrames && ! sample.peaks.empty();
        const float midY = area.getCentreY();
        const float halfH = area.getHeight() * 0.5f;

        columnTop.resize ((size_t) columns);
        columnBottom.resize ((size_t) columns);

        for (int c = 0; c < columns; ++c)
        {
            int i0 = (int) (firstFrame + (double) c * framesPerColumn);
            int i1 = (int) (firstFrame + (double) (c + 1) * framesPerColumn);
            i0 = juce::jlimit (0, endFrame - 1, i0);
            i1 = juce::jlimit (i0 + 1, endFrame, i1);

            float mn, mx;
            readRange (sample, i0, i1, usePeaks, mn, mx);
            toPixels (mn, mx, midY, halfH, columnTop[(size_t) c], columnBottom[(size_t) c]);
        }

        makePath (area.getX(), columnTop, columnBottom, outline);
    }
    void buildOutline (const SampleData& sample, juce::Rectangle<float> area, juce::Path& outline,
                       std::vector<float>& top, std::vector<float>& bottom)
    {
        buildOutline (sample, 0.0, sample.numFrames, (double) sample.numFrames / juce::jmax (1.0, (double) area.getWidth()),
                      area, outline, top, bottom);
    }

    void buildTimelineOutline (const SampleData& sample, int regionStart, int regionEnd, double scaleMs,
                               juce::Rectangle<float> area, juce::Path& outline,
                               std::vector<float>& top, std::vector<float>& bottom)
    {
        buildOutline (sample, (double) regionStart, regionEnd,
                      sample.sampleRate * scaleMs * 0.001 / juce::jmax (1.0, (double) area.getWidth()),
                      area, outline, top, bottom);
    }

    void buildTimelineColumns (const SampleData& sample, int regionStart, int regionEnd, double scaleMs, double areaWidth,
                               double speed, const mod::EnvTable* speedTable, TimelineColumns& out,
                               double speedScale)
    {
        out.min.clear();
        out.max.clear();
        out.pos.clear();

        const int end = juce::jmin (regionEnd, sample.numFrames);
        const double fpc = sample.sampleRate * scaleMs * 0.001 / juce::jmax (1.0, areaWidth);   // file frames per column at x1

        const int width = (int) areaWidth;

        if (width < 2 || regionStart < 0 || end <= regionStart || fpc <= 0.0)
            return;

        const double invRegion = 1.0 / (double) (end - regionStart);
        // With a speed envelope, follow it in steps of about 32 frames, like the engine does.
        const int steps = speedTable != nullptr ? juce::jlimit (1, 16, (int) std::ceil (fpc / 32.0)) : 1;
        double pos = (double) regionStart;
        out.pos.push_back (0.0f);

        for (int c = 0; c < width && pos < (double) end; ++c)
        {
            double next = pos;

            if (speedTable == nullptr)
                next = (double) regionStart + (double) (c + 1) * fpc * juce::jmax (0.01, speed);
            else
                for (int k = 0; k < steps; ++k)
                    next += fpc / steps * juce::jmax (0.01, (double) speedTable->at ((next - regionStart) * invRegion)) * speedScale;

            const int i0 = juce::jlimit (0, end - 1, (int) pos);
            const int i1 = juce::jlimit (i0 + 1, end, (int) next);

            float mn, mx;
            readRange (sample, i0, i1, next - pos >= 2.0 * SampleData::kPeakFrames && ! sample.peaks.empty(), mn, mx);
            out.min.push_back (mn);
            out.max.push_back (mx);
            pos = next;
            out.pos.push_back ((float) juce::jmin (1.0, (pos - regionStart) * invRegion));
        }
    }

    void buildModulatedOutline (const TimelineColumns& in, float gain, const mod::EnvTable* levelTable,
                                juce::Rectangle<float> area, juce::Path& outline,
                                std::vector<float>& columnTop, std::vector<float>& columnBottom, float gainScale)
    {
        outline.clear();
        const int n = in.size();

        if (n < 1 || area.getHeight() < 4.0f)
            return;

        const int columns = juce::jmax (2, n);               // a very short sound is still visible
        columnTop.resize ((size_t) columns);
        columnBottom.resize ((size_t) columns);
        const float midY = area.getCentreY();
        const float halfH = area.getHeight() * 0.5f;

        for (int c = 0; c < columns; ++c)
        {
            const int k = juce::jmin (c, n - 1);
            float g = gain;

            if (levelTable != nullptr)                       // loudest value of the envelope inside this column
            {
                const float x0 = in.pos[(size_t) k], x1 = in.pos[(size_t) k + 1];
                g = juce::jmax (levelTable->at (x0), levelTable->at (x1));

                for (int i = (int) (x0 * mod::kTableSize) + 1; (float) i < x1 * mod::kTableSize; ++i)
                    g = juce::jmax (g, levelTable->v[(size_t) i]);

                g *= gainScale;
            }

            toPixels (in.min[(size_t) k] * g, in.max[(size_t) k] * g, midY, halfH,
                      columnTop[(size_t) c], columnBottom[(size_t) c]);
        }

        makePath (area.getX(), columnTop, columnBottom, outline);
    }
}
