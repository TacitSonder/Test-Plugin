#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "EnvelopeEditor.h"
#include "LayerParams.h"

#include <functional>

// "ENV  (o)  KNOB" toggle.
class ModeSwitch : public juce::Component
{
public:
    std::function<void (bool envelopeMode)> onChange;

    void setEnvelopeMode (bool b)         { if (b != envelopeMode) { envelopeMode = b; repaint(); } }
    void setAccent (juce::Colour c)       { accent = c; repaint(); }
    bool isEnvelopeMode() const noexcept  { return envelopeMode; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    bool envelopeMode = false;
    juce::Colour accent { 0xff4fc3f7 };
};

// The big knob: double-click the number in the middle to type a value, the ring to reset.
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

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const float radius = (float) juce::jmin (getWidth(), getHeight()) * 0.5f;

        if (e.position.getDistanceFrom (getLocalBounds().toFloat().getCentre()) < radius * 0.55f)
        {
            if (onType) onType();
        }
        else if (onReset)
        {
            onReset();
        }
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
    void setRandomActive (bool);                      // is level / speed randomisation switched on?

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void applyMode (bool envelopeMode);
    void typeValue();
    void setTypedValue (const juce::String&);
    void updateRangeArc();
    void changed()                                    { if (onChange) onChange(); }

    juce::String title;
    ModParam& param;
    Knob knob;
    juce::Slider rangeBar;                            // RND +/- under the knob
    juce::Label entry;                                // shown only while typing
    EnvelopeEditor editor;
    ModeSwitch modeSwitch;
    juce::Rectangle<int> titleArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModControl)
};
