#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The look: classic Aqua. The user can change the waveform, waveform background and window colours
// and the font (Style menu); the choice is saved for all projects. Message thread only.
// Lucida Grande is used by name (it ships with macOS); nothing of Apple's is bundled.
namespace theme
{
    struct Appearance
    {
        juce::Colour wave   { 0xff3b4550 };      // editor waveform
        juce::Colour waveBg { 0xffa9bccd };      // editor background
        juce::Colour window { 0xff23272d };
        bool layerColours = false;          // waveforms take the tab's colour instead of `wave`
        bool pinstripes = false;
        bool shadow = false;                // soft shadow under the waveforms
        bool lucida = false;                // otherwise a condensed face
        juce::Colour track  { 0xff2f8fe0 };      // timeline waveforms
    };
    inline Appearance appearance;

    inline const juce::Colour panel   { 0xff2d333b };     // modules and lists
    inline const juce::Colour raised  { 0xff3a414a };
    inline const juce::Colour outline { 0xff15181c };
    inline const juce::Colour accent  { 0xff3c6a94 };
    inline const juce::Colour text    { 0xffd5dbe2 };
    inline const juce::Colour subtle  { 0xff8f99a6 };
    inline const juce::Colour warning { 0xffe8e23a };
    inline const juce::Colour danger  { 0xffc8393f };
    inline const juce::Colour orange  { 0xfff08a28 };
    inline const juce::Colour yellow  { 0xffe8e23a };
    inline const juce::Colour slotNo  { 0xff8cc63f };

    inline juce::Colour textOn (juce::Colour fill)      // black or white, whichever reads better
    {
        return fill.getPerceivedBrightness() > 0.55f ? juce::Colours::black.withAlpha (0.85f) : juce::Colours::white;
    }
    // Directly on the window background, which may be dark.
    inline juce::Colour windowText()    { return textOn (appearance.window); }
    inline juce::Colour windowSubtle()  { return windowText().withMultipliedAlpha (0.7f); }

    inline bool hasLucidaGrande()
    {
        static const bool found = juce::Font::findAllTypefaceNames().contains ("Lucida Grande");
        return found;
    }

    inline const juce::String& condensedName()
    {
        static const juce::String name = []
        {
            const auto all = juce::Font::findAllTypefaceNames();
            for (const auto* n : { "Roboto Condensed", "Avenir Next Condensed", "DIN Condensed", "Arial Narrow" })
                if (all.contains (n))
                    return juce::String (n);
            return juce::String();
        }();
        return name;
    }

    inline juce::FontOptions font (float height, int style = juce::Font::plain)
    {
        if (appearance.lucida && hasLucidaGrande())
            return juce::FontOptions ("Lucida Grande", height, style);

        if (condensedName().isNotEmpty())
            return juce::FontOptions (condensedName(), height + 0.5f, style);

        return juce::FontOptions (height, style);
    }

    // Colour of each layer's tab.
    inline juce::Colour layerColour (int layer)
    {
        static const juce::Colour colours[] = { juce::Colour (0xfff08a28), juce::Colour (0xff5ac8e8),
                                                juce::Colour (0xffe86a70), juce::Colour (0xff8cc63f) };
        return colours[layer % 4];
    }

    // Waveform and control colour of a cell. The four cells of a tab stay tellable apart.
    inline juce::Colour cellColour (int tab, int cell)
    {
        const auto base = appearance.layerColours ? layerColour (tab) : appearance.track;
        switch (cell)
        {
            case 1:  return base.withRotatedHue (-0.09f);
            case 2:  return base.withRotatedHue (0.14f);
            case 3:  return base.withRotatedHue (-0.22f);
            default: return base;
        }
    }

    inline juce::Colour editorWave (int tab)
    {
        return appearance.layerColours ? layerColour (tab).darker (0.9f) : appearance.wave;
    }

    // ---- saved settings ----------------------------------------------------------
    inline juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "SampleDrop";
        o.filenameSuffix = ".settings";
        o.folderName = "SampleDrop";
        o.osxLibrarySubFolder = "Application Support";
        return o;
    }

    inline void load()
    {
        juce::PropertiesFile f (settingsOptions());
        const Appearance d;

        if (! f.getBoolValue ("look2"))          // colours saved by the previous look would not fit this one
        {
            appearance = d;
            return;
        }

        auto colour = [&f] (const char* key, juce::Colour fallback)
        { return juce::Colour::fromString (f.getValue (key, fallback.toString())); };
        appearance = { colour ("wave", d.wave), colour ("waveBg", d.waveBg), colour ("window", d.window),
                       f.getBoolValue ("layerColours", d.layerColours), f.getBoolValue ("pinstripes", d.pinstripes),
                       f.getBoolValue ("shadow", d.shadow), f.getBoolValue ("lucida", d.lucida), colour ("track", d.track) };
    }

    inline void save()
    {
        juce::PropertiesFile f (settingsOptions());
        f.setValue ("wave", appearance.wave.toString());
        f.setValue ("waveBg", appearance.waveBg.toString());
        f.setValue ("window", appearance.window.toString());
        f.setValue ("layerColours", appearance.layerColours);
        f.setValue ("pinstripes", appearance.pinstripes);
        f.setValue ("shadow", appearance.shadow);
        f.setValue ("lucida", appearance.lucida);
        f.setValue ("track", appearance.track.toString());
        f.setValue ("look2", true);
        f.saveIfNeeded();
    }

    // ---- drawing -------------------------------------------------------------------
    // ---- drawing -------------------------------------------------------------------
    // A flat rack button: dark border, thin light line along the top.
    inline void glass (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour tint = {}, bool down = false)
    {
        const auto fill = tint.isTransparent() ? juce::Colour (0xff444c56) : tint;
        g.setColour (down ? fill.darker (0.3f) : fill);
        g.fillRoundedRectangle (r, corner);
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.fillRect (r.getX() + corner, r.getY() + 1.0f, r.getWidth() - 2.0f * corner, 1.0f);
        g.setColour (outline);
        g.drawRoundedRectangle (r, corner, 1.0f);
    }

    inline void checkBox (juce::Graphics& g, juce::Rectangle<float> box, bool on, bool down = false)
    {
        glass (g, box, 2.0f, on ? accent : juce::Colour (0xff1b1e23), down);

        if (on)
        {
            g.setColour (yellow);
            g.fillRect (box.reduced (4.0f));
        }
    }

    // A module: raised plate with a bevel.
    inline void module (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour fill = raised)
    {
        const auto r = area.toFloat().reduced (0.5f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRect (r.getX() + 2.0f, r.getY() + 1.0f, r.getWidth() - 4.0f, 1.0f);
        g.setColour (outline);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
    }

    inline void powerIcon (juce::Graphics& g, juce::Point<float> c, bool on, juce::Colour onColour = danger)
    {
        juce::Path p;
        p.addCentredArc (c.x, c.y, 6.0f, 6.0f, 0.0f, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
        p.startNewSubPath (c.x, c.y - 8.0f);
        p.lineTo (c.x, c.y - 2.0f);
        g.setColour (on ? onColour : juce::Colour (0xff7d8690));
        g.strokePath (p, juce::PathStrokeType (2.0f));
    }

    // Editor waveform background.
    inline void lane (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (appearance.waveBg);
        g.fillRect (r);
    }

    inline void windowBackground (juce::Graphics& g, juce::Rectangle<int> r)
    {
        g.setColour (appearance.window);
        g.fillRect (r);

        if (appearance.pinstripes)
        {
            static const juce::Image tile = []
            {
                juce::Image image (juce::Image::ARGB, 4, 4, true);
                juce::Graphics t (image);
                t.setColour (juce::Colours::white.withAlpha (0.55f));
                t.fillRect (0, 0, 4, 1);
                t.setColour (juce::Colours::black.withAlpha (0.045f));
                t.fillRect (0, 2, 4, 1);
                return image;
            }();
            g.setTiledImageFill (tile, 0, 0, 1.0f);
            g.fillRect (r);
        }
    }
}
