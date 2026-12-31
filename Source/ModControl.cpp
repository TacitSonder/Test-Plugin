#include "ModControl.h"
#include "UiTheme.h"

void ModeSwitch::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto pill = juce::Rectangle<float> (28.0f, 16.0f).withCentre (b.getCentre());

    g.setFont (juce::FontOptions (12.0f));
    g.setColour (envelopeMode ? theme::text : theme::subtle);
    g.drawText ("ENV", b.withRight (pill.getX() - 3.0f), juce::Justification::centredRight, false);
    g.setColour (envelopeMode ? theme::subtle : theme::text);
    g.drawText ("KNOB", b.withLeft (pill.getRight() + 3.0f), juce::Justification::centredLeft, false);

    g.setColour (theme::background);
    g.fillRoundedRectangle (pill, 8.0f);
    g.setColour (theme::outline);
    g.drawRoundedRectangle (pill.reduced (0.5f), 8.0f, 1.0f);

    const float d = pill.getHeight() - 4.0f;                                    // thumb: left = ENV, right = KNOB
    g.setColour (accent);
    g.fillEllipse (envelopeMode ? pill.getX() + 2.0f : pill.getRight() - 2.0f - d, pill.getY() + 2.0f, d, d);
}

void ModeSwitch::mouseDown (const juce::MouseEvent&)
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

    knob.onValueChange = [this] { param.setKnob ((float) knob.getValue()); updateRangeArc(); changed(); };
    knob.onReset = [this] { setTypedValue (juce::String (param.getDefault())); };   // also clears a boost
    knob.onType = [this] { typeValue(); };
    addAndMakeVisible (knob);

    rangeBar.setSliderStyle (juce::Slider::LinearBar);
    rangeBar.setRange (0.0, (double) ModParam::kMaxRandomRange, 0.1);
    rangeBar.setSkewFactorFromMidPoint (4.0);               // fine control for small ranges
    rangeBar.setDoubleClickReturnValue (true, 0.0);
    rangeBar.textFromValueFunction = [isLevel] (double v)
    {
        return v <= 0.0 ? juce::String ("RND off")
                        : "RND " + juce::String::charToString ((juce::juce_wchar) 0x00b1) + juce::String (v, 1) + (isLevel ? " dB" : " st");
    };
    rangeBar.setTooltip ("Random range on each play: drag sideways, double-click for off");
    rangeBar.onValueChange = [this] { param.setRandomRange ((float) rangeBar.getValue()); updateRangeArc(); };
    addAndMakeVisible (rangeBar);

    entry.setJustificationType (juce::Justification::centred);
    entry.setColour (juce::Label::backgroundColourId, theme::background);
    entry.onTextChange = [this] { setTypedValue (entry.getText()); };
    entry.onEditorHide = [this] { entry.setVisible (false); };
    addChildComponent (entry);

    editor.onChanged = [this] (const mod::Envelope& e) { param.setEnvelope (e); changed(); };
    editor.defaultEnvelope = [this] { return param.getDefaultEnvelope(); };
    editor.yLabel = [this] (float n)
    {
        const float u = param.unitsFromNorm ((double) n);
        if (param.getKind() == ModParam::Kind::Speed)
            return "x" + juce::String (u, 2);
        return u <= param.getMin() + 1.0e-3f ? juce::String ("-inf") : juce::String (u, 1) + " dB";
    };
    addChildComponent (editor);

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
    knob.setColour (juce::Slider::rotarySliderFillColourId, c);
    rangeBar.setColour (juce::Slider::trackColourId, c.withAlpha (0.35f));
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
    const auto box = knob.getBounds().withSizeKeepingCentre (juce::jmin (70, knob.getWidth()), 22);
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
    changed();
}

void ModControl::applyMode (bool envelopeMode)
{
    knob.setVisible (! envelopeMode);
    editor.setVisible (envelopeMode);
}

void ModControl::paint (juce::Graphics& g)
{
    g.setColour (theme::subtle);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (title, titleArea, juce::Justification::centred, false);
}

void ModControl::resized()
{
    auto r = getLocalBounds().reduced (4, 0);
    titleArea = r.removeFromTop (16);
    modeSwitch.setBounds (r.removeFromBottom (20));
    rangeBar.setBounds (r.removeFromBottom (18).reduced (2, 1));
    r.removeFromBottom (2);
    knob.setBounds (r);
    editor.setBounds (r);
}
