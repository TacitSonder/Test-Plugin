#include "ModControl.h"
#include "UiTheme.h"

void ModeSwitch::paint (juce::Graphics& g)
{
    theme::powerIcon (g, getLocalBounds().toFloat().getCentre().translated (0.0f, 1.0f), envelopeMode);
}

void ModeSwitch::click()
{
    envelopeMode = ! envelopeMode;
    repaint();

    if (onChange)
        onChange (envelopeMode);
}

// -----------------------------------------------------------------------------
ModControl::ModControl (const juce::String& t, ModParam& p, perf::Monitor& pm) : title (t), param (p), editor (pm)
{
    knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    const bool isLevel = param.getKind() == ModParam::Kind::Level;
    const double lowest = (double) param.getMin();
    knob.textFromValueFunction = [this, isLevel, lowest] (double v)         // level in dB, "-inf" at the bottom
    {
        if (! isLevel)
            return juce::String (v, 2);

        const double db = (double) param.getKnob();                         // may be above the knob's travel
        return db <= lowest + 1.0e-3 ? juce::String ("-inf") : (db > 0.0 ? "+" : "") + juce::String (db, 1) + " dB";
    };

    if (param.getKind() == ModParam::Kind::Speed)            // logarithmic: x1 in the middle, x0.5 and x2 equally far from it
        knob.setNormalisableRange (juce::NormalisableRange<double> (
            (double) param.getMin(), (double) param.getMax(),
            [] (double s, double e, double n) { return s * std::pow (e / s, n); },
            [] (double s, double e, double v) { return std::log (v / s) / std::log (e / s); }));
    else                                                     // -6 dB per halving of the knob travel
    {
        juce::NormalisableRange<double> range (
            (double) param.getMin(), (double) param.getMax(),
            [] (double, double, double p) { return ModParam::levelDbFromPosition (p); },
            [] (double, double, double db) { return ModParam::levelPositionFromDb (db); });
        range.interval = 0.1;                                // dB in 0.1 steps
        knob.setNormalisableRange (range);
    }

    knob.onValueChange = [this] { param.setKnob ((float) knob.getValue()); updateRangeArc(); repaint(); changed(); };
    knob.onReset = [this] { setTypedValue (juce::String (param.getDefault())); };   // also clears a boost
    knob.onType = [this] { typeValue(); };
    addAndMakeVisible (knob);

    rangeBar.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    rangeBar.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    rangeBar.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    rangeBar.setRange (0.0, (double) ModParam::kMaxRandomRange, 0.1);
    rangeBar.setSkewFactorFromMidPoint (4.0);               // fine control for small ranges
    rangeBar.setDoubleClickReturnValue (true, 0.0);
    rangeBar.textFromValueFunction = [isLevel] (double v)
    {
        return v <= 0.0 ? juce::String ("off")
                        : juce::String::charToString ((juce::juce_wchar) 0x00b1) + juce::String (v, 1) + (isLevel ? " dB" : " st");
    };
    rangeBar.setTooltip ("Random range on each play: drag, double-click for off");
    rangeBar.onValueChange = [this] { param.setRandomRange ((float) rangeBar.getValue()); updateRangeArc(); repaint(); };
    addAndMakeVisible (rangeBar);

    entry.setJustificationType (juce::Justification::centred);
    entry.setColour (juce::Label::backgroundColourId, theme::panel);
    entry.onTextChange = [this] { setTypedValue (entry.getText()); };
    entry.onEditorHide = [this] { entry.setVisible (false); };
    addChildComponent (entry);

    editor.onChanged = [this] (const mod::Envelope& e)
    {
        param.setEnvelope (e);
        if (! param.isEnvelopeMode())           // editing an envelope switches it on
            modeSwitch.click();
        else
            changed();
    };
    editor.defaultEnvelope = [this] { return param.getDefaultEnvelope(); };
    editor.yLabel = [this] (float n)
    {
        const float u = param.unitsFromNorm ((double) n);
        if (param.getKind() == ModParam::Kind::Speed)
            return "x" + juce::String (u, 2);
        return u <= param.getMin() + 1.0e-3f ? juce::String ("-inf") : juce::String (u, 1) + " dB";
    };

    modeSwitch.onChange = [this] (bool env) { param.setEnvelopeMode (env); applyMode (env); changed(); };
    addAndMakeVisible (modeSwitch);

    refresh();
}

void ModControl::refresh()
{
    knob.setValue ((double) param.getKnob(), juce::dontSendNotification);
    rangeBar.setValue ((double) param.getRandomRange(), juce::dontSendNotification);
    rangeBar.updateText();
    updateRangeArc();
    editor.setEnvelope (param.getEnvelope());
    modeSwitch.setEnvelopeMode (param.isEnvelopeMode());
    applyMode (param.isEnvelopeMode());
    changed();                                        // e.g. a project was loaded
}

void ModControl::setAccent (juce::Colour c)
{
    rangeBar.setColour (juce::Slider::textBoxTextColourId, theme::text);       // the bar is white
    knob.setColour (juce::Slider::rotarySliderFillColourId, c);
    rangeBar.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff5ac8e8));
    editor.setAccent (c);
    modeSwitch.setAccent (c);
    knob.repaint();
}

void ModControl::setRandomActive (bool active)
{
    knob.getProperties().set ("rndOn", active);
    rangeBar.setAlpha (active ? 1.0f : 0.5f);
    knob.repaint();
}

// Where the random range reaches, as knob positions (drawn by the look-and-feel).
void ModControl::updateRangeArc()
{
    const double r = (double) param.getRandomRange(), value = (double) param.getKnob();
    double lo = 0.0, hi = 0.0;

    if (r > 0.0)
    {
        const bool speed = param.getKind() == ModParam::Kind::Speed;
        const double a = speed ? value * std::pow (2.0, -r / 12.0) : value - r;
        const double b = speed ? value * std::pow (2.0, r / 12.0) : value + r;
        lo = juce::jlimit (0.0, 1.0, param.toNorm ((float) a));
        hi = juce::jlimit (0.0, 1.0, param.toNorm ((float) b));
    }

    knob.getProperties().set ("rndLo", lo);
    knob.getProperties().set ("rndHi", hi);
    knob.repaint();
}

void ModControl::typeValue()
{
    const float v = param.getKnob();
    const auto box = valueArea.withSizeKeepingCentre (valueArea.getWidth(), 20);
    entry.setBounds (box);
    entry.setText (juce::String (v, 2), juce::dontSendNotification);
    entry.setVisible (true);
    entry.showEditor();
}

void ModControl::setTypedValue (const juce::String& text)
{
    const auto t = text.trim().toLowerCase();

    if (t.startsWith ("-inf"))
        param.setKnob (param.getMin());
    else if (t.containsAnyOf ("0123456789"))
        param.setKnob ((float) t.replaceCharacter (',', '.').trimCharactersAtStart ("x+").getDoubleValue());
    else
        return;

    knob.setValue ((double) param.getKnob(), juce::dontSendNotification);   // clamps a boost to the top
    updateRangeArc();
    repaint();
    changed();
}

void ModControl::applyMode (bool envelopeMode)
{
    knob.setAlpha (envelopeMode ? 0.4f : 1.0f);          // the envelope is in charge
    repaint();
}

void ModControl::paint (juce::Graphics& g)
{
    theme::module (g, getLocalBounds());
    g.setColour (theme::panel);
    g.fillRect (titleArea);
    g.setColour (theme::text);
    g.setFont (theme::font (12.5f, juce::Font::bold));
    g.drawText (title, titleArea.withTrimmedLeft (24), juce::Justification::centredLeft, false);

    g.setFont (theme::font (11.5f, juce::Font::bold));
    g.drawText (title.substring (0, 1) + title.substring (1).toLowerCase(), labelArea, juce::Justification::centred, false);
    g.drawText ("Random", randomLabelArea, juce::Justification::centred, false);
    g.setColour (theme::orange);
    g.setFont (theme::font (11.5f));
    g.drawText (knob.getTextFromValue (knob.getValue()), valueArea, juce::Justification::centred, false);
    g.drawText (rangeBar.getTextFromValue (rangeBar.getValue()), randomArea, juce::Justification::centred, false);
}

void ModControl::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (valueArea.contains (e.getPosition()))
        typeValue();
}

void ModControl::resized()
{
    auto r = getLocalBounds().reduced (5, 4);
    titleArea = r.removeFromTop (18);
    modeSwitch.setBounds (titleArea.withWidth (22));

    labelArea = r.removeFromBottom (14);
    valueArea = r.removeFromBottom (14);
    randomLabelArea = labelArea.removeFromRight (labelArea.getWidth() / 2);
    randomArea = valueArea.removeFromRight (valueArea.getWidth() / 2);
    auto right = r.removeFromRight (r.getWidth() / 2);
    knob.setBounds (r);
    rangeBar.setBounds (right);
}
