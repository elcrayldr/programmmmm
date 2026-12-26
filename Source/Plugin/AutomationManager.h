#pragma once

#include "Parameters.h"
#include "../DSP/Common.h"
#include "../DSP/MeteringSystem.h"

namespace cray
{
    /** Tells whether the host is really playing. A stopped host may simply stop calling, leaving old data behind. */
    class HostClock
    {
    public:
        explicit HostClock (const MeteringSystem& m) : meters (m) {}
        bool isPlaying() noexcept
        {
            const auto now = juce::Time::getMillisecondCounter();
            const auto blocks = meters.blocks.load (std::memory_order_acquire);
            if (blocks != lastBlocks)
            {
                lastBlocks = blocks;
                lastChange = now;
                fresh = true;
            }
            else if (now - lastChange > 300)
            {
                fresh = false;
            }
            return fresh && meters.playing.load (std::memory_order_relaxed);
        }

        /** The host is calling, playing or not. Valid after isPlaying(). */
        bool isProcessing() const noexcept   { return fresh; }

    private:
        const MeteringSystem& meters;
        std::uint32_t lastBlocks = 0, lastChange = 0;
        bool fresh = false;
    };

    /** Hands the rider's gain to the host as automation of the "Rider Gain" parameter.

        VST3 only lets a plug-in edit parameters from the interface thread, inside a begin/end gesture. The
        proof of concept in FL Studio confirmed it: changes sent that way are recorded and changes sent from
        the audio callback are ignored. So a 100 Hz timer on the message thread does the sending and the
        audio thread only publishes the current gain in an atomic.

        A plug-in cannot arm recording, create an Automation Clip or even know that FL Studio is recording:
        those steps belong to the user and the interface never claims otherwise. */
    class AutomationManager : private juce::Timer,
                              private juce::AudioProcessorValueTreeState::Listener
    {
    public:
        enum class Status { live, writeArmed, writing, reading, readWithoutData };

        AutomationManager (juce::AudioProcessor&, juce::AudioProcessorValueTreeState&, const MeteringSystem&);
        ~AutomationManager() override;

        Status getStatus() const noexcept              { return status; }
        int    getValuesSentInPass() const noexcept    { return sent; }

        /** One step of the timer. Public so the tests can drive it. */
        void tick();

    private:
        void timerCallback() override   { tick(); }
        void parameterChanged (const juce::String&, float) override;
        void beginPass();
        void endPass (bool finished);

        juce::AudioProcessor& processor;
        juce::AudioProcessorValueTreeState& state;
        const MeteringSystem& meters;
        HostClock clock;
        juce::RangedAudioParameter& gain;
        std::atomic<float>& mode;

        Status status = Status::live;
        bool  inGesture = false;
        int   sent = 0;
        float lastSent = 1000.0f;

        std::atomic<bool> sending { false };
        std::atomic<int>  hostMoves { 0 };
        int  movesAtStart = 0, readTicks = 0;
    };
}
