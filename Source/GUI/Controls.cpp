#include "Controls.h"

namespace cray
{
    using juce::Colour;
    namespace Colours = juce::Colours;
    using juce::Rectangle;

    //==============================================================================
    RiderLookAndFeel::RiderLookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, Colour (0xff16181a));
        setColour (juce::PopupMenu::textColourId, theme::ink);
        setColour (juce::PopupMenu::headerTextColourId, theme::amber);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::amber.withAlpha (0.85f));
        setColour (juce::PopupMenu::highlightedTextColourId, Colours::black);
        setColour (juce::Slider::textBoxTextColourId, theme::amber);
        setColour (juce::Slider::textBoxBackgroundColourId, Colours::transparentBlack);
        setColour (juce::Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, theme::amber.withAlpha (0.35f));
        setColour (juce::Label::textWhenEditingColourId, theme::amber);
        setColour (juce::Label::backgroundWhenEditingColourId, Colour (0xff1c1608));
        setColour (juce::Label::outlineWhenEditingColourId, theme::amber.withAlpha (0.6f));
        setColour (juce::TextEditor::textColourId, theme::amber);
        setColour (juce::TextEditor::backgroundColourId, Colour (0xff1c1608));
        setColour (juce::TextEditor::outlineColourId, theme::amber.withAlpha (0.5f));
        setColour (juce::TextEditor::focusedOutlineColourId, theme::amber);
        setColour (juce::TextEditor::highlightColourId, theme::amber.withAlpha (0.35f));
        setColour (juce::TextEditor::highlightedTextColourId, theme::ink);
        setColour (juce::CaretComponent::caretColourId, theme::amber);
    }

    void RiderLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& slider)
    {
        const auto area = Rectangle<int> (x, y, w, h).toFloat();
        const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - RiderKnob::margin;
        const auto c = area.getCentre();
        const float angle = a0 + pos * (a1 - a0);
        const auto disc = [c] (float r) { return Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c); };

        // Shadow on the plate.
        g.setGradientFill ({ Colours::black.withAlpha (0.75f), c.x, c.y + radius * 0.22f, Colours::transparentBlack, c.x, c.y + radius * 1.42f, true });
        g.fillEllipse (disc (radius * 1.22f).translated (0.0f, radius * 0.18f));

        // Skirt with grip.
        g.setGradientFill ({ Colour (0xff4a4d52), c.x, c.y - radius, Colour (0xff08090a), c.x, c.y + radius, false });
        g.fillEllipse (disc (radius));
        constexpr int ribs = 48;
        for (int i = 0; i < ribs; ++i)
        {
            const float a = angle + juce::MathConstants<float>::twoPi * (float) i / (float) ribs;
            const float light = 0.5f - 0.5f * std::cos (a);                                  // the lamp is above the unit
            const juce::Point<float> d (std::sin (a), -std::cos (a));
            g.setColour (Colours::black.withAlpha (0.55f));
            g.drawLine ({ c + d * (radius * 0.86f), c + d * (radius * 0.99f) }, 1.7f);
            g.setColour (Colours::white.withAlpha (0.04f + 0.13f * (1.0f - light)));
            const juce::Point<float> e (std::sin (a + 0.045f), -std::cos (a + 0.045f));
            g.drawLine ({ c + e * (radius * 0.86f), c + e * (radius * 0.985f) }, 1.0f);
        }

        // Turned metal cap.
        const float cap = radius * 0.80f;
        g.setColour (Colour (0xff050506));
        g.fillEllipse (disc (cap + 1.6f));
        g.setGradientFill ({ Colour (0xff6b6f75), c.x - cap * 0.6f, c.y - cap * 0.8f, Colour (0xff1c1e21), c.x + cap * 0.6f, c.y + cap * 0.9f, false });
        g.fillEllipse (disc (cap));

        const float face = cap * 0.90f;
        g.setGradientFill ({ Colour (0xff24262a), c.x, c.y - face, Colour (0xff3c3f44), c.x, c.y + face, false });
        g.fillEllipse (disc (face));
        {
            // Anisotropic light of a lathe-turned surface: two opposite bright fans.
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addEllipse (disc (face));
            g.reduceClipRegion (clip);
            for (const float centre : { -0.62f, juce::MathConstants<float>::pi - 0.62f })
            {
                for (int i = 6; i > 0; --i)
                {
                    juce::Path fan;
                    fan.addPieSegment (disc (face), centre - 0.085f * (float) i, centre + 0.085f * (float) i, 0.0f);
                    g.setColour (Colours::white.withAlpha (0.026f));
                    g.fillPath (fan);
                }
            }
            for (float r = face * 0.18f; r < face; r += 2.6f)
            {
                g.setColour (Colours::black.withAlpha (0.10f));
                g.drawEllipse (disc (r), 0.8f);
            }
        }
        g.setColour (Colours::white.withAlpha (0.10f));
        g.drawEllipse (disc (face), 0.9f);

        // Pointer.
        const auto turn = juce::AffineTransform::rotation (angle, c.x, c.y);
        juce::Path pointer;
        pointer.addRoundedRectangle (c.x - 2.2f, c.y - radius * 0.97f, 4.4f, radius * 0.50f, 1.6f);
        g.setColour (Colours::black.withAlpha (0.7f));
        g.fillPath (pointer, turn.translated (0.0f, 1.3f));
        const bool hot = slider.isMouseOverOrDragging();
        g.setColour (hot ? theme::amber.brighter (0.4f) : theme::ink);
        g.fillPath (pointer, turn);
    }

    juce::Label* RiderLookAndFeel::createSliderTextBox (juce::Slider& s)
    {
        auto* label = LookAndFeel_V4::createSliderTextBox (s);
        label->setFont (theme::font (16.0f, true));
        label->setJustificationType (juce::Justification::centred);
        label->setColour (juce::Label::textColourId, theme::amber);
        label->setColour (juce::Label::outlineColourId, Colours::transparentBlack);
        label->setBorderSize ({ 0, 2, 0, 2 });
        return label;
    }

    juce::Slider::SliderLayout RiderLookAndFeel::getSliderLayout (juce::Slider& s)
    {
        auto area = s.getLocalBounds();
        juce::Slider::SliderLayout layout;
        layout.textBoxBounds = area.removeFromBottom (22).withSizeKeepingCentre (76, 22);
        layout.sliderBounds = area.withTrimmedBottom (8);
        return layout;
    }

    void RiderLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
    {
        g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
        g.setColour (theme::amber.withAlpha (0.35f));
        g.drawRect (0, 0, w, h, 1);
    }

    static juce::TextLayout layoutTooltip (const juce::String& text)
    {
        juce::AttributedString s;
        s.setJustification (juce::Justification::centredLeft);
        s.append (text, theme::font (15.0f), theme::ink);
        juce::TextLayout layout;
        layout.createLayoutWithBalancedLineLengths (s, 330.0f);
        return layout;
    }

    Rectangle<int> RiderLookAndFeel::getTooltipBounds (const juce::String& text, juce::Point<int> pos, Rectangle<int> parent)
    {
        const auto layout = layoutTooltip (text);
        const int w = (int) std::ceil (layout.getWidth()) + 20, h = (int) std::ceil (layout.getHeight()) + 14;
        return Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 18,
                               pos.y > parent.getCentreY() ? pos.y - (h + 8) : pos.y + 14, w, h).constrainedWithin (parent);
    }

    void RiderLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
    {
        g.fillAll (Colour (0xff121416));
        g.setColour (theme::amber.withAlpha (0.45f));
        g.drawRect (0, 0, w, h, 1);
        layoutTooltip (text).draw (g, Rectangle<int> (w, h).reduced (10, 7).toFloat());
    }

    //==============================================================================
    RiderKnob::RiderKnob (juce::AudioProcessorValueTreeState& state, const char* id, const juce::String& n,
                          juce::StringArray scaleMarks, const juce::String& help)
        : name (n), marks (std::move (scaleMarks))
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setRotaryParameters (startAngle, endAngle, true);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 22);
        slider.setMouseDragSensitivity (220);
        slider.setVelocityModeParameters (1.0, 1, 0.09, true, juce::ModifierKeys::shiftModifier);
        slider.setTitle (name);
        slider.setTooltip (help + "\nDouble-click: default value. Shift: fine movement.");
        addAndMakeVisible (slider);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, slider);
        slider.setTextValueSuffix (" " + state.getParameter (id)->getLabel());
        slider.updateText();
    }

    void RiderKnob::resized()   { slider.setBounds (getLocalBounds().withTrimmedTop (28).withTrimmedBottom (6)); }

    void RiderKnob::paint (juce::Graphics& g)
    {
        const auto area = getLocalBounds().toFloat();
        theme::engraved (g, name, area.withHeight (22.0f), juce::Justification::centred, theme::font (14.5f, true, 0.09f));

        const auto s = slider.getBounds().toFloat();
        const auto knob = s.withTrimmedBottom (30.0f);
        const auto c = knob.getCentre();
        const float radius = juce::jmin (knob.getWidth(), knob.getHeight()) * 0.5f - margin;

        const int steps = juce::jmax (1, marks.size() - 1), fine = steps * 5;
        for (int i = 0; i <= fine; ++i)
        {
            const float a = startAngle + (endAngle - startAngle) * (float) i / (float) fine;
            const juce::Point<float> d (std::sin (a), -std::cos (a));
            const bool major = i % 5 == 0;
            const float in = radius + 5.0f, out = radius + (major ? 11.5f : 8.5f);
            g.setColour (Colours::black.withAlpha (0.6f));
            g.drawLine ({ c + d * in + juce::Point<float> (0.0f, -1.0f), c + d * out + juce::Point<float> (0.0f, -1.0f) }, major ? 1.6f : 1.0f);
            g.setColour (major ? theme::ink : theme::inkDim.withAlpha (0.75f));
            g.drawLine ({ c + d * in, c + d * out }, major ? 1.6f : 1.0f);

            if (major && marks[i / 5].isNotEmpty())
            {
                const auto at = c + d * (radius + 19.0f);
                g.setFont (theme::font (11.0f));
                g.setColour (theme::inkDim);
                theme::label (g, marks[i / 5], Rectangle<float> (34.0f, 12.0f).withCentre (at), juce::Justification::centred, false);
            }
        }

        const auto window = Rectangle<float> (80.0f, 24.0f).withCentre ({ s.getCentreX(), s.getBottom() - 11.0f });
        theme::recess (g, window, 4.0f, Colour (0xff130f07));
    }

    //==============================================================================
    LitButton::LitButton (const juce::String& text, Colour c, const juce::String& help)
        : juce::Button (text), caption (text), colour (c)
    {
        setTooltip (help);
        setTitle (text);
        setWantsKeyboardFocus (false);
    }

    void LitButton::setLight (Light l)
    {
        if (l != light || l == Light::blink)
        {
            light = l;
            repaint();
        }
    }

    void LitButton::setCaption (const juce::String& s)
    {
        if (s != caption)
        {
            caption = s;
            setTitle (s);
            repaint();
        }
    }

    void LitButton::paintButton (juce::Graphics& g, bool over, bool down)
    {
        const auto area = getLocalBounds().toFloat().reduced (2.0f);
        const float corner = 5.0f;
        const float on = light == Light::on ? 1.0f
                       : light == Light::blink ? (juce::Time::getMillisecondCounter() / 350 % 2 == 0 ? 1.0f : 0.15f) : 0.0f;

        // Bezel cut in the plate, then the key itself.
        g.setGradientFill ({ Colours::black.withAlpha (0.9f), 0.0f, area.getY(), Colours::white.withAlpha (0.16f), 0.0f, area.getBottom(), false });
        g.fillRoundedRectangle (area.expanded (1.6f), corner + 1.6f);
        g.setColour (Colour (0xff050606));
        g.fillRoundedRectangle (area, corner);

        const auto key = area.reduced (1.8f).translated (0.0f, down ? 1.0f : 0.0f);
        const float lift = (over ? 0.05f : 0.0f) - (down ? 0.10f : 0.0f);
        const auto top = Colour (0xff474b51).withMultipliedBrightness (1.0f + lift), bottom = Colour (0xff24262a).withMultipliedBrightness (1.0f + lift);
        g.setGradientFill ({ down ? bottom : top, 0.0f, key.getY(), down ? top.darker (0.3f) : bottom, 0.0f, key.getBottom(), false });
        g.fillRoundedRectangle (key, corner - 1.0f);
        g.setColour (Colours::white.withAlpha (down ? 0.05f : 0.20f));
        g.drawLine (key.getX() + 4.0f, key.getY() + 0.8f, key.getRight() - 4.0f, key.getY() + 0.8f, 1.0f);

        if (on > 0.0f)
        {
            g.setGradientFill ({ colour.withAlpha (0.30f * on), key.getCentreX(), key.getY() + 8.0f, colour.withAlpha (0.0f), key.getCentreX(), key.getY() + 8.0f + key.getWidth() * 0.55f, true });
            g.fillRoundedRectangle (key, corner - 1.0f);
        }

        // Light bar.
        const bool tall = key.getHeight() > 36.0f;
        const auto bar = Rectangle<float> (key.getWidth() * 0.46f, tall ? 5.0f : 3.5f).withCentre ({ key.getCentreX(), key.getY() + (tall ? 10.0f : 6.5f) });
        g.setColour (Colours::black.withAlpha (0.8f));
        g.fillRoundedRectangle (bar.expanded (1.4f), 3.0f);
        if (on > 0.0f)
        {
            g.setColour (colour.withAlpha (0.35f * on));
            g.fillRoundedRectangle (bar.expanded (4.0f, 3.0f), 5.0f);
        }
        g.setColour (colour.withMultipliedBrightness (0.24f).interpolatedWith (colour.brighter (0.35f), on));
        g.fillRoundedRectangle (bar, 2.2f);

        const auto window = key.withTrimmedTop (tall ? 15.0f : 9.0f).withTrimmedBottom (tall ? 2.0f : 1.0f);
        g.setFont (theme::font (tall ? 14.5f : 13.0f, true, 0.05f));
        g.setColour (Colours::black.withAlpha (0.6f));
        theme::label (g, caption, window.translated (0.0f, -1.0f), juce::Justification::centred, false);
        g.setColour (isEnabled() ? theme::ink.interpolatedWith (Colours::white, on * 0.6f) : theme::inkDim.withAlpha (0.5f));
        theme::label (g, caption, window, juce::Justification::centred, false);
    }

    //==============================================================================
    PresetDisplay::PresetDisplay (PresetManager& p) : presets (p)
    {
        setTitle ("Preset");
        setTooltip ("Presets. Arrows: previous and next. Click the name: list, save and delete. TARGET is never changed by a preset.");
        nameEditor.setFont (theme::font (17.0f, true));
        nameEditor.setJustification (juce::Justification::centredLeft);
        nameEditor.setInputRestrictions (32);
        nameEditor.setTextToShowWhenEmpty ("Name, then Enter", theme::inkDim);
        nameEditor.onReturnKey = [this] { finishNaming (true); };
        nameEditor.onEscapeKey = [this] { finishNaming (false); };
        nameEditor.onFocusLost = [this] { finishNaming (false); };
        addChildComponent (nameEditor);
        refresh();
    }

    void PresetDisplay::resized()   { nameEditor.setBounds (getLocalBounds().reduced (36, 5)); }

    void PresetDisplay::refresh()
    {
        const auto name = presets.getCurrentName();
        const bool changed = presets.isModified();
        if (name != shown || changed != modified)
        {
            shown = name;
            modified = changed;
            repaint();
        }
    }

    void PresetDisplay::paint (juce::Graphics& g)
    {
        const auto area = getLocalBounds().toFloat().reduced (3.0f);
        theme::recess (g, area, 5.0f, Colour (0xff130f07));

        const auto arrow = [&g] (float cx, float cy, float dir)
        {
            juce::Path p;
            p.addTriangle (cx + 5.0f * dir, cy, cx - 4.0f * dir, cy - 6.0f, cx - 4.0f * dir, cy + 6.0f);
            g.setColour (theme::amber.withAlpha (0.9f));
            g.fillPath (p);
        };
        arrow (area.getX() + 16.0f, area.getCentreY(), -1.0f);
        arrow (area.getRight() - 16.0f, area.getCentreY(), 1.0f);

        if (! nameEditor.isVisible())
        {
            g.setFont (theme::font (17.0f, true));
            g.setColour (failed ? theme::cut : theme::amber);
            theme::label (g, failed ? juce::String ("NAME NOT VALID") : shown + (modified ? " *" : ""), area.reduced (32.0f, 0.0f), juce::Justification::centred, true);
        }
        theme::glassShine (g, area, 5.0f);
    }

    void PresetDisplay::mouseDown (const juce::MouseEvent& e)
    {
        failed = false;
        if (e.x < 34)                        presets.step (-1);
        else if (e.x > getWidth() - 34)      presets.step (1);
        else                                 showMenu();
        refresh();
        repaint();
    }

    void PresetDisplay::showMenu()
    {
        const auto factory = PresetManager::getFactoryNames();
        const auto user = presets.getUserNames();
        const auto current = presets.getCurrentName();

        juce::PopupMenu menu;
        menu.addSectionHeader ("CRAY LDR");
        for (int i = 0; i < factory.size(); ++i)
            menu.addItem (100 + i, factory[i], true, factory[i] == current);
        if (! user.isEmpty())
        {
            menu.addSectionHeader ("USER");
            for (int i = 0; i < user.size(); ++i)
                menu.addItem (1000 + i, user[i], true, user[i] == current);
        }
        menu.addSeparator();
        menu.addItem (1, "Save as...");
        menu.addItem (2, "Delete \"" + current + "\"", ! PresetManager::isFactory (current) && user.contains (current));

        juce::Component::SafePointer<PresetDisplay> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                            [safe, factory, user, current] (int result)
        {
            if (safe == nullptr || result == 0)
                return;
            if (result == 1)            safe->startNaming();
            else if (result == 2)     { if (safe->presets.removeUser (current)) safe->presets.load (factory[0]); }
            else if (result >= 1000)    safe->presets.load (user[result - 1000]);
            else if (result >= 100)     safe->presets.load (factory[result - 100]);
            safe->refresh();
        });
    }

    void PresetDisplay::startNaming()
    {
        nameEditor.setText (PresetManager::isFactory (shown) ? juce::String() : shown, false);
        nameEditor.setVisible (true);
        nameEditor.grabKeyboardFocus();
        repaint();
    }

    void PresetDisplay::finishNaming (bool save)
    {
        if (! nameEditor.isVisible())
            return;
        const auto text = nameEditor.getText();
        nameEditor.setVisible (false);
        failed = save && ! presets.saveUser (text);
        refresh();
        repaint();
    }

    //==============================================================================
    PhotoCell::PhotoCell()
    {
        setTitle ("Rider activity");
        setTooltip ("CRAY LDR photocell. It lights up while audio is being processed and glows with the amount of gain the rider is applying.");
    }

    void PhotoCell::update (float newLevel, const juce::String& newCaption)
    {
        const float eased = level + (newLevel - level) * 0.35f;
        if (std::abs (eased - level) > 0.004f || newCaption != caption)
        {
            level = eased;
            caption = newCaption;
            repaint();
        }
    }

    void PhotoCell::paint (juce::Graphics& g)
    {
        const auto area = getLocalBounds().toFloat();
        const float r = 17.0f;
        const juce::Point<float> c (area.getX() + 28.0f, area.getCentreY());
        const auto disc = [c] (float radius) { return Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c); };

        if (level > 0.02f)
        {
            g.setGradientFill ({ theme::amber.withAlpha (0.45f * level), c.x, c.y, theme::amber.withAlpha (0.0f), c.x, c.y + 28.0f, true });
            g.fillEllipse (disc (28.0f));
        }
        g.setGradientFill ({ Colour (0xff8d9095), c.x, c.y - r, Colour (0xff2a2c2f), c.x, c.y + r, false });
        g.fillEllipse (disc (r + 2.5f));
        g.setColour (Colour (0xff070605));
        g.fillEllipse (disc (r));
        g.setGradientFill ({ Colour (0xff2a1c08).interpolatedWith (theme::amber, 0.55f * level), c.x, c.y - 4.0f, Colour (0xff120c04).interpolatedWith (theme::amber.darker (0.9f), level), c.x, c.y + r, true });
        g.fillEllipse (disc (r - 1.5f));

        // Serpentine track of a photoresistor.
        juce::Path track;
        const float left = c.x - 10.0f, right = c.x + 10.0f;
        track.startNewSubPath (left + 3.5f, c.y - 9.0f);
        for (int i = 0; i < 4; ++i)
        {
            const float y = c.y - 9.0f + 6.0f * (float) i;
            const bool forward = i % 2 == 0;
            const float inset = i == 0 || i == 3 ? 3.5f : 0.0f;
            track.lineTo (forward ? right - inset : left + inset, y);
            if (i < 3)
                track.lineTo (forward ? right - (i + 1 == 3 ? 3.5f : 0.0f) : left + (i + 1 == 3 ? 3.5f : 0.0f), y + 6.0f);
        }
        const juce::PathStrokeType stroke (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        if (level > 0.02f)
        {
            g.setColour (theme::amber.withAlpha (0.35f * level));
            g.strokePath (track, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (Colour (0xff6d4716).interpolatedWith (Colour (0xfffff0c8), level));
        g.strokePath (track, stroke);
        g.setColour (Colours::white.withAlpha (0.14f));
        g.fillEllipse (Rectangle<float> (18.0f, 8.0f).withCentre ({ c.x - 2.0f, c.y - 10.0f }));

        theme::engraved (g, caption, area.withTrimmedLeft (56.0f), juce::Justification::centredLeft, theme::font (12.5f, true, 0.10f),
                         level > 0.05f ? theme::amber : theme::inkDim);
    }
}
