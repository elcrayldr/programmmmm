#pragma once

#include "Theme.h"
#include "../DSP/Common.h"

namespace cray
{
    /** Analogue needle for the perceived level, with the target marked on the scale. */
    class NeedleMeter : public juce::Component,
                        public juce::SettableTooltipClient
    {
    public:
        NeedleMeter();
        void paint (juce::Graphics&) override;
        void update (float perceivedDb, float targetDb, float seconds);

    private:
        static constexpr float lowDb = -45.0f, highDb = -5.0f;
        static float angleFor (float db) noexcept;
        void paintDial (juce::Graphics&) const;

        float needle = lowDb, velocity = 0.0f, target = -20.0f;
        juce::Image dial;
        float dialScale = 0.0f;
    };

    /** Column of LEDs. "level" counts from the bottom; "gain" counts from 0 dB in the middle; "cut" hangs from the top. */
    class LedColumn : public juce::Component,
                      public juce::SettableTooltipClient
    {
    public:
        enum class Style { level, gain, cut };
        LedColumn (const juce::String& name, Style, const juce::String& help);
        void paint (juce::Graphics&) override;
        void update (float value, float marker = -1000.0f, float peak = -1000.0f);

    private:
        static constexpr int numLeds = 25;
        juce::Rectangle<float> ledArea (int index) const;       // 0 is the lowest LED
        juce::String name;
        Style style;
        float value = -100.0f, marker = -1000.0f, peak = -1000.0f;
        juce::String shownText;
        int shownKey = -1;
    };

    /** What the detector is hearing: voice, sibilance, plosive, breath or silence. */
    class ActivityLamps : public juce::Component,
                          public juce::SettableTooltipClient
    {
    public:
        ActivityLamps();
        void paint (juce::Graphics&) override;
        void update (SoundClass, bool running);

    private:
        float light[5] {};
    };
}
