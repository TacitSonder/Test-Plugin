#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "EnvelopeEditor.h"
#include "LayerParams.h"

#include <functional>

// The "Envelope" checkbox: off = the slider is used.
class ModeSwitch : public juce::Component
{
public:
    std::function<void (bool envelopeMode)> onChange;

    void setEnvelopeMode (bool b)         { if (b != envelopeMode) { envelopeMode = b; repaint(); } }
    void setAccent (juce::Colour c)       { accent = c; repaint(); }
    bool isEnvelopeMode() const noexcept  { return envelopeMode; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { click(); }
    void click();

private:
    bool envelopeMode = false;
    juce::Colour accent { 0xff4fc3f7 };
};

// The SPEED / LEVEL slider: double-click or Alt-click resets. Typing: double-click the value.
class Knob : public juce::Slider
{
public:
    std::function<void()> onType, onReset;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isAltDown())
        {
            if (onReset) onReset();
        }
        else
        {
            juce::Slider::mouseDown (e);
        }
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (onReset) onReset();
    }
};

// One modulatable parameter of a layer: a title, a knob that can be swapped for an envelope
// editor, and the ENV/KNOB switch. Bound to a ModParam, so every future layer reuses it as is.
class ModControl : public juce::Component
{
public:
    ModControl (const juce::String& title, ModParam&, perf::Monitor&);

    std::function<void()> onChange;                   // the ModParam was changed (or re-read)
    void refresh();                                   // re-read everything from the ModParam
    void setAccent (juce::Colour c);                  // the layer's colour: knob arc, envelope, switch
    void setRandomActive (bool);
    EnvelopeEditor& getEditor() noexcept      { return editor; }     // placed by the owner
    juce::NormalisableRange<double> getKnobRange() { return knob.getNormalisableRange(); }
    void toggleEnvelope()                     { modeSwitch.click(); }                      // is level / speed randomisation switched on?

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDoubleClick (const juce::MouseEvent&) override;   // on the value: type it
    bool isEnvelopeMode() const noexcept      { return param.isEnvelopeMode(); }

private:
    void applyMode (bool envelopeMode);
public:
    void setTypedValue (const juce::String&);

private:
    void typeValue();
    void updateRangeArc();
    void changed()                                    { if (onChange) onChange(); }

    juce::String title;
    ModParam& param;
    Knob knob;
    juce::Slider rangeBar;                            // RND +/- under the knob
    juce::Label entry;                                // shown only while typing
    EnvelopeEditor editor;
    ModeSwitch modeSwitch;
    juce::Rectangle<int> titleArea, valueArea, randomArea, labelArea, randomLabelArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModControl)
};
