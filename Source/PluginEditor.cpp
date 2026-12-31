#include "PluginEditor.h"
#include "UiTheme.h"

SamplerLookAndFeel::SamplerLookAndFeel()
{
    setColourScheme (getDarkColourScheme());

    setColour (juce::ComboBox::backgroundColourId, theme::panel);
    setColour (juce::ComboBox::outlineColourId, theme::outline);
    setColour (juce::ComboBox::textColourId, theme::text);
    setColour (juce::ComboBox::arrowColourId, theme::subtle);
    setColour (juce::PopupMenu::backgroundColourId, theme::panel);
    setColour (juce::PopupMenu::textColourId, theme::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, theme::text);
    setColour (juce::Slider::backgroundColourId, theme::panel);
    setColour (juce::Slider::trackColourId, theme::accent.withAlpha (0.55f));
    setColour (juce::Slider::thumbColourId, theme::accent);
    setColour (juce::Slider::textBoxTextColourId, theme::text);
    setColour (juce::Slider::textBoxOutlineColourId, theme::outline);
    setColour (juce::Slider::rotarySliderFillColourId, theme::accent);
    setColour (juce::TextButton::buttonColourId, theme::panel);
    setColour (juce::TextButton::buttonOnColourId, theme::accent.withAlpha (0.45f));
    setColour (juce::TextButton::textColourOffId, theme::text);
    setColour (juce::TextButton::textColourOnId, theme::text);
}

void SamplerLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                                           float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float thickness = juce::jmax (4.0f, radius * 0.2f);
    const float arcRadius = radius - thickness * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    juce::Path track, value;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);

    g.setColour (theme::background);
    g.strokePath (track, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId));
    g.strokePath (value, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

    const double lo = slider.getProperties().getWithDefault ("rndLo", 0.0);     // random range
    const double hi = slider.getProperties().getWithDefault ("rndHi", 0.0);

    if (hi > lo)
    {
        const bool on = slider.getProperties().getWithDefault ("rndOn", false);
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, radius + 3.0f, radius + 3.0f, 0.0f,
                           startAngle + (float) lo * (endAngle - startAngle), startAngle + (float) hi * (endAngle - startAngle), true);
        g.setColour (on ? juce::Colours::white.withAlpha (0.85f) : theme::subtle.withAlpha (0.5f));
        g.strokePath (arc, juce::PathStrokeType (2.0f));
    }

    const float td = thickness * 1.5f;                                          // thumb
    g.setColour (juce::Colours::white);
    g.fillEllipse (juce::Rectangle<float> (td, td).withCentre ({ centre.x + arcRadius * std::sin (angle),
                                                                  centre.y - arcRadius * std::cos (angle) }));

    g.setColour (theme::subtle);                                                // value in the middle
    g.setFont (juce::FontOptions (juce::jlimit (11.0f, 22.0f, radius * 0.36f)));
    g.drawFittedText (slider.getTextFromValue (slider.getValue()),
                      juce::Rectangle<float> (radius * 1.3f, radius * 0.6f).withCentre (centre).toNearestInt(),
                      juce::Justification::centred, 1, 0.6f);
}

// The small M / S buttons are too narrow for the default text margins.
void SamplerLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool down)
{
    if (b.getWidth() >= 32)
    {
        juce::LookAndFeel_V4::drawButtonText (g, b, over, down);
        return;
    }

    g.setFont (juce::FontOptions (13.0f));
    g.setColour (b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

void SamplerLookAndFeel::drawTabButton (juce::TabBarButton& button, juce::Graphics& g, bool isMouseOver, bool)
{
    const auto area = button.getActiveArea().toFloat();
    const auto colour = button.getTabBackgroundColour();
    const bool front = button.isFrontTab();
    const float slant = area.getHeight() * 0.45f;

    juce::Path shape;                                   // a tab with slanted sides, like the reference design
    shape.startNewSubPath (area.getX(), area.getBottom());
    shape.lineTo (area.getX() + slant, area.getY());
    shape.lineTo (area.getRight() - slant, area.getY());
    shape.lineTo (area.getRight(), area.getBottom());
    shape.closeSubPath();

    g.setColour (colour.withAlpha (front ? 1.0f : isMouseOver ? 0.55f : 0.35f));
    g.fillPath (shape);

    g.setColour (front ? theme::textOn (colour) : theme::text);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText (button.getButtonText(), button.getTextArea(), juce::Justification::centred, false);
}

int SamplerLookAndFeel::getTabButtonBestWidth (juce::TabBarButton&, int) { return 150; }

void SamplerLookAndFeel::drawTabAreaBehindFrontButton (juce::TabbedButtonBar&, juce::Graphics&, int, int) {}

// -----------------------------------------------------------------------------
SamplerEditor::SamplerEditor (SamplerProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      perfMon (p.getPerf()),
      timeline (p.getPerf()),
      overlay (p.getPerf(), [&p]
      {
          size_t bytes = 0;
          int files = 0;
          for (int i = 0; i < layercfg::kCount; ++i)
          {
              bytes += p.getLibrary (i).getTotalBytes();
              files += p.getLibrary (i).getNumLoaded();
          }
          return "samples: " + juce::String (files) + " loaded, " + juce::String ((double) bytes / (1024.0 * 1024.0), 1) + " MB";
      })
{
    setLookAndFeel (&lookAndFeel);
    setOpaque (true);
    setWantsKeyboardFocus (true);

    for (int t = 0; t < layercfg::kTabs; ++t)
    {
        tabs.addTab (layercfg::kTabNames[t], theme::layerColour (t), -1);
        addTabMuteSolo (t);
    }

    for (int i = 0; i < layercfg::kCount; ++i)
    {
        pages[(size_t) i] = std::make_unique<LayerPage> (processor, i);
        pages[(size_t) i]->onDisplayChanged = [this] (int cell, std::shared_ptr<const SampleData> s, float gain, float speed)
        {
            timeline.setVariation (cell, gain, speed);
            timeline.setSample (cell, std::move (s));
        };
        pages[(size_t) i]->onStatusChanged = [this] { repaint (statusArea); };
        pages[(size_t) i]->onModulationChanged = [this] (int cell) { timeline.modulationChanged (cell); };
        pages[(size_t) i]->onMuteSoloChanged = [this] { muteSoloChanged(); };
        addChildComponent (*pages[(size_t) i]);

        timeline.setModulationSource (i, processor.getLayer (i));
        timeline.setSample (i, processor.getLibrary (i).getSample (processor.getLibrary (i).getSelected()));
        pages[(size_t) i]->pollShot();           // a shot may already have played
    }

    tabs.onChange = [this] (int tab) { setActiveTab (tab); };
    addAndMakeVisible (tabs);

    playButton.setComponentID ("playButton");
    playButton.setTooltip ("Plays every cell (like MIDI note 60). Hold it in burst mode.");
    playButton.onPress = [this] { processor.pressPlay(); };
    playButton.onRelease = [this] { processor.releasePlay(); };
    addAndMakeVisible (playButton);

    for (auto* b : { &oneShotButton, &burstButton })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1);
        addAndMakeVisible (b);
    }
    oneShotButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    burstButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    burstButton.setComponentID ("burstButton");
    burstButton.onStateChange = [this]
    {
        processor.setBurst (burstButton.getToggleState());
        rateSlider.setEnabled (burstButton.getToggleState());
    };

    rateSlider.setComponentID ("rateSlider");
    rateSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    rateSlider.setRange (SamplerProcessor::kMinBurstMs, SamplerProcessor::kMaxBurstMs, 1.0);
    rateSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 22);
    rateSlider.setTextValueSuffix (" ms");
    rateSlider.setDoubleClickReturnValue (true, 100.0);
    rateSlider.onValueChange = [this] { processor.setBurstMs ((int) rateSlider.getValue()); };
    addAndMakeVisible (rateSlider);

    tailToggle.setComponentID ("tailToggle");
    tailToggle.setTooltip ("Off: TAIL triggers with the other tabs. On: once, when Play / the note is released.");
    tailToggle.onClick = [this]
    {
        processor.setTailOnRelease (tailToggle.getToggleState());
        timeline.setTailOnRelease (tailToggle.getToggleState());
    };
    addChildComponent (tailToggle);

    randomSampleButton.setComponentID ("randomSample");
    randomSampleButton.setTooltip ("Each play picks a random file in every cell");
    randomModButton.setComponentID ("randomMod");
    randomModButton.setTooltip ("Each play randomises level and speed within the RND ranges");
    for (auto* b : { &randomSampleButton, &randomModButton })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (b);
    }
    randomSampleButton.onClick = [this]
    {
        processor.setRandomSample (randomSampleButton.getToggleState());
        for (auto& page : pages) page->forgetShot();
        updateShotPolling();
    };
    randomModButton.onClick = [this]
    {
        processor.setRandomMod (randomModButton.getToggleState());
        for (auto& page : pages) page->forgetShot();
        refreshPlayControls();
    };

    refreshPlayControls();
    processor.addChangeListener (this);
    addMouseListener (this, true);            // to see clicks inside the cells

    timeline.onDelayChanged = [this] (int layer, float ms, bool committed)
    {
        auto& lib = processor.getLibrary (layer);
        lib.setDelay (pages[(size_t) layer]->getShownSlot(), ms, committed);    // the file on screen
    };
    addAndMakeVisible (timeline);

    scaleSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    scaleSlider.setRange (100.0, 5000.0, 1.0);
    scaleSlider.setSkewFactorFromMidPoint (700.0);       // short and long files both get fine control
    scaleSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 78, 22);
    scaleSlider.setTextValueSuffix (" ms");
    scaleSlider.setDoubleClickReturnValue (true, 1000.0);
    scaleSlider.onValueChange = [this]
    {
        const int ms = (int) scaleSlider.getValue();
        timeline.setScaleMs (ms);
        processor.setScaleMs (ms);
    };
    scaleSlider.setValue ((double) processor.getScaleMs(), juce::dontSendNotification);
    timeline.setScaleMs (processor.getScaleMs());
    addAndMakeVisible (scaleSlider);

#if SAMPLER_PERF_ENABLED
    perfButton.setComponentID ("perfButton");
    perfButton.setClickingTogglesState (true);
    perfButton.onClick = [this]
    {
        overlay.setActive (perfButton.getToggleState());
        layoutOverlay();
    };
    addAndMakeVisible (perfButton);
    addChildComponent (overlay);   // added last so it paints on top of everything
#endif

    // Read the saved size first: setResizeLimits() clamps the (still empty) editor to the
    // minimum size, and resized() would overwrite the saved size with it.
    const int savedWidth = processor.getEditorWidth(), savedHeight = processor.getEditorHeight();

    setResizable (true, true);
    setResizeLimits (900, 680, 2400, 1800);
    setSize (savedWidth, savedHeight);

    activeTab = juce::jlimit (0, layercfg::kTabs - 1, processor.getActiveTab());
    tabs.setCurrentTabIndex (activeTab, false);
    setActiveTab (activeTab);
}

SamplerEditor::~SamplerEditor()
{
    processor.releasePlay();                  // never leave a burst running
    stopTimer();
    processor.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void SamplerEditor::refreshPlayControls()
{
    const bool burst = processor.isBurst();
    (burst ? burstButton : oneShotButton).setToggleState (true, juce::dontSendNotification);
    rateSlider.setValue (processor.getBurstMs(), juce::dontSendNotification);
    rateSlider.setEnabled (burst);
    tailToggle.setToggleState (processor.isTailOnRelease(), juce::dontSendNotification);
    timeline.setTailOnRelease (processor.isTailOnRelease());

    randomSampleButton.setToggleState (processor.isRandomSample(), juce::dontSendNotification);
    randomModButton.setToggleState (processor.isRandomMod(), juce::dontSendNotification);

    for (auto& page : pages)
        page->setRandomActive (processor.isRandomMod());

    for (int t = 0; t < layercfg::kTabs; ++t)
    {
        tabMuteButtons[(size_t) t]->setToggleState (processor.isTabMuted (t), juce::dontSendNotification);
        tabSoloButtons[(size_t) t]->setToggleState (processor.isTabSoloed (t), juce::dontSendNotification);
    }

    muteSoloChanged();
    updateShotPolling();
}

// The audio thread can't post messages, so the views look for new shots. Only while a random
// option is on: otherwise there is no timer at all.
void SamplerEditor::updateShotPolling()
{
    timeline.setFollowingShots (processor.isRandomSample() || processor.isRandomMod());

    if (processor.isRandomSample() || processor.isRandomMod())
    {
        if (! isTimerRunning())
            startTimerHz (20);                     // plenty to see, even at the fastest burst rate
    }
    else
    {
        stopTimer();
    }

    timerCallback();
}

void SamplerEditor::timerCallback()
{
    for (int i = 0; i < layercfg::kCount; ++i)
        if (pages[(size_t) i] != nullptr && i != timeline.getDraggedLayer())    // not under the user's hand
            pages[(size_t) i]->pollShot();

    timeline.flushGhosts();
}

void SamplerEditor::addTabMuteSolo (int tab)
{
    struct Pair : juce::Component
    {
        juce::TextButton mute { "M" }, solo { "S" };
        void resized() override
        {
            mute.setBounds (0, 0, getWidth() / 2 - 1, getHeight());
            solo.setBounds (getWidth() / 2 + 1, 0, getWidth() / 2 - 1, getHeight());
        }
    };

    auto pair = std::make_unique<Pair>();

    for (auto* b : { &pair->mute, &pair->solo })
    {
        b->setClickingTogglesState (true);
        pair->addAndMakeVisible (b);
    }

    pair->mute.setColour (juce::TextButton::buttonOnColourId, theme::danger.darker (0.3f));
    pair->solo.setColour (juce::TextButton::buttonOnColourId, theme::warning.darker (0.5f));
    pair->mute.setComponentID ("tabMute" + juce::String (tab));
    pair->solo.setComponentID ("tabSolo" + juce::String (tab));
    pair->mute.onClick = [this, tab, b = &pair->mute] { processor.setTabMuted (tab, b->getToggleState()); muteSoloChanged(); };
    pair->solo.onClick = [this, tab, b = &pair->solo] { processor.setTabSoloed (tab, b->getToggleState()); muteSoloChanged(); };
    tabMuteButtons[(size_t) tab] = &pair->mute;
    tabSoloButtons[(size_t) tab] = &pair->solo;
    pair->setSize (46, 20);
    tabs.getTabButton (tab)->setExtraComponent (pair.release(), juce::TabBarButton::afterText);
}

void SamplerEditor::changeListenerCallback (juce::ChangeBroadcaster*) { refreshPlayControls(); }

void SamplerEditor::setActiveTab (int tab)
{
    activeTab = juce::jlimit (0, layercfg::kTabs - 1, tab);
    processor.setActiveTab (activeTab);

    for (int i = 0; i < layercfg::kCount; ++i)
        pages[(size_t) i]->setVisible (layercfg::tabOf (i) == activeTab);

    tailToggle.setVisible (activeTab == layercfg::kTailTab);
    timeline.setActiveTab (activeTab);
    focusCell (activeTab * layercfg::kCellsPerTab);
}

void SamplerEditor::focusCell (int index)
{
    focusedPage().setFocused (false);
    focusedCell = index;
    focusedPage().setFocused (true);
    repaint (statusArea);
}

int SamplerEditor::cellAt (juce::Point<int> p) const noexcept
{
    for (int i = 0; i < layercfg::kCount; ++i)
        if (pages[(size_t) i]->isVisible() && pages[(size_t) i]->getBounds().contains (p))
            return i;

    return -1;
}

void SamplerEditor::mouseDown (const juce::MouseEvent& e)
{
    const int cell = cellAt (e.getEventRelativeTo (this).getPosition());

    if (cell >= 0)
        focusCell (cell);
}

// ---- layout -----------------------------------------------------------------
void SamplerEditor::resized()
{
    perf::ScopedTimer timer (perfMon, perf::Id::EditorResize);

    processor.setEditorSize (getWidth(), getHeight());

    const int w = getWidth(), h = getHeight();
    const int pad     = juce::jlimit (8, 18, juce::jmin (w, h) / 30);
    const int gap     = juce::jmax (4, pad / 2);
    const int tabH    = juce::jlimit (28, 38, h / 20);
    const int statusH = juce::jlimit (18, 26, h / 28);
    const int buttonW = juce::jlimit (56, 90, w / 9);

    auto r = getLocalBounds().reduced (pad);

    auto top = r.removeFromTop (tabH);
#if SAMPLER_PERF_ENABLED
    perfButton.setBounds (top.removeFromRight (buttonW));
    top.removeFromRight (gap);
#endif
    playButton.setBounds (top.removeFromRight (buttonW));
    top.removeFromRight (gap);
    tabs.setBounds (top);

    // second row: how Play / notes trigger
    r.removeFromTop (gap);
    auto modeRow = r.removeFromTop (juce::jlimit (24, 30, h / 30));
    oneShotButton.setBounds (modeRow.removeFromLeft (84));
    burstButton.setBounds (modeRow.removeFromLeft (84));
    modeRow.removeFromLeft (pad);
    rateLabelArea = modeRow.removeFromLeft (44);
    rateSlider.setBounds (modeRow.removeFromLeft (180));
    modeRow.removeFromLeft (pad);
    randomSampleButton.setBounds (modeRow.removeFromLeft (112));
    modeRow.removeFromLeft (4);
    randomModButton.setBounds (modeRow.removeFromLeft (130));
    tailToggle.setBounds (modeRow.removeFromRight (juce::jmin (190, modeRow.getWidth())));

    r.removeFromTop (gap);
    statusArea = r.removeFromBottom (statusH);
    r.removeFromBottom (gap / 2);
    contentArea = r;

    // bottom: SCALE row, above it the shared timeline; the rest is the active layer's page
    auto scaleRow = r.removeFromBottom (juce::jlimit (22, 30, h / 26));
    scaleLabelArea = scaleRow.removeFromLeft (juce::jlimit (46, 64, w / 12));
    scaleSlider.setBounds (scaleRow.removeFromLeft (juce::jmin (scaleRow.getWidth(), 420)));
    r.removeFromBottom (gap / 2);

    const int timelineH = juce::jmax (TimelineView::getMinimumHeight(), juce::jmin ((int) ((float) r.getHeight() * 0.46f), r.getHeight() - 300));
    timeline.setBounds (r.removeFromBottom (timelineH));
    r.removeFromBottom (gap);

    // the four cells of a tab, two by two (every tab uses the same places)
    const int cellW = (r.getWidth() - gap) / 2, cellH = (r.getHeight() - gap) / 2;

    for (int i = 0; i < layercfg::kCount; ++i)
    {
        const int c = layercfg::cellOf (i);
        pages[(size_t) i]->setBounds (r.getX() + (c % 2) * (cellW + gap), r.getY() + (c / 2) * (cellH + gap), cellW, cellH);
    }

    layoutOverlay();
}

void SamplerEditor::layoutOverlay()
{
    if (! overlay.isVisible())
        return;

    const auto wb = contentArea;
    const int ow = juce::jmin (wb.getWidth() - 16, PerfOverlay::kPreferredWidth);
    const int oh = juce::jmin (wb.getHeight() - 16, overlay.getPreferredHeight());
    overlay.setBounds (wb.getRight() - ow - 8, wb.getY() + 8, juce::jmax (0, ow), juce::jmax (0, oh));
}

void SamplerEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    g.setColour (theme::subtle);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("SCALE", scaleLabelArea, juce::Justification::centredLeft, false);
    g.drawText ("RATE", rateLabelArea, juce::Justification::centredLeft, false);

    g.setFont (juce::FontOptions (juce::jlimit (12.0f, 15.0f, (float) statusArea.getHeight() * 0.62f)));

    auto area = statusArea;

    if (area.getWidth() > 640)
    {
        g.setColour (theme::subtle);
        g.drawText ("MIDI notes work like Play", area.removeFromRight (260),
                    juce::Justification::centredRight, true);
    }

    g.setColour (focusedPage().isStatusWarning() ? theme::warning : theme::subtle);
    g.drawText (juce::String (layercfg::kTabNames[activeTab]) + " " + juce::String (layercfg::cellOf (focusedCell) + 1) + ":  "
                    + focusedPage().getStatusText(), area,
                juce::Justification::centredLeft, true);
}

bool SamplerEditor::keyPressed (const juce::KeyPress& key)
{
    const auto cmd = juce::ModifierKeys::commandModifier, shift = juce::ModifierKeys::shiftModifier;
    auto& library = focusedPage().getLibrary();

    if (key == juce::KeyPress ('z', cmd, 0))          { library.undo(); return true; }
    if (key == juce::KeyPress ('y', cmd, 0)
        || key == juce::KeyPress ('z', cmd | shift, 0)) { library.redo(); return true; }

    return false;
}

// ---- drag and drop (goes to the cell under the mouse) ----------------------------
bool SamplerEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    if (files == lastDragFiles)
        return lastDragResult;

    lastDragFiles = files;
    lastDragResult = false;

    for (const auto& f : files)
        if (focusedPage().getLibrary().isSupportedFile (juce::File (f)))
        {
            lastDragResult = true;
            break;
        }

    return lastDragResult;
}

void SamplerEditor::highlightDrop (int index)
{
    if (index == dropCell)
        return;

    if (dropCell >= 0)  pages[(size_t) dropCell]->setDropHighlight (false);
    dropCell = index;
    if (dropCell >= 0)  pages[(size_t) dropCell]->setDropHighlight (true);
}

void SamplerEditor::fileDragEnter (const juce::StringArray&, int x, int y)  { highlightDrop (cellAt ({ x, y })); }
void SamplerEditor::fileDragMove (const juce::StringArray&, int x, int y)   { highlightDrop (cellAt ({ x, y })); }

void SamplerEditor::fileDragExit (const juce::StringArray&)
{
    highlightDrop (-1);
    lastDragFiles.clear();
}

void SamplerEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    highlightDrop (-1);
    lastDragFiles.clear();

    const int cell = cellAt ({ x, y });

    if (cell >= 0)
    {
        focusCell (cell);
        pages[(size_t) cell]->getLibrary().addFiles (files);
    }
}
