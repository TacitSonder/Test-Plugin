#include "LayerPage.h"
#include "FileMenuItem.h"
#include "UiTheme.h"

LayerPage::LayerPage (SamplerProcessor& p, int layerIndex)
    : processor (p),
      library (p.getLibrary (layerIndex)),
      perfMon (p.getPerf()),
      index (layerIndex),
      waveform (p.getPerf()),
      selection (p.getPerf(), waveform),
      speedControl ("SPEED", p.getLayer (layerIndex).speed, p.getPerf()),
      levelControl ("LEVEL", p.getLayer (layerIndex).level, p.getPerf())
{
    const auto colour = theme::cellColour (layercfg::tabOf (index), layercfg::cellOf (index));
    waveform.setAccent (colour);
    selection.setAccent (colour);
    speedControl.setAccent (colour);
    levelControl.setAccent (colour);

    const auto prompt = "Cell " + juce::String (layercfg::cellOf (index) + 1) + ": drop files here";
    fileBox.setTextWhenNothingSelected (prompt);
    fileBox.setTextWhenNoChoicesAvailable (prompt);
    fileBox.onChange = [this] { library.setSelected (fileBox.getSelectedId() - 1); };
    addAndMakeVisible (fileBox);

    undoButton.setTooltip ("Undo (Ctrl+Z): import, clear, remove, selection and delay edits of this layer");
    undoButton.onClick = [this] { library.undo(); };
    addAndMakeVisible (undoButton);

    redoButton.setTooltip ("Redo (Ctrl+Y)");
    redoButton.onClick = [this] { library.redo(); };
    addAndMakeVisible (redoButton);

    clearButton.onClick = [this] { library.clear(); };
    addAndMakeVisible (clearButton);

    for (auto* b : { &muteButton, &soloButton })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (b);
    }
    muteButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe8605a));
    soloButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xfff0b73a));
    muteButton.setTooltip ("Mute this cell");
    soloButton.setTooltip ("Solo this cell");
    muteButton.setComponentID ("mute");
    soloButton.setComponentID ("solo");
    muteButton.onClick = [this] { processor.getLayer (index).mute.store (muteButton.getToggleState()); if (onMuteSoloChanged) onMuteSoloChanged(); };
    soloButton.onClick = [this] { processor.getLayer (index).solo.store (soloButton.getToggleState()); if (onMuteSoloChanged) onMuteSoloChanged(); };

    addAndMakeVisible (waveform);

    selection.onCommit = [this] (int start, int end) { library.setRegion (library.getSelected(), start, end); };
    addAndMakeVisible (selection);                       // above the waveform
    selection.addMouseListener (this, false);

    speedControl.onChange = levelControl.onChange = [this] { layoutControls(); if (onModulationChanged) onModulationChanged (index); };
    addAndMakeVisible (speedControl);
    addAndMakeVisible (levelControl);

    processor.getLayer (index).addChangeListener (this);
    library.addListener (this);
    changeListenerCallback (nullptr);
    refreshFromLibrary();
}

LayerPage::~LayerPage()
{
    library.removeListener (this);
    processor.getLayer (index).removeChangeListener (this);
}

void LayerPage::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);          // an Aqua group box
    g.setColour (juce::Colours::black.withAlpha (0.035f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (focused ? theme::accent : theme::outline);
    g.drawRoundedRectangle (r, 5.0f, focused ? 1.5f : 1.0f);
}

void LayerPage::appearanceChanged()
{
    const auto colour = theme::cellColour (layercfg::tabOf (index), layercfg::cellOf (index));
    waveform.setAccent (colour);
    selection.setAccent (colour);
    speedControl.setAccent (colour);
    levelControl.setAccent (colour);
}

// SPEED above LEVEL. A control showing its envelope gets the larger share.
void LayerPage::layoutControls()
{
    auto r = controlsArea;
    const bool s = speedControl.isEnvelopeMode(), l = levelControl.isEnvelopeMode();
    const int total = r.getHeight() - 4;
    speedControl.setBounds (r.removeFromTop (s == l ? total / 2 : s ? total * 2 / 3 : total / 3));
    r.removeFromTop (4);
    levelControl.setBounds (r);
}

void LayerPage::resized()
{
    auto r = getLocalBounds().reduced (4);
    const int w = r.getWidth();
    const int gap = 4;
    const int barH = juce::jlimit (22, 30, r.getHeight() / 7);
    const int buttonW = juce::jlimit (38, 60, w / 11);

    auto bar = r.removeFromTop (barH);
    soloButton.setBounds (bar.removeFromRight (24));
    bar.removeFromRight (2);
    muteButton.setBounds (bar.removeFromRight (24));
    bar.removeFromRight (gap);
    clearButton.setBounds (bar.removeFromRight (buttonW));
    bar.removeFromRight (gap);
    redoButton.setBounds (bar.removeFromRight (buttonW));
    bar.removeFromRight (gap);
    undoButton.setBounds (bar.removeFromRight (buttonW));
    bar.removeFromRight (gap);
    fileBox.setBounds (bar);

    r.removeFromTop (gap);

    // SPEED and LEVEL sit beside the waveform
    controlsArea = r.removeFromRight (juce::jlimit (210, 270, w * 2 / 5));
    r.removeFromRight (gap);
    layoutControls();

    waveform.setBounds (r);
    selection.setBounds (r);
}

void LayerPage::changeListenerCallback (juce::ChangeBroadcaster*)
{
    speedControl.refresh();
    levelControl.refresh();
    muteButton.setToggleState (processor.getLayer (index).mute.load(), juce::dontSendNotification);
    soloButton.setToggleState (processor.getLayer (index).solo.load(), juce::dontSendNotification);
}

void LayerPage::sampleLibraryChanged()
{
    refreshFromLibrary();
}

void LayerPage::pollShot()
{
    const bool on = processor.isRandomSample() || processor.isRandomMod();
    const auto shot = on ? processor.getEngine (index).getLastShot() : 0;

    if (shot != shownShot)
    {
        shownShot = shot;
        updateDisplay();
    }
}

void LayerPage::forgetShot()
{
    processor.getEngine (index).clearLastShot();
    shownShot = 0;
    updateDisplay();
}

void LayerPage::updateDisplay()
{
    const auto shot = SamplerEngine::unpackShot (shownShot);
    shownSlot = library.getSelected();
    float gain = 1.0f, speed = 1.0f;

    if (shot.valid && processor.isRandomSample() && library.getSample (shot.slot) != nullptr)
        shownSlot = shot.slot;

    if (shot.valid && processor.isRandomMod())
    {
        gain = juce::Decibels::decibelsToGain (shot.levelDb);
        speed = std::pow (2.0f, shot.semitones / 12.0f);
    }

    updateCellView();

    if (onDisplayChanged)
        onDisplayChanged (index, library.getSample (shownSlot), gain, speed);
}

// The cell's own waveform: only kept up to date while on screen. While the mouse is on it (or a
// region is being edited) it shows the selected file, plain, because that is what editing changes.
void LayerPage::updateCellView()
{
    if (! isVisible())
        return;

    const bool editing = hovering || selection.isBusy();
    const auto sample = library.getSample (editing ? library.getSelected() : shownSlot);
    const auto shot = SamplerEngine::unpackShot (shownShot);
    const bool varied = ! editing && shot.valid && processor.isRandomMod();

    waveform.setVariation (varied ? juce::Decibels::decibelsToGain (shot.levelDb) : 1.0f,
                           varied ? std::pow (2.0f, shot.semitones / 12.0f) : 1.0f);
    waveform.setSample (sample);
    selection.setSample (sample);
}

void LayerPage::mouseEnter (const juce::MouseEvent& e)
{
    if (e.eventComponent == &selection)
    {
        hovering = true;
        updateCellView();
    }
}

void LayerPage::mouseExit (const juce::MouseEvent& e)
{
    if (e.eventComponent == &selection)
    {
        hovering = false;
        updateCellView();
    }
}

void LayerPage::refreshFromLibrary()
{
    const int n = library.getNumLoaded();
    const int sel = library.getSelected();

    // Rebuild the dropdown only when the list of names changed (not on every region edit).
    juce::StringArray names;
    for (int i = 0; i < n; ++i)
        names.add (library.getSample (i)->name);

    if (names != menuNames)
    {
        processor.getEngine (index).clearLastShot();     // its file numbers no longer match
        shownShot = 0;
        perf::ScopedTimer timer (perfMon, perf::Id::MenuBuild);
        menuNames = names;

        fileBox.clear (juce::dontSendNotification);

        for (int i = 0; i < n; ++i)
        {
            const auto title = juce::String (i + 1) + ":  " + names[i];

            // The row's "x" asks us to remove file i. It runs after the menu has closed.
            auto remove = [safe = juce::Component::SafePointer<LayerPage> (this), i]
            {
                juce::MessageManager::callAsync ([safe, i]
                {
                    if (safe != nullptr)
                        safe->library.removeSample (i);
                });
            };

            fileBox.getRootMenu()->addCustomItem (i + 1, std::make_unique<FileMenuItem> (title, std::move (remove)),
                                                  nullptr, title);
        }
    }

    if (n > 0)
        fileBox.setSelectedId (sel + 1, juce::dontSendNotification);

    fileBox.setEnabled (n > 0);
    clearButton.setEnabled (n > 0 || library.getNumPending() > 0);
    undoButton.setEnabled (library.canUndo());
    redoButton.setEnabled (library.canRedo());

    updateDisplay();

    statusText = juce::String (n) + " / " + juce::String (SampleLibrary::kMaxSamples) + " files loaded";

    if (library.getNumPending() > 0)
        statusText << "   |   loading " << library.getNumPending() << "...";

    statusIsWarning = library.getStatusMessage().isNotEmpty();
    if (statusIsWarning)
        statusText << "   |   " << library.getStatusMessage();

    if (onStatusChanged)          onStatusChanged();
}
