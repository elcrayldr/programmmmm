#include "Theme.h"

namespace cray::theme
{
    using juce::Colour;
    namespace Colours = juce::Colours;
    using juce::Graphics;
    using juce::Rectangle;
    using juce::Point;

    juce::Font font (float height, bool bold, float tracking)
    {
        static const juce::String family = []
        {
            const auto installed = juce::Font::findAllTypefaceNames();
            for (const auto* name : { "Bahnschrift", "Segoe UI", "Arial" })
                if (installed.contains (name))
                    return juce::String (name);
            return juce::Font::getDefaultSansSerifFontName();
        }();

        return juce::Font (juce::FontOptions (family, height, bold ? juce::Font::bold : juce::Font::plain).withKerningFactor (tracking));
    }

    juce::StringArray* textAudit = nullptr;

    void label (Graphics& g, const juce::String& text, Rectangle<float> area, juce::Justification just, bool mayShorten)
    {
        if (textAudit != nullptr && ! mayShorten)
        {
            const float needed = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text);
            if (needed > area.getWidth() + 0.5f)
                textAudit->addIfNotAlreadyThere (text + ": needs " + juce::String (needed, 1) + ", has " + juce::String (area.getWidth(), 1));
        }
        g.drawText (text, area, just, mayShorten);
    }

    void engraved (Graphics& g, const juce::String& text, Rectangle<float> area, juce::Justification just, const juce::Font& f, Colour colour)
    {
        g.setFont (f);
        g.setColour (Colours::black.withAlpha (0.75f));
        label (g, text, area.translated (0.0f, -1.0f), just, false);
        g.setColour (Colours::white.withAlpha (0.10f));
        label (g, text, area.translated (0.0f, 1.0f), just, false);
        g.setColour (colour);
        label (g, text, area, just, false);
    }

    void recess (Graphics& g, Rectangle<float> r, float corner, Colour fill)
    {
        // Outer lip: shadow on top, light on the bottom, as if milled into the plate.
        g.setGradientFill ({ Colours::black.withAlpha (0.85f), 0.0f, r.getY() - 3.0f, Colours::white.withAlpha (0.16f), 0.0f, r.getBottom() + 3.0f, false });
        g.fillRoundedRectangle (r.expanded (2.5f), corner + 2.5f);
        g.setColour (Colour (0xff050606));
        g.fillRoundedRectangle (r.expanded (1.0f), corner + 1.0f);
        g.setGradientFill ({ fill.darker (0.5f), 0.0f, r.getY(), fill.brighter (0.06f), 0.0f, r.getBottom(), false });
        g.fillRoundedRectangle (r, corner);

        juce::Path clip;
        clip.addRoundedRectangle (r, corner);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (clip);
        g.setGradientFill ({ Colours::black.withAlpha (0.65f), 0.0f, r.getY(), Colours::transparentBlack, 0.0f, r.getY() + 12.0f, false });
        g.fillRect (r.withHeight (12.0f));
    }

    void glassShine (Graphics& g, Rectangle<float> r, float corner)
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (r, corner);
        g.reduceClipRegion (clip);

        juce::Path shine;
        shine.startNewSubPath (r.getX(), r.getY());
        shine.lineTo (r.getX() + r.getWidth() * 0.62f, r.getY());
        shine.lineTo (r.getX() + r.getWidth() * 0.40f, r.getBottom());
        shine.lineTo (r.getX(), r.getBottom());
        shine.closeSubPath();
        g.setGradientFill ({ Colours::white.withAlpha (0.055f), r.getX(), r.getY(), Colours::white.withAlpha (0.0f), r.getX(), r.getBottom(), false });
        g.fillPath (shine);
        g.setColour (Colours::white.withAlpha (0.10f));
        g.drawLine (r.getX() + corner, r.getY() + 0.8f, r.getRight() - corner, r.getY() + 0.8f, 1.0f);
    }

    void screw (Graphics& g, Point<float> c, float radius, float angle)
    {
        const auto r = Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c);
        g.setGradientFill ({ Colours::black.withAlpha (0.8f), c.x, c.y, Colours::transparentBlack, c.x, c.y + radius * 1.45f, true });
        g.fillEllipse (r.expanded (radius * 0.45f));
        g.setGradientFill ({ Colour (0xffa7a9ad), r.getX(), r.getY(), Colour (0xff3b3d41), r.getRight(), r.getBottom(), false });
        g.fillEllipse (r);
        g.setGradientFill ({ Colour (0xff55585d), r.getX(), r.getY(), Colour (0xff8b8d92), r.getRight(), r.getBottom(), false });
        g.fillEllipse (r.reduced (radius * 0.16f));

        // Hexagon socket.
        juce::Path hex;
        hex.addPolygon (c, 6, radius * 0.52f, angle);
        g.setColour (Colour (0xff0d0e10));
        g.fillPath (hex);
        g.setColour (Colours::white.withAlpha (0.22f));
        g.strokePath (hex, juce::PathStrokeType (0.8f), juce::AffineTransform::translation (0.0f, 0.7f));
    }

    void lamp (Graphics& g, Point<float> c, float radius, Colour colour, float level)
    {
        level = juce::jlimit (0.0f, 1.0f, level);
        const auto r = Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c);

        if (level > 0.02f)
        {
            g.setGradientFill ({ colour.withAlpha (0.55f * level), c.x, c.y, colour.withAlpha (0.0f), c.x, c.y + radius * 3.2f, true });
            g.fillEllipse (r.expanded (radius * 2.2f));
        }
        g.setColour (Colours::black.withAlpha (0.85f));
        g.fillEllipse (r.expanded (1.6f));

        const auto core = colour.withMultipliedBrightness (0.22f).interpolatedWith (colour.brighter (0.35f), level);
        g.setGradientFill ({ core.brighter (0.35f * level + 0.1f), c.x - radius * 0.3f, c.y - radius * 0.4f, core.darker (0.55f), c.x + radius, c.y + radius, true });
        g.fillEllipse (r);
        g.setColour (Colours::white.withAlpha (0.18f + 0.45f * level));
        g.fillEllipse (Rectangle<float> (radius * 0.7f, radius * 0.42f).withCentre ({ c.x - radius * 0.25f, c.y - radius * 0.45f }));
    }

    const juce::Image& brushedGrain()
    {
        static const juce::Image image = []
        {
            juce::Image img (juce::Image::ARGB, canvasWidth, canvasHeight, true, juce::SoftwareImageType());
            juce::Image::BitmapData pixels (img, juce::Image::BitmapData::writeOnly);
            juce::Random random (20261226);

            for (int y = 0; y < canvasHeight; ++y)
            {
                // Long horizontal scratches: a slow random walk per line plus a constant offset per line.
                const float line = (random.nextFloat() - 0.5f) * 0.9f;
                float walk = 0.0f;
                for (int x = 0; x < canvasWidth; ++x)
                {
                    walk = walk * 0.985f + (random.nextFloat() - 0.5f) * 0.22f;
                    const float v = juce::jlimit (-1.0f, 1.0f, line + walk);
                    const auto shade = v > 0.0f ? Colours::white : Colours::black;
                    pixels.setPixelColour (x, y, shade.withAlpha (std::abs (v) * (v > 0.0f ? 0.075f : 0.17f)));
                }
            }
            return img;
        }();
        return image;
    }

    namespace
    {
        void group (Graphics& g, const juce::String& title, Rectangle<float> r)
        {
            const auto f = font (11.0f, true, 0.18f);
            const float w = juce::GlyphArrangement::getStringWidth (f, title) + 16.0f;
            const float y = r.getY() + 7.0f;
            engraved (g, title, { r.getCentreX() - w * 0.5f, r.getY(), w, 14.0f }, juce::Justification::centred, f, inkDim);

            for (const auto& side : { std::pair { r.getX(), r.getCentreX() - w * 0.5f }, std::pair { r.getCentreX() + w * 0.5f, r.getRight() } })
            {
                g.setColour (Colours::black.withAlpha (0.7f));
                g.drawLine (side.first, y, side.second, y, 1.0f);
                g.setColour (Colours::white.withAlpha (0.11f));
                g.drawLine (side.first, y + 1.0f, side.second, y + 1.0f, 1.0f);
            }
        }
    }

    void faceplate (Graphics& g)
    {
        const Rectangle<float> all (0.0f, 0.0f, (float) canvasWidth, (float) canvasHeight);

        // Rack ears.
        g.setGradientFill ({ Colour (0xff1d1f22), 0.0f, 0.0f, Colour (0xff0e0f11), 0.0f, all.getBottom(), false });
        g.fillRect (all);
        g.setOpacity (0.8f);
        g.drawImage (brushedGrain(), all);
        g.setOpacity (1.0f);

        for (const float x : { 17.0f, all.getRight() - 17.0f })
        {
            for (const float y : { 92.0f, all.getBottom() - 92.0f })
            {
                const auto slot = Rectangle<float> (15.0f, 30.0f).withCentre ({ x, y });
                g.setColour (Colours::white.withAlpha (0.14f));
                g.fillRoundedRectangle (slot.expanded (1.2f).translated (0.0f, 1.0f), 8.5f);
                g.setColour (Colour (0xff020202));
                g.fillRoundedRectangle (slot, 7.5f);
            }
        }

        // Main plate.
        const auto plate = all.reduced (34.0f, 7.0f);
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (plate.expanded (3.0f), 9.0f);
        juce::ColourGradient body (Colour (0xff3b3e43), 0.0f, plate.getY(), Colour (0xff1b1d20), 0.0f, plate.getBottom(), false);
        body.addColour (0.12, Colour (0xff303338));
        body.addColour (0.55, Colour (0xff25272b));
        g.setGradientFill (body);
        g.fillRoundedRectangle (plate, 7.0f);
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (plate, 7.0f);
            g.reduceClipRegion (clip);
            g.setOpacity (1.0f);
            g.drawImage (brushedGrain(), all);

            // Light falling on the brushed surface.
            g.setGradientFill ({ Colours::white.withAlpha (0.085f), plate.getX() + 330.0f, plate.getY() - 60.0f, Colours::transparentWhite, plate.getX() + 330.0f, plate.getY() + 520.0f, true });
            g.fillRect (plate);
        }
        g.setGradientFill ({ Colours::white.withAlpha (0.34f), 0.0f, plate.getY(), Colours::black.withAlpha (0.6f), 0.0f, plate.getBottom(), false });
        g.drawRoundedRectangle (plate.reduced (0.7f), 6.5f, 1.4f);

        for (const auto& s : { std::pair { Point<float> (49.0f, 23.0f), 0.3f }, std::pair { Point<float> (1151.0f, 23.0f), 0.9f },
                               std::pair { Point<float> (49.0f, 677.0f), 0.65f }, std::pair { Point<float> (1151.0f, 677.0f), 0.1f } })
            screw (g, s.first, 7.0f, s.second);

        // Header divider.
        g.setColour (Colours::black.withAlpha (0.6f));
        g.fillRect (56.0f, 81.0f, 1088.0f, 1.0f);
        g.setColour (Colours::white.withAlpha (0.10f));
        g.fillRect (56.0f, 82.0f, 1088.0f, 1.0f);

        // Knob bay: a slightly raised plate of its own.
        const Rectangle<float> bay (56.0f, 392.0f, 1088.0f, 192.0f);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (bay.expanded (2.0f).translated (0.0f, 1.5f), 8.0f);
        g.setGradientFill ({ Colour (0xff2e3135), 0.0f, bay.getY(), Colour (0xff202226), 0.0f, bay.getBottom(), false });
        g.fillRoundedRectangle (bay, 7.0f);
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (bay, 7.0f);
            g.reduceClipRegion (clip);
            g.setOpacity (0.8f);
            g.drawImage (brushedGrain(), all.translated (0.0f, 40.0f));
            g.setOpacity (1.0f);
        }
        g.setGradientFill ({ Colours::white.withAlpha (0.24f), 0.0f, bay.getY(), Colours::black.withAlpha (0.5f), 0.0f, bay.getBottom(), false });
        g.drawRoundedRectangle (bay.reduced (0.6f), 6.5f, 1.1f);

        for (const float x : { 328.0f, 600.0f, 872.0f })
        {
            g.setColour (Colours::black.withAlpha (0.45f));
            g.fillRect (x, 406.0f, 1.0f, 164.0f);
            g.setColour (Colours::white.withAlpha (0.07f));
            g.fillRect (x + 1.0f, 406.0f, 1.0f, 164.0f);
        }

        group (g, "RIDER MODE",    { 56.0f,  594.0f, 270.0f, 14.0f });
        group (g, "TAKE ANALYSIS", { 344.0f, 594.0f, 270.0f, 14.0f });
        group (g, "AUTOMATION",    { 632.0f, 594.0f, 270.0f, 14.0f });
        group (g, "COMPARE",       { 920.0f, 594.0f, 224.0f, 14.0f });
    }

    juce::String signedDb (float db, int decimals)
    {
        if (std::abs (db) < 0.5f * std::pow (10.0f, (float) -decimals))
            db = 0.0f;
        return (db > 0.0f ? "+" : "") + juce::String (db, decimals);
    }
}
