#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "LayerConfig.h"
#include "LayerParams.h"
#include "PerfMonitor.h"
#include "SampleData.h"
#include "WaveformGeometry.h"

#include <array>
#include <functional>
#include <memory>
#include <vector>

// Time-axis preview of what plays when a note is triggered, for all cells at once:
//   ruler (ms)  /  the open tab's waveforms in their colours, the other tabs faint behind them
//   /  one delay handle per cell of the open tab
// x = 0 is the trigger moment; the width spans `scaleMs`. Dragging a layer's handle delays that
// layer (its waveform slides along the ruler). This panel stays put when the tab changes.
//
// The waveforms show each layer's SPEED (length) and LEVEL (height), knob or envelope.
//
// Efficiency: there is no timer. A change only marks the outline stale and asks for a repaint;
// the rebuild happens in paint(), so any number of changes between two frames costs one rebuild.
// The audio is read again only when the file, region, scale, size or SPEED changes; a LEVEL
// change just rescales the cached columns. Dragging a handle only repaints the waveform + handle strip (the outline is translated)
// and writes one atomic per step.
// The other tabs' outlines are cached in an image: editing the open tab doesn't repaint them.
class TimelineView : public juce::Component
{
public:
    explicit TimelineView (perf::Monitor&);

    // Called while dragging (committed = false) and on release (committed = true).
    std::function<void (int layer, float delayMs, bool committed)> onDelayChanged;

    void setSample (int layer, std::shared_ptr<const SampleData> newSample);   // also re-reads region + delay
    void setActiveTab (int tab);                                               // its cells get the handles
    void setTailOnRelease (bool);
    // Random offsets of the shot being shown, as multipliers on the layer's level and speed.
    void setVariation (int layer, float gain, float speed);
    int getDraggedLayer() const noexcept          { return dragLayer; }
    // While shots are followed, the faint outlines of the other tabs are redrawn at most every
    // kGhostMs (they are by far the most expensive part). flushGhosts() catches up on the last one.
    static constexpr juce::uint32 kGhostMs = 200;
    void setFollowingShots (bool b) noexcept      { followingShots = b; }
    void flushGhosts();
    void appearanceChanged();                                                  // colours or font changed
    void setAudibleMask (juce::uint32);                                        // muted cells are dimmed                                              // tail tab: t = 0 is the release
    void setModulationSource (int layer, const LayerParams&);                  // must outlive this view
    void modulationChanged (int layer);                                        // SPEED or LEVEL was edited
    void setScaleMs (int ms);

    // Height this panel needs for its rows (ruler + minimum waveform + one handle row per cell).
    static int getMinimumHeight() noexcept { return 130 + layercfg::kCellsPerTab * (int) (kRowHeight + kRowGap); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    static constexpr float kThumbWidth = 18.0f, kRowHeight = 14.0f, kRowGap = 3.0f;

    struct LayerView
    {
        juce::String name;
        juce::Colour colour { 0xff4fc3f7 };
        std::shared_ptr<const SampleData> sample;
        juce::Path path;
        int regionStart = 0, regionEnd = 0;
        float delayMs = 0.0f;

        const LayerParams* params = nullptr;
        waveform::TimelineColumns columns;
        bool columnsStale = true, pathStale = false;
        float gainScale = 1.0f, speedScale = 1.0f;
        juce::uint32 speedRevision = 0, levelRevision = 0;   // what columns / path were built from
    };

    bool updateOutline (LayerView&);                // rebuilds only what is stale; true if it did
    void renderGhosts (float pixelScale);           // the other tabs, drawn once into an image
    void dragTo (float mouseX);
    int rowAt (juce::Point<float> p) const noexcept;
    float msToX (double ms) const noexcept { return waveArea.getX() + (float) (ms / (double) scaleMs) * waveArea.getWidth(); }
    float thumbX (const LayerView&) const noexcept;
    juce::Rectangle<int> dirtyArea() const noexcept;

    perf::Monitor& perfMon;
    std::array<LayerView, (size_t) layercfg::kCount> layers;
    std::array<juce::Rectangle<float>, (size_t) layercfg::kCellsPerTab> rows;
    juce::Rectangle<float> rulerArea, waveArea;
    std::vector<float> columnTop, columnBottom;   // scratch, reused

    int scaleMs = 1000;
    int activeTab = 0;
    bool tailOnRelease = false;
    juce::uint32 audibleMask = 0xffffffffu;
    juce::Image ghosts;                            // background + faint outlines of the other tabs
    float ghostScale = 0.0f;
    bool ghostsStale = true, ghostsUrgent = true, followingShots = false;
    juce::uint32 ghostTime = 0;
    int dragLayer = -1;                            // cell index
    float grabOffset = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimelineView)
};
