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
    appearanceChanged();

    const juce::String prompt ("Drop files here");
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
    muteButton.setColour (juce::TextButton::buttonOnColourId, theme::danger);
    soloButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffc9a227));
    muteButton.setTooltip ("Mute this cell");
    soloButton.setTooltip ("Solo this cell");
    muteButton.setComponentID ("mute");
    soloButton.setComponentID ("solo");
    muteButton.onClick = [this] { processor.getLayer (index).mute.store (muteButton.getToggleState()); if (onMuteSoloChanged) onMuteSoloChanged(); };
    soloButton.onClick = [this] { processor.getLayer (index).solo.store (soloButton.getToggleState()); if (onMuteSoloChanged) onMuteSoloChanged(); };

    addChildComponent (waveform);

    selection.onCommit = [this] (int start, int end) { library.setRegion (library.getSelected(), start, end); };
    addChildComponent (selection);                       // above the waveform
    selection.addMouseListener (this, false);

    speedControl.onChange = levelControl.onChange = [this]
    {
        fader.setValue ((double) processor.getLayer (index).level.getKnob(), juce::dontSendNotification);
        updateDetail();
        if (onModulationChanged) onModulationChanged (index);
    };
    addChildComponent (speedControl);
    addChildComponent (levelControl);
    addChildComponent (speedControl.getEditor());
    addChildComponent (levelControl.getEditor());

    fader.setSliderStyle (juce::Slider::LinearHorizontal);
    fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    fader.setNormalisableRange (levelControl.getKnobRange());
    fader.setDoubleClickReturnValue (true, 0.0);
    fader.setTooltip ("Level of this cell");
    fader.onValueChange = [this] { levelControl.setTypedValue (juce::String (fader.getValue())); };
    addAndMakeVisible (fader);

    speedEnvButton.onClick = [this] { speedControl.toggleEnvelope(); showEnvelope (false); };
    levelEnvButton.onClick = [this] { levelControl.toggleEnvelope(); showEnvelope (true); };
    speedTab.onClick = [this] { showEnvelope (false); };
    levelTab.onClick = [this] { showEnvelope (true); };
    for (auto* b : { &speedEnvButton, &levelEnvButton })  addAndMakeVisible (b);
    for (auto* b : { &speedTab, &levelTab })              addChildComponent (b);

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
    theme::module (g, slotArea, focused ? theme::orange : theme::panel);

    const auto number = slotArea.reduced (4).removeFromTop (juce::jmin (22, slotArea.getHeight() / 3)).removeFromLeft (26);
    g.setColour (theme::slotNo);
    g.fillRect (number);
    g.setColour (juce::Colours::black);
    g.setFont (theme::font (13.0f, juce::Font::bold));
    g.drawText (juce::String (layercfg::cellOf (index) + 1), number, juce::Justification::centred, false);

    if (! focused)
        return;

    const auto d = layoutDetail (detailArea, layercfg::tabOf (index) == layercfg::kTailTab);
    theme::module (g, d.title, theme::panel);
    g.setColour (theme::text);
    g.setFont (theme::font (14.0f, juce::Font::bold));
    const auto sample = library.getSample (shownSlot);
    g.drawText (sample != nullptr ? sample->name : juce::String ("No sample: drop files on this slot"),
                d.title.reduced (10, 0), juce::Justification::centredLeft, true);

    auto header = [&g] (juce::Rectangle<int> r, const char* name)
    {
        theme::module (g, r);
        auto h = r.reduced (5, 4).removeFromTop (18);
        g.setColour (theme::panel);
        g.fillRect (h);
        g.setColour (theme::text);
        g.setFont (theme::font (12.5f, juce::Font::bold));
        g.drawText (name, h.reduced (7, 0), juce::Justification::centredLeft, false);
    };
    header (d.burst, "BURST RATE");

    if (layercfg::tabOf (index) == layercfg::kTailTab)
        header (d.tail, "TAIL");

    theme::module (g, d.envelope, theme::panel);
}

LayerPage::Detail LayerPage::layoutDetail (juce::Rectangle<int> r, bool tailTab)
{
    Detail d;
    d.title = r.removeFromTop (24);
    r.removeFromTop (2);
    const int moduleH = juce::jlimit (92, 112, r.getHeight() / 4);
    const int envH = juce::jmax (78, (r.getHeight() - moduleH) * 2 / 5);
    d.envelope = r.removeFromBottom (envH);
    r.removeFromBottom (3);
    auto row = r.removeFromBottom (moduleH);
    r.removeFromBottom (3);
    d.wave = r;
    const int w = row.getWidth();
    const int wide = w * (tailTab ? 29 : 40) / 100;
    d.speed = row.removeFromLeft (wide);
    row.removeFromLeft (3);
    d.level = row.removeFromLeft (wide);
    row.removeFromLeft (3);
    d.burst = tailTab ? row.removeFromLeft (w * 17 / 100) : row;
    if (tailTab)
    {
        row.removeFromLeft (3);
        d.tail = row;
    }
    return d;
}

void LayerPage::setAreas (juce::Rectangle<int> slot, juce::Rectangle<int> detail)
{
    slotArea = slot;
    detailArea = detail;
    resized();
    repaint();
}

bool LayerPage::hitTest (int x, int y)
{
    return slotArea.contains (x, y) || (focused && detailArea.contains (x, y));
}

void LayerPage::setFocused (bool b)
{
    if (b == focused)
        return;

    focused = b;
    updateDetail();
    updateCellView();
    repaint();
}

void LayerPage::showEnvelope (bool level)
{
    showLevelEnvelope = level;
    updateDetail();
}

// What the editor shows, and the lit state of the envelope buttons.
void LayerPage::updateDetail()
{
    const bool speedOn = speedControl.isEnvelopeMode(), levelOn = levelControl.isEnvelopeMode();

    for (juce::Component* c : { (juce::Component*) &waveform, (juce::Component*) &selection, (juce::Component*) &speedControl,
                                (juce::Component*) &levelControl, (juce::Component*) &speedTab, (juce::Component*) &levelTab })
        c->setVisible (focused);

    speedControl.getEditor().setVisible (focused && ! showLevelEnvelope);
    levelControl.getEditor().setVisible (focused && showLevelEnvelope);
    speedControl.getEditor().setAlpha (speedOn ? 1.0f : 0.4f);       // greyed until switched on
    levelControl.getEditor().setAlpha (levelOn ? 1.0f : 0.4f);

    speedEnvButton.setToggleState (speedOn, juce::dontSendNotification);
    levelEnvButton.setToggleState (levelOn, juce::dontSendNotification);
    speedTab.setToggleState (! showLevelEnvelope, juce::dontSendNotification);
    levelTab.setToggleState (showLevelEnvelope, juce::dontSendNotification);
    speedTab.setButtonText (speedOn ? "Speed envelope" : "Speed envelope (off)");
    levelTab.setButtonText (levelOn ? "Level envelope" : "Level envelope (off)");
}

void LayerPage::appearanceChanged()
{
    waveform.setAccent (theme::editorWave (layercfg::tabOf (index)));
    selection.setAccent (theme::danger);
    speedControl.setAccent (theme::yellow);
    levelControl.setAccent (theme::yellow);
    speedControl.getEditor().setAccent (juce::Colour (0xfff0805a));
    levelControl.getEditor().setAccent (juce::Colour (0xfff0805a));
}

void LayerPage::resized()
{
    // ---- the slot: number and file | S M and level | undo redo clear, envelopes
    auto r = slotArea.reduced (4);
    const int rowH = juce::jmin (22, (r.getHeight() - 4) / 3);
    const int spare = juce::jmax (0, (r.getHeight() - 3 * rowH) / 2);
    auto first = r.removeFromTop (rowH);
    first.removeFromLeft (30);
    fileBox.setBounds (first);
    r.removeFromTop (spare);
    auto second = r.removeFromTop (rowH);
    soloButton.setBounds (second.removeFromLeft (24));
    muteButton.setBounds (second.removeFromLeft (24));
    second.removeFromLeft (6);
    fader.setBounds (second);
    auto third = r.removeFromBottom (rowH);
    const int bw = third.getWidth() / 5;
    for (auto* b : { &undoButton, &redoButton, &clearButton, &speedEnvButton })
        b->setBounds (third.removeFromLeft (bw));
    levelEnvButton.setBounds (third);

    // ---- the editor
    const auto d = layoutDetail (detailArea, layercfg::tabOf (index) == layercfg::kTailTab);
    waveform.setBounds (d.wave);
    selection.setBounds (d.wave);
    speedControl.setBounds (d.speed);
    levelControl.setBounds (d.level);
    auto env = d.envelope.reduced (4);
    auto tabsRow = env.removeFromBottom (20);
    levelTab.setBounds (tabsRow.removeFromLeft (140));
    tabsRow.removeFromLeft (4);
    speedTab.setBounds (tabsRow.removeFromLeft (140));
    env.removeFromBottom (3);
    speedControl.getEditor().setBounds (env);
    levelControl.getEditor().setBounds (env);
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
    repaint();                          // the title shows the file on screen

    if (onDisplayChanged)
        onDisplayChanged (index, library.getSample (shownSlot), gain, speed);
}

// The cell's own waveform: only kept up to date while on screen. While the mouse is on it (or a
// region is being edited) it shows the selected file, plain, because that is what editing changes.
void LayerPage::updateCellView()
{
    if (! isVisible() || ! focused)              // only the focused cell has its waveform on screen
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
