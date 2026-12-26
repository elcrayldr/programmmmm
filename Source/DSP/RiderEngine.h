#pragma once

#include "SpectralAnalyzer.h"
#include "PerceptualAnalyzer.h"
#include "VocalActivityDetector.h"
#include "GainDecisionEngine.h"
#include "TakeAnalysis.h"
#include "MeteringSystem.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace cray
{
    /** The complete audio path: delay (look-ahead), analysis every 5 ms and one gain multiplication.

        There is nothing else in the path: no saturation, no limiter, no filter. With the gain at 0 dB the
        output is the input, delayed by the reported latency and otherwise bit-identical. */
    class RiderEngine
    {
    public:
        struct Transport
        {
            bool playing = false, hasTimeline = false;
            std::int64_t samples = 0;
        };

        struct BlockSettings
        {
            RideSettings ride;
            AutomationMode automation = AutomationMode::live;
            float hostGainDb = 0.0f;
            bool  bypass = false;
        };

        void prepare (double sampleRate, int numChannels, int lookaheadSamples);
        void reset() noexcept;

        /** Can be called from any thread; the change is made with a short crossfade. */
        void setLookahead (int samples) noexcept      { wantedDelay.store (juce::jlimit (0, maxDelay, samples)); }
        int  getMaxLookahead() const noexcept         { return maxDelay; }

        void process (juce::AudioBuffer<float>&, const BlockSettings&, const Transport&, TakeAnalysis&, MeteringSystem&) noexcept;

    private:
        void finishHop (const BlockSettings&, const Transport&, int samplesIntoBlock, int blockSize,
                        TakeAnalysis::AudioAccess&, MeteringSystem&) noexcept;
        int  nextHopLength() noexcept;

        /** How early WRITE hands the analysed curve to the host, to cancel the reading delay of READ. */
        static constexpr double writeLeadSeconds = 0.020;
        /** Fastest change of the final gain (source switches, bypass): 1.5 dB every 5 ms. */
        static constexpr float  maxHopStepDb = 1.5f;

        SpectralAnalyzer spectral;
        PerceptualAnalyzer perceptual;
        VocalActivityDetector activity;
        GainDecisionEngine decision;
        GainSmoothing smoothing;

        double sampleRate = 48000.0, hopRemainder = 0.0;
        int channels = 2, hopLength = 240, hopLeft = 240;

        std::vector<std::vector<float>> delay;
        int delayMask = 0, writePos = 0, maxDelay = 0;
        std::atomic<int> wantedDelay { 0 };
        int currentDelay = 0, previousDelay = 0, fadeLeft = 0, fadeLength = 1;

        // The gain of a sample depends only on its place inside the hop, never on how the host cuts the audio.
        float gain = 1.0f, gainEnd = 1.0f, gainStep = 0.0f, gainDb = 0.0f;
        int   hopPos = 0;
        float hostRamp = 0.0f, hostRampStep = 0.0f, lastHostGain = 1000.0f;
        int   hostRampLeft = 0;

        double inputPower = 0.0, outputPower = 0.0, blockIn = 0.0, blockOut = 0.0;
        float  peak = 0.0f, peakHold = 0.0f;

        static constexpr int levelRing = 64;            // longer than the longest look-ahead, in hops
        float levels[levelRing] {};
        bool  voices[levelRing] {};
        int   levelPos = 0;
    };
}
