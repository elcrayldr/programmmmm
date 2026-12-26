#pragma once

#include "Parameters.h"
#include "AutomationManager.h"
#include "PresetManager.h"
#include "../DSP/RiderEngine.h"

namespace cray
{
    class VocalRiderProcessor : public juce::AudioProcessor,
                                private juce::AudioProcessorValueTreeState::Listener,
                                private juce::AsyncUpdater,
                                private juce::Timer
    {
    public:
        VocalRiderProcessor();
        ~VocalRiderProcessor() override;

        //==============================================================================
        void prepareToPlay (double sampleRate, int maximumBlockSize) override;
        void releaseResources() override {}
        void reset() override;
        bool isBusesLayoutSupported (const BusesLayout&) const override;
        using juce::AudioProcessor::processBlock;
        using juce::AudioProcessor::processBlockBypassed;
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
        void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

        juce::AudioProcessorEditor* createEditor() override;
        bool hasEditor() const override                          { return true; }
        juce::AudioProcessorParameter* getBypassParameter() const override   { return state.getParameter (ids::bypass); }

        const juce::String getName() const override              { return "CRAY LDR Vocal Rider"; }
        bool acceptsMidi() const override                        { return false; }
        bool producesMidi() const override                       { return false; }
        double getTailLengthSeconds() const override             { return 0.0; }
        int getNumPrograms() override                            { return 1; }
        int getCurrentProgram() override                         { return 0; }
        void setCurrentProgram (int) override                    {}
        const juce::String getProgramName (int) override         { return "Default"; }
        void changeProgramName (int, const juce::String&) override {}

        void getStateInformation (juce::MemoryBlock&) override;
        void setStateInformation (const void*, int) override;

        //==============================================================================  actions of the interface (message thread)
        void analyzePressed();
        void resetAnalysis();
        bool matchTarget();                      // false if there is not enough voice to measure
        bool canMatchTarget() const;
        void resetControls();
        void toggleCompare();
        bool isSlotB() const noexcept            { return slotB; }

        /** End of a capture, new curve after a control moves, latency changes. The timer calls it; so do the tests. */
        void housekeeping();

        RideSettings getRideSettings() const noexcept;

        juce::AudioProcessorValueTreeState state;
        MeteringSystem meters;
        TakeAnalysis take;
        AutomationManager automation;
        PresetManager presets;

        juce::uint32 lastFailedAnalysis = 0;     // time of the last pass that contained no voice
        juce::Point<int> editorSize { 1080, 630 };

    private:
        void parameterChanged (const juce::String&, float) override   { triggerAsyncUpdate(); }
        void handleAsyncUpdate() override                             { applyLookahead(); }
        void timerCallback() override                                 { housekeeping(); }

        void run (juce::AudioBuffer<float>&, bool forceBypass) noexcept;
        void finishAnalysis();
        void applyLookahead();
        int  lookaheadSamples() const noexcept;
        juce::NamedValueSet captureControls() const;

        struct Raw { std::atomic<float> *riderGain, *target, *sensitivity, *maxBoost, *maxCut, *attack, *release, *lookahead, *smoothing, *mode, *automation, *bypass; } raw;

        RiderEngine engine;
        HostClock clock { meters };
        RideSettings curveSettings;
        bool slotB = false;
        juce::NamedValueSet otherSlot;
        juce::String otherPreset { "CRAY Default" };        // the preset name the other group of settings shows

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalRiderProcessor)
    };
}
