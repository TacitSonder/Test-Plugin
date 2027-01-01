#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The look: classic Aqua. The user can change the waveform, waveform background and window colours
// and the font (Style menu); the choice is saved for all projects. Message thread only.
// Lucida Grande is used by name (it ships with macOS); nothing of Apple's is bundled.
namespace theme
{
    struct Appearance
    {
        juce::Colour wave   { 0xff2f66ad };
        juce::Colour waveBg { 0xffe3eefb };
        juce::Colour window { 0xffececec };
        bool layerColours = false;          // waveforms take the tab's colour instead of `wave`
        bool pinstripes = true;
        bool shadow = true;                 // soft shadow under the waveforms
        bool lucida = true;
    };
    inline Appearance appearance;

    // Contents of white panels and controls: always dark.
    inline const juce::Colour panel   { 0xffffffff };
    inline const juce::Colour outline { 0xffb4b4b4 };
    inline const juce::Colour accent  { 0xff3d7edb };
    inline const juce::Colour text    { 0xff111111 };
    inline const juce::Colour subtle  { 0xff666666 };
    inline const juce::Colour warning { 0xffb86e00 };
    inline const juce::Colour danger  { 0xffc62f2f };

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

    inline juce::FontOptions font (float height, int style = juce::Font::plain)
    {
        if (appearance.lucida && hasLucidaGrande())
            return juce::FontOptions ("Lucida Grande", height, style);

        return juce::FontOptions (height, style);
    }

    // Colour of each layer's tab.
    inline juce::Colour layerColour (int layer)
    {
        static const juce::Colour colours[] = { juce::Colour (0xffe8961f), juce::Colour (0xff4a70d0),
                                                juce::Colour (0xffc04858), juce::Colour (0xff4f9a46) };
        return colours[layer % 4];
    }

    // Waveform and control colour of a cell. The four cells of a tab stay tellable apart.
    inline juce::Colour cellColour (int tab, int cell)
    {
        const auto base = appearance.layerColours ? layerColour (tab) : appearance.wave;
        switch (cell)
        {
            case 1:  return base.withRotatedHue (0.10f);
            case 2:  return base.withRotatedHue (-0.14f);
            case 3:  return base.withRotatedHue (0.45f);
            default: return base;
        }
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
        auto colour = [&f] (const char* key, juce::Colour fallback)
        { return juce::Colour::fromString (f.getValue (key, fallback.toString())); };
        appearance = { colour ("wave", d.wave), colour ("waveBg", d.waveBg), colour ("window", d.window),
                       f.getBoolValue ("layerColours", d.layerColours), f.getBoolValue ("pinstripes", d.pinstripes),
                       f.getBoolValue ("shadow", d.shadow), f.getBoolValue ("lucida", d.lucida) };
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
        f.saveIfNeeded();
    }

    // ---- drawing -------------------------------------------------------------------
    // The Aqua "gel": gradient body, darker rim, a highlight in the upper half, a soft drop shadow.
    inline void glass (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour tint = {}, bool down = false)
    {
        const bool coloured = ! tint.isTransparent();
        juce::Path shape;
        shape.addRoundedRectangle (r, corner);

        g.setColour (juce::Colours::black.withAlpha (0.16f));
        g.fillPath (shape, juce::AffineTransform::translation (0.0f, 1.2f));

        juce::ColourGradient body (coloured ? tint.darker (0.15f) : juce::Colour (0xffe8e8e8), 0.0f, r.getY(),
                                   coloured ? tint.brighter (1.3f) : juce::Colours::white, 0.0f, r.getBottom(), false);
        body.addColour (0.5, coloured ? tint.brighter (0.25f) : juce::Colour (0xffe6e6e6));
        g.setGradientFill (body);
        g.fillPath (shape);

        if (down)
        {
            g.setColour (juce::Colours::black.withAlpha (0.14f));
            g.fillPath (shape);
        }

        const auto shine = r.reduced (juce::jmin (corner * 0.6f, r.getWidth() * 0.2f), 1.2f).withHeight (r.getHeight() * 0.42f);
        g.setGradientFill ({ juce::Colours::white.withAlpha (0.95f), 0.0f, shine.getY(),
                             juce::Colours::white.withAlpha (0.15f), 0.0f, shine.getBottom(), false });
        g.fillRoundedRectangle (shine, juce::jmin (corner * 0.7f, shine.getHeight() * 0.5f));

        g.setColour (coloured ? tint.darker (0.9f).withAlpha (0.9f) : juce::Colour (0xff7d7d7d));
        g.strokePath (shape, juce::PathStrokeType (1.0f));
    }

    inline void checkBox (juce::Graphics& g, juce::Rectangle<float> box, bool on, bool down = false)
    {
        glass (g, box, 3.5f, on ? accent : juce::Colour(), down);

        if (on)
        {
            juce::Path tick;
            tick.startNewSubPath (box.getX() + box.getWidth() * 0.22f, box.getCentreY());
            tick.lineTo (box.getX() + box.getWidth() * 0.43f, box.getBottom() - box.getHeight() * 0.24f);
            tick.lineTo (box.getRight() - box.getWidth() * 0.02f, box.getY() - box.getHeight() * 0.1f);
            g.setColour (juce::Colours::black);
            g.strokePath (tick, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // Waveform lane: lighter at the top, with a thin border.
    inline void lane (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setGradientFill ({ appearance.waveBg.interpolatedWith (juce::Colours::white, appearance.waveBg.getPerceivedBrightness() > 0.5f ? 0.75f : 0.1f), 0.0f, r.getY(),
                             appearance.waveBg, 0.0f, r.getBottom(), false });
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
