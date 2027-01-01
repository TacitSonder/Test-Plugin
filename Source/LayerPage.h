#pragma once

#include "ModControl.h"
#include "PluginProcessor.h"
#include "SelectionOverlay.h"
#include "WaveformView.h"

// Everything that belongs to ONE sample cell (a tab shows four): its file dropdown with undo / redo / clear, the
// waveform editor with region selection, and the SPEED / LEVEL controls. The editor creates one
// page per cell and shows the active tab's four; the timeline and the Play button live outside.
class LayerPage : public juce::Component,
                  private SampleLibrary::Listener,
                  private juce::ChangeListener
{
public:
    LayerPage (SamplerProcessor&, int layerIndex);
    ~LayerPage() override;

    // Tell the editor what changed so it can update the shared timeline and the status line.
    // The file the timeline should show: the selected one, or the one the last shot picked.
    std::function<void (int layer, std::shared_ptr<const SampleData>, float gain, float speed)> onDisplayChanged;
    std::function<void()> onStatusChanged;
    std::function<void (int layer)> onModulationChanged;    // SPEED or LEVEL changed
    std::function<void()> onMuteSoloChanged;
    void setRandomActive (bool b)               { speedControl.setRandomActive (b); levelControl.setRandomActive (b); }

    // The focused cell's editor: where its parts go.
    struct Detail { juce::Rectangle<int> title, wave, speed, level, burst, tail, envelope; };
    static Detail layoutDetail (juce::Rectangle<int>, bool tailTab);   // only TAIL has the tail module
    // Both in this component's coordinates.
    void setAreas (juce::Rectangle<int> slot, juce::Rectangle<int> detail);
    bool hitTest (int x, int y) override;
    bool containsCell (juce::Point<int> inParent) { const auto p = inParent - getPosition(); return hitTest (p.x, p.y); }

    SampleLibrary& getLibrary() noexcept        { return library; }
    const juce::String& getStatusText() const noexcept { return statusText; }
    bool isStatusWarning() const noexcept       { return statusIsWarning; }
    void setDropHighlight (bool shouldHighlight) { waveform.setDropHighlight (shouldHighlight); }
    void pollShot();                            // message thread: follow the latest random shot
    void forgetShot();                          // back to the selected file
    int getShownSlot() const noexcept           { return shownSlot; }
    bool isShowingShot() const noexcept         { return shownShot != 0; }
    void visibilityChanged() override           { updateDisplay(); }
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void setFocused (bool b);   // target of undo / status line
    void paint (juce::Graphics&) override;
    void appearanceChanged();

    void resized() override;

private:
    void sampleLibraryChanged() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;   // project loaded: refresh the controls
    void refreshFromLibrary();

    SamplerProcessor& processor;
    SampleLibrary& library;
    perf::Monitor& perfMon;
    const int index;

    juce::ComboBox fileBox;
    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" }, clearButton { "Clear" }, muteButton { "M" }, soloButton { "S" };
    WaveformView waveform;
    SelectionOverlay selection;
    ModControl speedControl, levelControl;

    juce::StringArray menuNames;         // what the dropdown currently shows (rebuilt only when it changes)
    juce::String statusText;
    bool statusIsWarning = false;
    bool focused = false;
    juce::Rectangle<int> slotArea, detailArea;
    juce::Slider fader;                                  // level, in the slot list
    juce::TextButton speedEnvButton { "Spd env" }, levelEnvButton { "Lvl env" };
    juce::TextButton speedTab { "Speed envelope" }, levelTab { "Level envelope" };
    bool showLevelEnvelope = true;                       // which envelope the panel shows
    void showEnvelope (bool level);
    void updateDetail();
    bool hovering = false;                      // over the waveform: show the file being edited
    juce::uint64 shownShot = 0;
    int shownSlot = 0;
    void updateDisplay();
    void updateCellView();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LayerPage)
};
