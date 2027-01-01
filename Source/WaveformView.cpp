#include "WaveformView.h"
#include "WaveformGeometry.h"
#include "UiTheme.h"

WaveformView::WaveformView (perf::Monitor& pm) : perfMon (pm)
{
    setOpaque (true);
    setBufferedToImage (true);
}

void WaveformView::setSample (std::shared_ptr<const SampleData> newSample)
{
    if (newSample == sample)
        return;

    if (isZoomed())
    {
        zoomedSample = sample.get();
        zoomedStart = viewStart;
        zoomedLen = viewLen;
    }

    sample = std::move (newSample);
    viewStart = 0.0;                                            // a new file starts fully zoomed out
    viewLen = sample != nullptr ? (double) sample->numFrames : 0.0;

    if (sample != nullptr && sample.get() == zoomedSample && zoomedStart + zoomedLen <= viewLen)
    {
        viewStart = zoomedStart;
        viewLen = zoomedLen;
        zoomedSample = nullptr;
    }

    updateInfo();
    rebuildPath();
    repaint();
}

void WaveformView::setVariation (float gain, float speed)
{
    if (gain == gainScale && speed == speedScale)
        return;

    gainScale = gain;
    speedScale = juce::jmax (0.01f, speed);
    updateInfo();
    repaint();
}

void WaveformView::updateInfo()
{
    info = {};

    if (sample != nullptr)
    {
        info = sample->name + "   |   " + juce::String (sample->getDurationSeconds() / (double) speedScale, 2) + " s   |   "
             + juce::String (sample->sampleRate / 1000.0, 1) + " kHz   |   "
             + (sample->numChannels == 1 ? "mono" : "stereo");

        if (gainScale != 1.0f || speedScale != 1.0f)         // first, so it is never the part cut off
            info = "x" + juce::String (speedScale, 2) + "  " + juce::String (juce::Decibels::gainToDecibels (gainScale), 1) + " dB   |   " + info;
    }

    infoWidth = juce::GlyphArrangement::getStringWidthInt (juce::Font (theme::font (13.0f)), info);
}

void WaveformView::setDropHighlight (bool shouldHighlight)
{
    if (dropHighlight != shouldHighlight)
    {
        dropHighlight = shouldHighlight;
        repaint();
    }
}

void WaveformView::resized()
{
    rebuildPath();
}

void WaveformView::rebuildPath()
{
    perf::ScopedTimer timer (perfMon, perf::Id::WaveformPath);

    const float margin = (float) juce::jlimit (6, 16, juce::jmin (getWidth(), getHeight()) / 25);
    waveArea = getLocalBounds().toFloat().reduced (margin).withTrimmedTop (36.0f);

    path.clear();

    if (sample != nullptr)
        waveform::buildOutline (*sample, viewStart, juce::jmin (sample->numFrames, (int) std::ceil (viewStart + viewLen)),
                                viewLen / juce::jmax (1.0, (double) waveArea.getWidth()), waveArea, path, columnTop, columnBottom);
}

void WaveformView::setView (double start, double length)
{
    if (sample == nullptr)
        return;

    const double n = (double) sample->numFrames;
    length = juce::jlimit (juce::jmin (n, 64.0), n, length);
    start = juce::jlimit (0.0, n - length, start);

    if (std::abs (start - viewStart) < 1.0e-6 && std::abs (length - viewLen) < 1.0e-6)
        return;

    viewStart = start;
    viewLen = length;
    rebuildPath();
    repaint();
}

void WaveformView::zoomAt (double anchorFraction, double factor)
{
    const double anchor = viewStart + anchorFraction * viewLen;
    const double newLen = viewLen * factor;
    setView (anchor - anchorFraction * juce::jlimit (juce::jmin (64.0, viewLen), (double) sample->numFrames, newLen),
             newLen);
}

void WaveformView::paint (juce::Graphics& g)
{
    perf::ScopedTimer timer (perfMon, perf::Id::WaveformPaint);

    const auto bounds = getLocalBounds().toFloat();
    const auto ink = theme::textOn (theme::appearance.waveBg);       // readable on any lane colour
    theme::lane (g, bounds);
    g.setColour (dropHighlight ? theme::accent : juce::Colour (0xff7d7d7d));
    g.drawRect (bounds, dropHighlight ? 2.5f : 1.0f);

    if (sample == nullptr)
    {
        g.setColour (ink.withAlpha (0.55f));
        g.setFont (theme::font (juce::jlimit (12.0f, 16.0f, (float) getHeight() / 12.0f)));
        g.drawFittedText ("Drop up to 8 audio files here", getLocalBounds().reduced (20), juce::Justification::centred, 2);
        return;
    }

    // timecode ruler over the part of the file on screen
    const auto ruler = bounds.reduced (1.0f).withHeight (17.0f);
    g.setColour (juce::Colour (0xff1f5a3a));
    g.fillRect (ruler);
    const double rate = sample->sampleRate, t0 = viewStart / rate, span = juce::jmax (1.0e-6, viewLen / rate);
    const double pxPerSec = (double) waveArea.getWidth() * (double) getStretch() / span;
    double step = 600.0;
    for (const double c : { 0.001, 0.005, 0.01, 0.05, 0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 30.0, 60.0, 120.0 })
        if (c * pxPerSec >= 90.0) { step = c; break; }

    g.setFont (theme::font (11.0f));
    for (double t = std::ceil (t0 / step) * step; ; t += step)
    {
        const float x = waveArea.getX() + (float) ((t - t0) * pxPerSec);
        if (x > ruler.getRight() - 4.0f)
            break;
        g.setColour (juce::Colour (0xff39a566));
        g.fillRect (x, ruler.getY(), 1.0f, ruler.getHeight());
        if (x + 60.0f < ruler.getRight())
        {
            g.setColour (theme::yellow);
            g.drawText (juce::String::formatted ("%02d:%06.3f", (int) (t / 60.0), std::fmod (t, 60.0)),
                        juce::Rectangle<float> (x + 4.0f, ruler.getY(), 60.0f, ruler.getHeight()), juce::Justification::centredLeft, false);
        }
    }

    const float margin = waveArea.getX();
    g.setColour (ink.withAlpha (0.8f));
    g.setFont (theme::font (11.0f));
    g.drawText (info, juce::Rectangle<float> (margin, waveArea.getY() - 20.0f, bounds.getWidth() - 2.0f * margin, 18.0f),
                juce::Justification::centredLeft, true);

    g.setColour (accent.withAlpha (0.8f));
    g.fillRect (waveArea.getX(), waveArea.getCentreY() - 0.5f, waveArea.getWidth(), 1.0f);

    const juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (waveArea.toNearestInt());
    const auto shape = juce::AffineTransform::scale (getStretch(), gainScale, waveArea.getX(), waveArea.getCentreY());

    if (theme::appearance.shadow)
    {
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillPath (path, shape.translated (1.5f, 2.5f));
    }

    g.setColour (accent);
    g.fillPath (path, shape);
}
