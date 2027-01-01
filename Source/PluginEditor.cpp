#include "PluginEditor.h"
#include "UiTheme.h"

#include <juce_gui_extra/juce_gui_extra.h>

SamplerLookAndFeel::SamplerLookAndFeel()
{
    setColourScheme (getLightColourScheme());
    applyColours();
}

void SamplerLookAndFeel::applyColours()
{
    setColour (juce::ComboBox::textColourId, theme::text);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xfff6f6f6));
    setColour (juce::PopupMenu::textColourId, theme::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxTextColourId, theme::windowText());
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::trackColourId, theme::accent);
    setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);     // white gel
    setColour (juce::TextButton::buttonOnColourId, theme::accent);                    // blue gel
    setColour (juce::TextButton::textColourOffId, theme::text);
    setColour (juce::TextButton::textColourOnId, theme::text);
    setColour (juce::ToggleButton::textColourId, theme::windowText());
    setColour (juce::Label::textColourId, theme::text);
}

void SamplerLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& colour, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f, 1.5f);
    // Segmented pairs (One shot | Burst) keep square inner corners.
    const float corner = b.getConnectedEdgeFlags() != 0 ? 4.0f : r.getHeight() * 0.5f;
    theme::glass (g, r, corner, colour.isTransparent() ? colour : colour.withAlpha (1.0f), down);

    if (over && ! down)
    {
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.fillRoundedRectangle (r, corner);
    }

    if (! b.isEnabled())
    {
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.fillRoundedRectangle (r, corner);
    }
}

void SamplerLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool down)
{
    const float size = 14.0f;
    theme::checkBox (g, { 2.0f, ((float) b.getHeight() - size) * 0.5f, size, size }, b.getToggleState(), down);
    g.setColour (theme::windowText().withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
    g.setFont (theme::font (12.0f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (21), juce::Justification::centredLeft, 1);
}

// Aqua pop-up menu: white gel with a blue cap holding two arrows.
void SamplerLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f, 2.0f);
    theme::glass (g, r, 5.0f, {}, down);

    auto cap = r;
    cap = cap.removeFromRight (20.0f);
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (cap.getSmallestIntegerContainer());
        theme::glass (g, r, 5.0f, theme::accent, down);
    }

    juce::Path arrows;
    const float x = cap.getCentreX(), y = cap.getCentreY();
    arrows.addTriangle (x - 3.5f, y - 1.5f, x + 3.5f, y - 1.5f, x, y - 6.0f);
    arrows.addTriangle (x - 3.5f, y + 1.5f, x + 3.5f, y + 1.5f, x, y + 6.0f);
    g.setColour (theme::text.withAlpha (box.isEnabled() ? 1.0f : 0.4f));
    g.fillPath (arrows);
}

void SamplerLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (4, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

// Round glass knob on a recessed track. A LinearBar slider (RND) is a small white well.
void SamplerLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                           juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);

    if (style == juce::Slider::LinearBar)
    {
        g.setColour (theme::panel);
        g.fillRect (area);
        g.setColour (slider.findColour (juce::Slider::trackColourId).withAlpha (0.28f));
        g.fillRect (area.withRight (pos));
        g.setColour (juce::Colour (0xff808080));
        g.drawRect (area, 1.0f);
        return;
    }

    const auto track = area.withSizeKeepingCentre (area.getWidth(), 5.0f);
    g.setGradientFill ({ juce::Colour (0xff8a8a8a), 0.0f, track.getY(), juce::Colour (0xfff2f2f2), 0.0f, track.getBottom(), false });
    g.fillRoundedRectangle (track, 2.5f);
    g.setColour (juce::Colour (0xff777777));
    g.drawRoundedRectangle (track, 2.5f, 0.8f);

    const double lo = slider.getProperties().getWithDefault ("rndLo", 0.0);     // random range
    const double hi = slider.getProperties().getWithDefault ("rndHi", 0.0);

    if (hi > lo)
    {
        const bool on = slider.getProperties().getWithDefault ("rndOn", false);
        g.setColour (theme::accent.withAlpha (on ? 0.9f : 0.35f));
        g.fillRoundedRectangle (area.getX() + (float) lo * area.getWidth(), track.getY() + 0.5f,
                                (float) (hi - lo) * area.getWidth(), track.getHeight() - 1.0f, 2.0f);
    }

    const float d = juce::jmin (16.0f, area.getHeight());
    theme::glass (g, juce::Rectangle<float> (d, d).withCentre ({ pos, area.getCentreY() }), d * 0.5f,
                  slider.isEnabled() ? theme::accent : juce::Colour (0xffbbbbbb));
}

// The small M / S buttons are too narrow for the default text margins.
void SamplerLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool down)
{
    if (b.getWidth() >= 32)
    {
        juce::LookAndFeel_V4::drawButtonText (g, b, over, down);
        return;
    }

    g.setFont (theme::font (12.0f));
    g.setColour (theme::text);
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

// An Aqua segmented tab control: blue gel for the open tab, a dot in the layer's colour.
void SamplerLookAndFeel::drawTabButton (juce::TabBarButton& button, juce::Graphics& g, bool isMouseOver, bool down)
{
    const auto area = button.getActiveArea().toFloat();
    const auto r = area.withSizeKeepingCentre (area.getWidth() + 1.0f, juce::jmin (26.0f, area.getHeight() - 3.0f));
    const bool first = button.getIndex() == 0;
    const bool last = button.getIndex() == button.getTabbedButtonBar().getNumTabs() - 1;

    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (area.toNearestInt());
        auto shape = r;
        if (! first) shape.setLeft (shape.getX() - 12.0f);          // rounded only at the ends of the bar
        if (! last)  shape.setRight (shape.getRight() + 12.0f);
        theme::glass (g, shape, 10.0f, button.isFrontTab() ? theme::accent : juce::Colour(), down && isMouseOver);
    }

    if (! first)
    {
        g.setColour (juce::Colour (0xff808080));
        g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
    }

    g.setColour (button.getTabBackgroundColour());
    g.fillEllipse (r.getX() + 9.0f, r.getCentreY() - 4.0f, 8.0f, 8.0f);
    g.setColour (theme::text);
    g.setFont (theme::font (13.0f));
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
    theme::load();
    lookAndFeel.applyColours();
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
        addAndMakeVisible (b);

    styleButton.setComponentID ("style");
    styleButton.setTooltip ("Colours and font");
    styleButton.onClick = [this] { showStyleMenu(); };
    addAndMakeVisible (styleButton);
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
    sendLookAndFeelChange();                  // sliders made their value boxes before they had our colours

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
            const int h = juce::jmin (getHeight(), 22), y = (getHeight() - h) / 2;
            mute.setBounds (0, y, getWidth() / 2 - 1, h);
            solo.setBounds (getWidth() / 2 + 1, y, getWidth() / 2 - 1, h);
        }
    };

    auto pair = std::make_unique<Pair>();

    for (auto* b : { &pair->mute, &pair->solo })
    {
        b->setClickingTogglesState (true);
        pair->addAndMakeVisible (b);
    }

    pair->mute.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe8605a));
    pair->solo.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xfff0b73a));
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

// ---- style menu ----------------------------------------------------------------
namespace
{
    struct Preset { const char* name; juce::uint32 argb; };
    constexpr Preset kWave[]   = { { "Aqua blue", 0xff2f66ad }, { "Navy", 0xff16345f }, { "Graphite", 0xff5d6875 },
                                   { "Green", 0xff4f8a3c }, { "Orange", 0xffd9780f }, { "Purple", 0xff7a4fa8 } };
    constexpr Preset kBg[]     = { { "Pale blue", 0xffe3eefb }, { "White", 0xffffffff }, { "Light grey", 0xffe6e8ec },
                                   { "Cream", 0xfffaf3dc }, { "Deep blue", 0xff2d5591 }, { "Charcoal", 0xff2a2d31 } };
    constexpr Preset kWindow[] = { { "Aqua grey", 0xffececec }, { "White", 0xfff9f9f9 }, { "Silver", 0xffd2d4d7 },
                                   { "Blue grey", 0xffdbe3ee }, { "Graphite", 0xff45484e } };

    struct ColourPicker : juce::ColourSelector, private juce::ChangeListener
    {
        ColourPicker (juce::Colour start, std::function<void (juce::Colour)> f)
            : juce::ColourSelector (juce::ColourSelector::showColourAtTop | juce::ColourSelector::showSliders
                                    | juce::ColourSelector::showColourspace),
              apply (std::move (f))
        {
            setCurrentColour (start, juce::dontSendNotification);
            setSize (260, 320);
            addChangeListener (this);
        }
        void changeListenerCallback (juce::ChangeBroadcaster*) override { apply (getCurrentColour().withAlpha (1.0f)); }
        std::function<void (juce::Colour)> apply;
    };
}

// IDs: 100+ waveform, 200+ waveform background, 300+ window; x99 = custom. 1.. = the switches.
void SamplerEditor::showStyleMenu()
{
    const auto& a = theme::appearance;
    auto colours = [] (int base, const auto& presets, juce::Colour current, bool presetActive)
    {
        juce::PopupMenu m;
        int i = 0;
        for (const auto& p : presets)
            m.addItem (base + i++, p.name, true, presetActive && current == juce::Colour (p.argb));
        m.addSeparator();
        m.addItem (base + 99, juce::String::fromUTF8 ("Custom\xe2\x80\xa6"));
        return m;
    };

    auto wave = colours (100, kWave, a.wave, ! a.layerColours);
    wave.addItem (1, "Layer colours", true, a.layerColours);
    auto window = colours (300, kWindow, a.window, true);
    window.addItem (2, "Pinstripes", true, a.pinstripes);

    juce::PopupMenu fonts;
    fonts.addItem (3, theme::hasLucidaGrande() ? "Lucida Grande" : "Lucida Grande (not installed)",
                   theme::hasLucidaGrande(), a.lucida && theme::hasLucidaGrande());
    fonts.addItem (4, "System default", true, ! a.lucida || ! theme::hasLucidaGrande());

    juce::PopupMenu menu;
    menu.addSubMenu ("Waveform colour", wave);
    menu.addSubMenu ("Waveform background", colours (200, kBg, a.waveBg, true));
    menu.addSubMenu ("Window background", window);
    menu.addSubMenu ("Font", fonts);
    menu.addItem (5, "Waveform shadow", true, a.shadow);
    menu.addSeparator();
    menu.addItem (6, "Reset style");

    menu.setLookAndFeel (&lookAndFeel);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (styleButton).withParentComponent (this),
                        [safe = juce::Component::SafePointer<SamplerEditor> (this)] (int id)
                        {
                            if (safe != nullptr && id != 0)
                                safe->styleMenuChosen (id);
                        });
}

void SamplerEditor::styleMenuChosen (int id)
{
    auto& a = theme::appearance;

    if (id >= 100)
    {
        const int group = id / 100, item = id % 100;
        auto set = [this, group] (juce::Colour c)
        {
            auto& ap = theme::appearance;
            if (group == 1)       { ap.wave = c; ap.layerColours = false; }
            else if (group == 2)  ap.waveBg = c;
            else                  ap.window = c;
            appearanceChanged();
        };

        if (item == 99)
        {
            auto picker = std::make_unique<ColourPicker> (group == 1 ? a.wave : group == 2 ? a.waveBg : a.window,
                [safe = juce::Component::SafePointer<SamplerEditor> (this), set] (juce::Colour c) { if (safe != nullptr) set (c); });
            picker->setLookAndFeel (&lookAndFeel);
            juce::CallOutBox::launchAsynchronously (std::move (picker), styleButton.getBounds(), this);
            return;
        }

        set (juce::Colour (group == 1 ? kWave[item].argb : group == 2 ? kBg[item].argb : kWindow[item].argb));
        return;
    }

    if (id == 1) a.layerColours = ! a.layerColours;
    if (id == 2) a.pinstripes = ! a.pinstripes;
    if (id == 3) a.lucida = true;
    if (id == 4) a.lucida = false;
    if (id == 5) a.shadow = ! a.shadow;
    if (id == 6) a = {};
    appearanceChanged();
}

void SamplerEditor::appearanceChanged()
{
    theme::save();
    lookAndFeel.applyColours();

    for (auto& page : pages)
        page->appearanceChanged();

    timeline.appearanceChanged();
    sendLookAndFeelChange();          // repaints every component, including cached images
    resized();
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
    styleButton.setBounds (top.removeFromRight (juce::jmin (70, buttonW)));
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
    theme::windowBackground (g, getLocalBounds());

    g.setColour (theme::windowText());
    g.setFont (theme::font (12.0f));
    g.drawText ("Scale:", scaleLabelArea, juce::Justification::centredLeft, false);
    g.drawText ("Rate", rateLabelArea, juce::Justification::centredLeft, false);

    g.setFont (theme::font (juce::jlimit (11.0f, 13.0f, (float) statusArea.getHeight() * 0.55f)));
    auto area = statusArea;

    if (area.getWidth() > 640)
    {
        g.setColour (theme::windowSubtle());
        g.drawText ("MIDI notes work like Play", area.removeFromRight (260), juce::Justification::centredRight, true);
    }

    g.setColour (focusedPage().isStatusWarning() ? theme::warning : theme::windowSubtle());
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
