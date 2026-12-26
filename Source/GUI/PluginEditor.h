#pragma once

#include "Controls.h"
#include "GainGraph.h"
#include "Meters.h"

namespace cray
{
    /** The front panel on its fixed canvas. */
    class FrontPanel : public juce::Component,
                       private juce::Timer
    {
    public:
        explicit FrontPanel (VocalRiderProcessor&);
        ~FrontPanel() override;
        void paint (juce::Graphics&) override;

        /** Reads the meters and the state of every button. Public for the screenshot tool. */
        void refresh();

    private:
        void timerCallback() override   { refresh(); }
        void place();

        VocalRiderProcessor& processor;
        HostClock clock;
        juce::uint32 lastRefresh = 0;
        juce::Image plate;
        float plateScale = 0.0f;

        PresetDisplay preset;
        PhotoCell cell;
        NeedleMeter needle;
        ActivityLamps lamps;
        GainGraph graph;
        LedColumn input, perceived, gain, reduction;
        LitButton match, reset, bypassTop, perceptual, ultra, analyze, resetAnalysis, live, write, read, compare, bypass;
        juce::OwnedArray<RiderKnob> knobs;
    };

    class VocalRiderEditor : public juce::AudioProcessorEditor
    {
    public:
        explicit VocalRiderEditor (VocalRiderProcessor&);
        ~VocalRiderEditor() override;
        void paint (juce::Graphics& g) override   { g.fillAll (juce::Colour (0xff0e0f11)); }
        void resized() override;

        FrontPanel& getPanel() noexcept           { return panel; }

    private:
        VocalRiderProcessor& rider;
        RiderLookAndFeel look;
        FrontPanel panel;
        juce::TooltipWindow tooltips { this, 700 };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalRiderEditor)
    };
}
