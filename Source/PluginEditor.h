#pragma once

#include "UiTheme.h"

#include "LayerPage.h"
#include "ModControl.h"
#include "PerfOverlay.h"
#include "PluginProcessor.h"
#include "TimelineView.h"

#include <array>
#include <memory>

// Dark theme for the combo box, its popup menu, the buttons, the knobs and the layer tabs. Owned
// by the editor (not the global default) so other plugins in the host are unaffected.
class SamplerLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SamplerLookAndFeel();
    void applyColours();

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool isMouseOver, bool isMouseDown) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool isMouseOver, bool isMouseDown) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool isDown, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override      { return 8; }
    juce::Font getTextButtonFont (juce::TextButton&, int) override   { return theme::font (12.5f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override            { return theme::font (13.0f); }
    juce::Font getPopupMenuFont() override                           { return theme::font (14.0f); }
    juce::Font getLabelFont (juce::Label&) override                  { return theme::font (12.5f); }

    void drawButtonText (juce::Graphics&, juce::TextButton&, bool isMouseOver, bool isMouseDown) override;
    void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool isMouseOver, bool isMouseDown) override;
    int getTabButtonBestWidth (juce::TabBarButton&, int tabDepth) override;
    void drawTabAreaBehindFrontButton (juce::TabbedButtonBar&, juce::Graphics&, int w, int h) override;
};

// The row of layer tabs (ONSET, BODY, ...).
class LayerTabs : public juce::TabbedButtonBar
{
public:
    LayerTabs() : juce::TabbedButtonBar (juce::TabbedButtonBar::TabsAtTop) {}

    std::function<void (int)> onChange;
    void currentTabChanged (int newIndex, const juce::String&) override { if (onChange) onChange (newIndex); }
};

// The Play button is a gate: it reports when it goes down and when it is let go (also if the
// mouse has been dragged off it). A keyboard "click" is a press followed by a release.
class PlayButton : public juce::TextButton
{
public:
    PlayButton() : juce::TextButton ("Play") {}

    std::function<void()> onPress, onRelease;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown())
        {
            mouseHeld = true;
            if (onPress) onPress();
        }
        juce::TextButton::mouseDown (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        juce::TextButton::mouseUp (e);
        if (mouseHeld)
        {
            mouseHeld = false;
            if (onRelease) onRelease();
        }
    }

    void clicked() override
    {
        if (! mouseHeld)
        {
            if (onPress) onPress();
            if (onRelease) onRelease();
        }
    }

private:
    bool mouseHeld = false;
};

class SamplerEditor : public juce::AudioProcessorEditor,
                      public juce::FileDragAndDropTarget,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    explicit SamplerEditor (SamplerProcessor&);
    ~SamplerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;     // Ctrl+Z undo, Ctrl+Y / Ctrl+Shift+Z redo (focused cell)

    void mouseDown (const juce::MouseEvent&) override;    // remembers which cell was clicked last

    // Dropped files go to the cell under the mouse.
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragMove (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    void setActiveTab (int tab);
    void focusCell (int index);
    int cellAt (juce::Point<int>) const noexcept;         // -1 = not over a cell
    void highlightDrop (int index);
    void refreshPlayControls();
    void updateShotPolling();
    void showStyleMenu();
    void styleMenuChosen (int id);
    void appearanceChanged();
    void timerCallback() override;
    void addTabMuteSolo (int tab);
    void muteSoloChanged()        { timeline.setAudibleMask (processor.getAudibleMask()); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void layoutOverlay();
    LayerPage& focusedPage() noexcept { return *pages[(size_t) focusedCell]; }

    SamplerProcessor& processor;
    perf::Monitor& perfMon;

    SamplerLookAndFeel lookAndFeel;
    LayerTabs tabs;
    PlayButton playButton;
    juce::TextButton oneShotButton { "One shot" }, burstButton { "Burst" };
    juce::Slider rateSlider;
    juce::ToggleButton tailToggle { "TAIL fires on release" };
    juce::TextButton randomSampleButton { "Random item" }, randomModButton { "Random lvl/speed" };
    juce::TextButton styleButton { "Style" };
    std::array<juce::TextButton*, (size_t) layercfg::kTabs> tabMuteButtons {}, tabSoloButtons {};   // owned by the tabs
    juce::TextButton perfButton { "Perf" };
    std::array<std::unique_ptr<LayerPage>, (size_t) layercfg::kCount> pages;
    TimelineView timeline;                       // shared by all layers: stays put when the tab changes
    juce::Slider scaleSlider;
    PerfOverlay overlay;

    int activeTab = 0, focusedCell = 0, dropCell = -1;
    juce::Rectangle<int> statusArea, scaleLabelArea, titleArea, contentArea;

    juce::StringArray lastDragFiles;     // caches isInterestedInFileDrag (called on every mouse move)
    bool lastDragResult = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SamplerEditor)
};
