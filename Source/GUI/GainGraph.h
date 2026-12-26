#pragma once

#include "Theme.h"
#include "../Plugin/PluginProcessor.h"

namespace cray
{
    /** Evolution of the gain. Playing: the last seconds, plus what the analysed curve will do next.
        Stopped with an analysed take: the whole curve. Every line comes from the audio thread or from the curve. */
    class GainGraph : public juce::Component,
                      public juce::SettableTooltipClient
    {
    public:
        explicit GainGraph (VocalRiderProcessor&);
        void paint (juce::Graphics&) override;
        void update (bool playing);

        static constexpr float rangeDb = 13.5f;

    private:
        juce::Rectangle<float> plot() const;
        float yFor (float db) const;
        void paintGrid (juce::Graphics&) const;
        void paintLive (juce::Graphics&);
        void paintOverview (juce::Graphics&);
        void paintCurve (juce::Graphics&, const juce::Path& line, float x0, float x1, float strength) const;
        juce::String statusText (juce::Colour&) const;
        bool isReading() const;

        VocalRiderProcessor& processor;
        bool playing = false;
        std::uint32_t lastPoint = 0;
    };
}
