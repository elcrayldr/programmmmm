#include "Meters.h"

namespace cray
{
    using juce::Colour;
    namespace Colours = juce::Colours;
    using juce::Rectangle;

    //==============================================================================
    NeedleMeter::NeedleMeter()
    {
        setTitle ("Perceived level");
        setTooltip ("Perceived level of the voice, in dB. It follows how loud the voice sounds, not its peaks. The green mark is TARGET.");
    }

    float NeedleMeter::angleFor (float db) noexcept
    {
        return juce::jmap (juce::jlimit (lowDb - 1.5f, highDb + 1.5f, db), lowDb, highDb, -0.84f, 0.84f);
    }

    void NeedleMeter::update (float perceivedDb, float targetDb, float seconds)
    {
        // Second-order needle: a small mass on a damped spring, 90 % in about 0.2 s.
        const float before = needle, oldTarget = target;
        const int steps = juce::jlimit (1, 40, juce::roundToInt (seconds / 0.004f));
        const float dt = juce::jmin (0.16f, seconds) / (float) steps;
        for (int i = 0; i < steps; ++i)
        {
            const float pull = juce::jlimit (lowDb, highDb + 1.0f, perceivedDb) - needle;
            velocity += (pull * 330.0f - velocity * 30.0f) * dt;
            needle += velocity * dt;
        }
        target = targetDb;
        if (std::abs (needle - before) > 0.02f || std::abs (target - oldTarget) > 0.01f)
            repaint();
    }

    void NeedleMeter::paintDial (juce::Graphics& g) const
    {
        const auto area = getLocalBounds().toFloat().reduced (4.0f);
        theme::recess (g, area, 8.0f, Colour (0xff17120a));

        // Warm light behind the dial.
        g.setGradientFill ({ Colour (0xffc77a1a).withAlpha (0.42f), area.getCentreX(), area.getBottom() - 8.0f, Colour (0xffc77a1a).withAlpha (0.0f), area.getCentreX(), area.getY() - 40.0f, true });
        g.fillRoundedRectangle (area, 8.0f);

        const juce::Point<float> pivot (area.getCentreX(), area.getBottom() + 16.0f);
        const float radius = area.getHeight() - 26.0f;

        juce::Path arc;
        arc.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, angleFor (lowDb), angleFor (highDb), true);
        g.setColour (Colour (0xffffd9a0).withAlpha (0.85f));
        g.strokePath (arc, juce::PathStrokeType (1.4f));

        for (int db = (int) lowDb; db <= (int) highDb; ++db)
        {
            const bool major = db % 10 == 0, medium = db % 5 == 0;
            const float a = angleFor ((float) db);
            const juce::Point<float> d (std::sin (a), -std::cos (a));
            const float length = major ? 11.0f : medium ? 8.0f : 4.5f;
            g.setColour (Colour (0xffffd9a0).withAlpha (major ? 0.95f : medium ? 0.8f : 0.45f));
            g.drawLine ({ pivot + d * radius, pivot + d * (radius + length) }, major ? 1.8f : 1.0f);
            if (major)
            {
                g.setFont (theme::font (13.0f, true));
                theme::label (g, juce::String (db), Rectangle<float> (30.0f, 14.0f).withCentre (pivot + d * (radius - 12.0f)), juce::Justification::centred, false);
            }
        }

        g.setFont (theme::font (12.0f, true, 0.14f));
        g.setColour (Colour (0xffffd9a0).withAlpha (0.8f));
        theme::label (g, "PERCEIVED dB", Rectangle<float> (area.getX(), area.getBottom() - 46.0f, area.getWidth(), 14.0f), juce::Justification::centred, false);
    }

    void NeedleMeter::paint (juce::Graphics& g)
    {
        // The dial never changes: draw it once for the current zoom.
        const float scale = juce::jlimit (0.5f, 4.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
        if (! dial.isValid() || dialScale != scale)
        {
            dialScale = scale;
            dial = juce::Image (juce::Image::ARGB, juce::roundToInt ((float) getWidth() * scale), juce::roundToInt ((float) getHeight() * scale), true);
            juce::Graphics dg (dial);
            dg.addTransform (juce::AffineTransform::scale (scale));
            paintDial (dg);
        }
        g.drawImage (dial, getLocalBounds().toFloat());

        const auto area = getLocalBounds().toFloat().reduced (4.0f);
        const juce::Point<float> pivot (area.getCentreX(), area.getBottom() + 16.0f);
        const float radius = area.getHeight() - 26.0f;

        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (area, 8.0f);
        g.reduceClipRegion (clip);

        {
            const float a = angleFor (target);
            juce::Path mark;
            mark.addTriangle (pivot.x, pivot.y - radius - 1.0f, pivot.x - 6.0f, pivot.y - radius - 14.0f, pivot.x + 6.0f, pivot.y - radius - 14.0f);
            const auto turn = juce::AffineTransform::rotation (a, pivot.x, pivot.y);
            g.setColour (Colours::black.withAlpha (0.6f));
            g.strokePath (mark, juce::PathStrokeType (2.0f), turn);
            g.setColour (theme::boost);
            g.fillPath (mark, turn);
        }

        const float a = angleFor (needle);
        const juce::Point<float> d (std::sin (a), -std::cos (a));
        const auto tip = pivot + d * (radius + 6.0f);
        g.setColour (Colours::black.withAlpha (0.45f));
        g.drawLine ({ pivot.translated (4.0f, 3.0f), tip.translated (4.0f, 3.0f) }, 2.4f);
        g.setColour (Colour (0xfff4ead6));
        g.drawLine ({ pivot, tip }, 1.8f);

        g.setGradientFill ({ Colour (0xff3a3d42), pivot.x, pivot.y - 34.0f, Colour (0xff0c0d0e), pivot.x, pivot.y, false });
        g.fillEllipse (Rectangle<float> (68.0f, 60.0f).withCentre (pivot));
        theme::glassShine (g, area, 8.0f);
    }

    //==============================================================================
    LedColumn::LedColumn (const juce::String& n, Style s, const juce::String& help) : name (n), style (s)
    {
        setTitle (n);
        setTooltip (help);
        if (style != Style::level)
            value = 0.0f;
    }

    void LedColumn::update (float v, float m, float p)
    {
        const auto text = v <= -99.0f ? juce::String ("--") : style == Style::level ? juce::String (v, 1) : theme::signedDb (v);
        const int key = juce::roundToInt (v * 4.0f) * 1000003 + juce::roundToInt (m * 4.0f) * 1009 + juce::roundToInt (p * 2.0f);
        value = v;
        marker = m;
        peak = p;
        if (key != shownKey || text != shownText)
        {
            shownKey = key;
            shownText = text;
            repaint();
        }
    }

    Rectangle<float> LedColumn::ledArea (int index) const
    {
        const auto well = getLocalBounds().toFloat().withTrimmedTop (20.0f).withTrimmedBottom (28.0f).reduced (2.0f);
        const auto inner = Rectangle<float> (well.getX() + 7.0f, well.getY() + 5.0f, 17.0f, well.getHeight() - 10.0f);
        const float pitch = inner.getHeight() / (float) numLeds;
        return { inner.getX(), inner.getBottom() - pitch * (float) (index + 1) + 1.0f, inner.getWidth(), pitch - 2.0f };
    }

    void LedColumn::paint (juce::Graphics& g)
    {
        const auto area = getLocalBounds().toFloat();
        theme::engraved (g, name, area.withHeight (16.0f), juce::Justification::centred, theme::font (10.5f, true));
        const auto well = area.withTrimmedTop (20.0f).withTrimmedBottom (28.0f).reduced (2.0f);
        theme::recess (g, well, 4.0f);

        const auto dbOfLed = [this] (int i) -> float
        {
            switch (style)
            {
                case Style::level: return juce::jmap ((float) i, 0.0f, (float) (numLeds - 1), -48.0f, 0.0f);    // 2 dB each
                case Style::gain:  return (float) (i - numLeds / 2);                                           // 1 dB each, 0 in the middle
                case Style::cut:
                default:           return (float) (i - (numLeds - 1)) * 0.5f;                                  // 0.5 dB each, 0 on top
            }
        };

        for (int i = 0; i < numLeds; ++i)
        {
            const float db = dbOfLed (i);
            bool on = false;
            Colour c = theme::amber;
            if (style == Style::level)
            {
                on = value >= db - 1.0f;
                c = db > -4.0f ? theme::cut : db > -13.0f ? theme::amber : Colour (0xffb5e05a);
                if (peak > -99.0f && std::abs (peak - db) <= 1.0f)
                    on = true;
            }
            else if (style == Style::gain)
            {
                on = i == numLeds / 2 || (db > 0.0f && value >= db - 0.5f) || (db < 0.0f && value <= db + 0.5f);
                c = i == numLeds / 2 ? theme::ink : db > 0.0f ? theme::boost : theme::cut;
            }
            else
            {
                on = i == numLeds - 1 ? value < -0.05f : value <= db + 0.25f;
                c = theme::cut;
            }

            const auto r = ledArea (i);
            if (on)
            {
                g.setColour (c.withAlpha (0.22f));
                g.fillRoundedRectangle (r.expanded (2.5f, 1.0f), 2.0f);
                g.setGradientFill ({ c.brighter (0.45f), r.getX(), r.getY(), c, r.getX(), r.getBottom(), false });
            }
            else
            {
                g.setColour (c.withMultipliedBrightness (0.17f).withMultipliedSaturation (0.7f));
            }
            g.fillRoundedRectangle (r, 1.2f);

            if (i % 6 == 0)
            {
                g.setColour (theme::inkDim);
                g.setFont (theme::font (10.0f));
                const auto label = juce::String (style == Style::gain && db > 0.0f ? "+" : "") + juce::String (juce::roundToInt (db));
                theme::label (g, label, Rectangle<float> (r.getRight() + 2.0f, r.getCentreY() - 6.0f, well.getRight() - r.getRight() - 3.0f, 12.0f), juce::Justification::centred, false);
            }
        }

        if (style == Style::level && marker > -48.5f)
        {
            const float y = juce::jmap (juce::jlimit (-48.0f, 0.0f, marker), -48.0f, 0.0f, ledArea (0).getCentreY(), ledArea (numLeds - 1).getCentreY());
            const float x = ledArea (0).getX() - 1.0f;
            juce::Path p;
            p.addTriangle (x, y, x - 6.0f, y - 5.0f, x - 6.0f, y + 5.0f);
            g.setColour (theme::boost);
            g.fillPath (p);
        }

        const auto window = Rectangle<float> (area.getX() + 2.0f, area.getBottom() - 24.0f, area.getWidth() - 4.0f, 20.0f);
        theme::recess (g, window, 3.5f, Colour (0xff130f07));
        g.setFont (theme::font (13.0f, true));
        g.setColour (theme::amber);
        theme::label (g, shownText, window, juce::Justification::centred, false);
    }

    //==============================================================================
    ActivityLamps::ActivityLamps()
    {
        setTitle ("Detector");
        setTooltip ("What the detector hears. Only VOICE moves the gain; sibilance, plosives, breaths and silence hold it.");
    }

    void ActivityLamps::update (SoundClass s, bool running)
    {
        const int index = ! running ? -1
                        : s == SoundClass::voiced || s == SoundClass::other ? 0
                        : s == SoundClass::sibilance ? 1
                        : s == SoundClass::plosive ? 2
                        : s == SoundClass::breath ? 3 : 4;
        bool changed = false;
        for (int i = 0; i < 5; ++i)
        {
            const float goal = i == index ? 1.0f : 0.0f;
            const float next = goal > light[i] ? goal : (light[i] < 0.03f ? 0.0f : light[i] * 0.72f);     // short glow so brief sounds can be seen
            changed = changed || next != light[i];
            light[i] = next;
        }
        if (changed)
            repaint();
    }

    void ActivityLamps::paint (juce::Graphics& g)
    {
        static const char* const names[] { "VOICE", "SIBILANT", "PLOSIVE", "BREATH", "SILENCE" };
        static const Colour colours[] { theme::boost, theme::amber, theme::cut, Colour (0xff6fb7ff), Colour (0xffd8d3c6) };
        const float w = (float) getWidth() / 5.0f;
        for (int i = 0; i < 5; ++i)
        {
            const Rectangle<float> cell (w * (float) i, 0.0f, w, (float) getHeight());
            theme::lamp (g, { cell.getCentreX(), 12.0f }, 5.0f, colours[i], light[i]);
            theme::engraved (g, names[i], cell.withTrimmedTop (23.0f).withHeight (13.0f), juce::Justification::centred, theme::font (10.0f, true), theme::inkDim);
        }
    }
}
