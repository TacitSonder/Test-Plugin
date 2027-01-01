#include "TimelineView.h"
#include "UiTheme.h"
#include "WaveformGeometry.h"

TimelineView::TimelineView (perf::Monitor& pm) : perfMon (pm)
{
    setOpaque (true);

    for (int i = 0; i < layercfg::kCount; ++i)
    {
        layers[(size_t) i].name = juce::String (layercfg::kTabNames[layercfg::tabOf (i)]) + " " + juce::String (layercfg::cellOf (i) + 1);
        layers[(size_t) i].colour = theme::cellColour (layercfg::tabOf (i), layercfg::cellOf (i));
    }
}

void TimelineView::setSample (int layer, std::shared_ptr<const SampleData> newSample)
{
    auto& l = layers[(size_t) layer];
    const bool sampleChanged = newSample != l.sample;
    l.sample = std::move (newSample);

    int s = 0, e = 0;
    float d = 0.0f;

    if (l.sample != nullptr)
    {
        l.sample->getRegion (s, e);
        d = l.sample->delayMs.load (std::memory_order_relaxed);
    }

    const bool regionChanged = sampleChanged || s != l.regionStart || e != l.regionEnd;
    l.regionStart = s;
    l.regionEnd = e;

    if (dragLayer != layer)                       // keep the local value while this layer's handle is being dragged
        l.delayMs = d;

    if (regionChanged)
        l.columnsStale = true;

    if (layercfg::tabOf (layer) != activeTab)
        ghostsStale = true;

    repaint();
}

void TimelineView::setActiveTab (int tab)
{
    if (tab != activeTab)
    {
        activeTab = tab;
        ghostsStale = ghostsUrgent = true;
        repaint();
    }
}

void TimelineView::flushGhosts()
{
    if (ghostsStale && juce::Time::getMillisecondCounter() - ghostTime >= kGhostMs)
        repaint (waveArea.getSmallestIntegerContainer());
}

void TimelineView::setVariation (int layer, float gain, float speed)
{
    auto& l = layers[(size_t) layer];

    if (gain == l.gainScale && speed == l.speedScale)
        return;

    l.columnsStale = l.columnsStale || speed != l.speedScale;      // speed needs the audio again, level doesn't
    l.pathStale = true;
    l.gainScale = gain;
    l.speedScale = speed;

    if (layercfg::tabOf (layer) != activeTab)
        ghostsStale = true;

    repaint();
}

void TimelineView::appearanceChanged()
{
    for (int i = 0; i < layercfg::kCount; ++i)
        layers[(size_t) i].colour = theme::cellColour (layercfg::tabOf (i), layercfg::cellOf (i));

    ghostsStale = ghostsUrgent = true;
    repaint();
}

void TimelineView::setAudibleMask (juce::uint32 mask)
{
    if (mask != audibleMask)
    {
        audibleMask = mask;
        ghostsStale = ghostsUrgent = true;
        repaint();
    }
}

void TimelineView::setTailOnRelease (bool b)
{
    if (b != tailOnRelease)
    {
        tailOnRelease = b;
        repaint();
    }
}

void TimelineView::setModulationSource (int layer, const LayerParams& p)
{
    layers[(size_t) layer].params = &p;
    layers[(size_t) layer].columnsStale = true;
    repaint();
}

void TimelineView::modulationChanged (int layer)
{
    const auto& l = layers[(size_t) layer];

    if (l.sample != nullptr && l.params != nullptr
        && (l.params->speed.getRevision() != l.speedRevision || l.params->level.getRevision() != l.levelRevision))
        repaint (waveArea.getSmallestIntegerContainer());
}

void TimelineView::setScaleMs (int ms)
{
    ms = juce::jlimit (1, 100000, ms);

    if (ms != scaleMs)
    {
        scaleMs = ms;
        ghostsUrgent = ghostsStale = true;
        for (auto& l : layers)
            l.columnsStale = true;
        repaint();
    }
}

void TimelineView::resized()
{
    ghostsUrgent = ghostsStale = true;
    const float margin = (float) juce::jlimit (6, 14, juce::jmin (getWidth(), getHeight()) / 20);
    auto b = getLocalBounds().toFloat().reduced (margin);

    rulerArea = b.removeFromTop (20.0f);

    for (int i = layercfg::kCellsPerTab - 1; i >= 0; --i)    // handle rows at the bottom, cell 1 on top
    {
        rows[(size_t) i] = b.removeFromBottom (kRowHeight);
        b.removeFromBottom (kRowGap);
    }

    waveArea = b;

    for (auto& l : layers)
        l.columnsStale = true;
}

bool TimelineView::updateOutline (LayerView& l)
{
    const auto speedRev = l.params != nullptr ? l.params->speed.getRevision() : 0u;
    const auto levelRev = l.params != nullptr ? l.params->level.getRevision() : 0u;
    const bool columnsStale = l.columnsStale || speedRev != l.speedRevision;

    if (! columnsStale && ! l.pathStale && levelRev == l.levelRevision)
        return false;

    perf::ScopedTimer timer (perfMon, perf::Id::TimelinePath);

    l.columnsStale = l.pathStale = false;
    l.speedRevision = speedRev;
    l.levelRevision = levelRev;
    l.path.clear();

    if (l.sample == nullptr)
        return true;

    const auto* p = l.params;

    if (columnsStale)
        waveform::buildTimelineColumns (*l.sample, l.regionStart, l.regionEnd, (double) scaleMs, (double) waveArea.getWidth(),
                                        (p != nullptr ? (double) p->speed.getAudioValue() : 1.0) * (double) l.speedScale,
                                        p != nullptr && p->speed.isEnvelopeMode() ? &p->speed.getUiTable() : nullptr,
                                        l.columns, (double) l.speedScale);

    waveform::buildModulatedOutline (l.columns,
                                     (p != nullptr ? p->level.getAudioValue() : 1.0f) * l.gainScale,
                                     p != nullptr && p->level.isEnvelopeMode() ? &p->level.getUiTable() : nullptr,
                                     waveArea, l.path, columnTop, columnBottom, l.gainScale);
    return true;
}

void TimelineView::renderGhosts (float pixelScale)
{
    const auto area = waveArea.getSmallestIntegerContainer();
    const int w = juce::jmax (1, juce::roundToInt ((float) area.getWidth() * pixelScale));
    const int h = juce::jmax (1, juce::roundToInt ((float) area.getHeight() * pixelScale));

    if (ghosts.getWidth() != w || ghosts.getHeight() != h)
        ghosts = juce::Image (juce::Image::RGB, w, h, false);

    ghostScale = pixelScale;
    ghostsStale = ghostsUrgent = false;
    ghostTime = juce::Time::getMillisecondCounter();

    juce::Graphics g (ghosts);
    g.addTransform (juce::AffineTransform::translation ((float) -area.getX(), (float) -area.getY()).scaled (pixelScale));
    g.setColour (juce::Colour (0xff0c0e11));
    g.fillRect (waveArea);
    g.setColour (juce::Colour (0xff2a7fd0));
    g.fillRect (waveArea.getX(), waveArea.getCentreY(), waveArea.getWidth(), 1.0f);

    for (int i = 0; i < layercfg::kCount; ++i)
    {
        const auto& l = layers[(size_t) i];

        if (layercfg::tabOf (i) != activeTab && ! l.path.isEmpty() && (audibleMask & (1u << i)) != 0)
        {
            g.setColour (l.colour.withAlpha (0.2f));
            g.fillPath (l.path, juce::AffineTransform::translation (msToX ((double) l.delayMs) - waveArea.getX(), 0.0f));
        }
    }
}

float TimelineView::thumbX (const LayerView& l) const noexcept
{
    return juce::jlimit (waveArea.getX(), waveArea.getRight() - kThumbWidth, msToX ((double) l.delayMs));
}

juce::Rectangle<int> TimelineView::dirtyArea() const noexcept
{
    return waveArea.getUnion (rows.front()).getUnion (rows.back()).getSmallestIntegerContainer();
}

// ---- drawing ------------------------------------------------------------------
void TimelineView::paint (juce::Graphics& g)
{
    perf::ScopedTimer timer (perfMon, perf::Id::TimelinePaint);

    const auto clip = g.getClipBounds().toFloat();

    for (int i = 0; i < layercfg::kCount; ++i)
        if (updateOutline (layers[(size_t) i]) && layercfg::tabOf (i) != activeTab)
            ghostsStale = true;

    const float pixelScale = g.getInternalContext().getPhysicalPixelScaleFactor();

    const bool due = ! followingShots || juce::Time::getMillisecondCounter() - ghostTime >= kGhostMs;

    if ((ghostsStale && (ghostsUrgent || due)) || std::abs (pixelScale - ghostScale) > 1.0e-3f
        || ghosts.getWidth() != juce::jmax (1, juce::roundToInt ((float) waveArea.getSmallestIntegerContainer().getWidth() * pixelScale)))
        renderGhosts (pixelScale);

    if (clip.intersects (rulerArea))
    {
        theme::windowBackground (g, getLocalBounds());
        theme::module (g, getLocalBounds(), theme::panel);
        g.setColour (juce::Colour (0xff1f5a3a));
        g.fillRect (rulerArea.withTrimmedTop (3.0f));

        // ruler: ticks at 1/2/5 x 10^n ms, at least 70 px apart
        const double step = waveform::niceTickStepMs ((double) scaleMs, (double) waveArea.getWidth(), 90.0);
        g.setFont (theme::font (12.0f));

        for (double t = 0.0; t <= (double) scaleMs + 1.0e-6; t += step)
        {
            const float x = msToX (t);
            g.setColour (juce::Colour (0xff39a566));
            g.fillRect (x - 0.5f, rulerArea.getY() + 3.0f, 1.0f, rulerArea.getHeight() - 3.0f);

            if (x + 28.0f < waveArea.getRight() - 26.0f)          // leave room for the unit label
            {
                g.setColour (theme::yellow);
                g.drawText (juce::String::formatted ("00:%06.3f", t / 1000.0), juce::Rectangle<float> (x + 4.0f, rulerArea.getY() + 3.0f, 62.0f, rulerArea.getHeight() - 3.0f),
                            juce::Justification::centredLeft, false);
            }
        }

    }

    // waveforms of all layers, each shifted by its own delay; the active layer is drawn last (on top)
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (waveArea.getSmallestIntegerContainer());
        // background, centre line and the other tabs, in one blit
        const auto area = waveArea.getSmallestIntegerContainer();
        g.drawImage (ghosts, area.toFloat());

        const int first = activeTab * layercfg::kCellsPerTab;

        auto drawWave = [&] (const LayerView& l, float alpha)
        {
            if (! l.path.isEmpty())
            {
                const auto at = juce::AffineTransform::translation (msToX ((double) l.delayMs) - waveArea.getX(), 0.0f);

                if (theme::appearance.shadow && ! followingShots && alpha > 0.5f)   // skipped during random bursts
                {
                    g.setColour (juce::Colours::black.withAlpha (0.14f));
                    g.fillPath (l.path, at.translated (1.5f, 2.5f));
                }

                g.setColour (l.colour.withAlpha (alpha));
                g.fillPath (l.path, at);
            }
        };

        for (int c = layercfg::kCellsPerTab - 1; c >= 0; --c)  // open tab: cell 1 on top
            drawWave (layers[(size_t) (first + c)], (audibleMask & (1u << (first + c))) != 0 ? 0.75f : 0.15f);

        g.setColour (juce::Colours::white.withAlpha (0.9f));             // trigger moment (t = 0)
        g.fillRect (waveArea.getX(), waveArea.getY(), 1.5f, waveArea.getHeight());

        for (int c = 0; c < layercfg::kCellsPerTab; ++c)   // where each sound starts
        {
            const auto& l = layers[(size_t) (first + c)];
            if (l.sample == nullptr)
                continue;
            g.setColour (theme::yellow);
            g.fillRect (msToX ((double) l.delayMs), waveArea.getY(), 2.0f, waveArea.getHeight());
        }

        // legend: a chip per cell of the open tab, bottom left
        g.setFont (theme::font (11.0f));
        for (int c = 0; c < layercfg::kCellsPerTab; ++c)
        {
            const auto& l = layers[(size_t) (first + c)];
            const auto chip = juce::Rectangle<float> (waveArea.getX() + 6.0f + (float) c * 66.0f, waveArea.getBottom() - 17.0f, 62.0f, 15.0f);
            g.setColour (l.colour);
            g.fillRoundedRectangle (chip, 4.0f);
            g.setColour (theme::textOn (l.colour));
            g.drawText (l.name, chip, juce::Justification::centred, false);
        }
    }

    // one delay handle per cell of the open tab
    const bool afterRelease = tailOnRelease && activeTab == layercfg::kTailTab;

    for (int c = 0; c < layercfg::kCellsPerTab; ++c)
    {
        const int i = activeTab * layercfg::kCellsPerTab + c;
        const auto& l = layers[(size_t) i];
        const auto& row = rows[(size_t) c];

        g.setColour (juce::Colour (0xff1b1e23));
        g.fillRoundedRectangle (row, 7.0f);
        g.setColour (theme::outline);
        g.drawRoundedRectangle (row.reduced (0.5f), 7.0f, 1.0f);

        if (l.sample != nullptr)
        {
            const float tx = thumbX (l);
            g.setColour (l.colour);
            g.fillRoundedRectangle (juce::Rectangle<float> (tx, row.getY(), kThumbWidth, row.getHeight()).reduced (1.0f), 6.0f);

            g.setColour (theme::subtle);
            g.setFont (theme::font (12.0f));
            const juce::String text (l.name + "  delay " + juce::String (juce::roundToInt (l.delayMs)) + " ms"
                                     + (afterRelease ? " after release" : ""));
            const bool right = tx + kThumbWidth + 220.0f < row.getRight();
            g.drawText (text, juce::Rectangle<float> (right ? tx + kThumbWidth + 6.0f : tx - 226.0f, row.getY(), 220.0f, row.getHeight()),
                        right ? juce::Justification::centredLeft : juce::Justification::centredRight, false);
        }
    }
}

// ---- mouse --------------------------------------------------------------------
int TimelineView::rowAt (juce::Point<float> p) const noexcept
{
    for (int c = 0; c < layercfg::kCellsPerTab; ++c)
    {
        const int i = activeTab * layercfg::kCellsPerTab + c;
        if (layers[(size_t) i].sample != nullptr && rows[(size_t) c].expanded (0.0f, 2.0f).contains (p))
            return i;
    }

    return -1;
}

void TimelineView::dragTo (float mouseX)
{
    auto& l = layers[(size_t) dragLayer];
    const double maxMs = juce::jmin ((double) SampleData::kMaxDelayMs,
                                     (double) scaleMs * (1.0 - (double) kThumbWidth / (double) waveArea.getWidth()));
    const double ms = (double) (mouseX - grabOffset - waveArea.getX()) / (double) waveArea.getWidth() * (double) scaleMs;
    const float rounded = (float) juce::roundToInt (juce::jlimit (0.0, juce::jmax (0.0, maxMs), ms));

    if (std::abs (rounded - l.delayMs) > 0.5f)       // delay is whole milliseconds
    {
        l.delayMs = rounded;
        repaint (dirtyArea());

        if (onDelayChanged)
            onDelayChanged (dragLayer, l.delayMs, false);
    }
}

void TimelineView::mouseDown (const juce::MouseEvent& e)
{
    const int i = rowAt (e.position);

    if (i < 0)
        return;

    dragLayer = i;
    const float tx = thumbX (layers[(size_t) i]);
    grabOffset = (e.position.x >= tx && e.position.x <= tx + kThumbWidth) ? e.position.x - tx : kThumbWidth * 0.5f;
    dragTo (e.position.x);
}

void TimelineView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragLayer >= 0)
        dragTo (e.position.x);
}

void TimelineView::mouseUp (const juce::MouseEvent&)
{
    if (dragLayer < 0)
        return;

    const int i = dragLayer;
    dragLayer = -1;

    if (onDelayChanged)
        onDelayChanged (i, layers[(size_t) i].delayMs, true);
}

void TimelineView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = rowAt (e.position);

    if (i < 0)
        return;

    layers[(size_t) i].delayMs = 0.0f;
    repaint (dirtyArea());

    if (onDelayChanged)
        onDelayChanged (i, 0.0f, true);
}
