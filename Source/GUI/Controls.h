#pragma once

#include "Theme.h"
#include "../Plugin/PluginProcessor.h"

namespace cray
{
    class RiderLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        RiderLookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
        juce::Label* createSliderTextBox (juce::Slider&) override;
        juce::Slider::SliderLayout getSliderLayout (juce::Slider&) override;
        juce::Font getPopupMenuFont() override                     { return theme::font (17.0f); }
        void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
        juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
        void drawTooltip (juce::Graphics&, const juce::String&, int w, int h) override;
    };

    /** Name, engraved scale, metal knob and value window of one parameter. */
    class RiderKnob : public juce::Component
    {
    public:
        RiderKnob (juce::AudioProcessorValueTreeState&, const char* id, const juce::String& name,
                   juce::StringArray scaleMarks, const juce::String& help);
        void paint (juce::Graphics&) override;
        void resized() override;

        static constexpr float margin     = 16.0f;      // room for the engraved scale
        static constexpr float startAngle = juce::MathConstants<float>::pi * 1.25f;
        static constexpr float endAngle   = juce::MathConstants<float>::pi * 2.75f;

    private:
        juce::String name;
        juce::StringArray marks;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    /** Illuminated push button. The lamp shows a real state, never just the click. */
    class LitButton : public juce::Button
    {
    public:
        enum class Light { off, on, blink };

        LitButton (const juce::String& text, juce::Colour, const juce::String& help);
        void setLight (Light);
        void setCaption (const juce::String&);

    private:
        void paintButton (juce::Graphics&, bool over, bool down) override;
        juce::String caption;
        juce::Colour colour;
        Light light = Light::off;
    };

    /** Preset window: previous, next, menu and saving with the name typed in place. */
    class PresetDisplay : public juce::Component,
                          public juce::SettableTooltipClient
    {
    public:
        explicit PresetDisplay (PresetManager&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void refresh();

    private:
        void showMenu();
        void startNaming();
        void finishNaming (bool save);

        PresetManager& presets;
        juce::TextEditor nameEditor;
        juce::String shown;
        bool modified = false, failed = false;
    };

    /** The CRAY LDR photocell: a light-dependent resistor that glows with the work of the rider. */
    class PhotoCell : public juce::Component,
                      public juce::SettableTooltipClient
    {
    public:
        PhotoCell();
        void paint (juce::Graphics&) override;
        void update (float newLevel, const juce::String& newCaption);

    private:
        float level = 0.0f;
        juce::String caption { "IDLE" };
    };
}
