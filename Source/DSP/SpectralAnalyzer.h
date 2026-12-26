#pragma once

#include "Common.h"
#include <juce_dsp/juce_dsp.h>

namespace cray
{
    /** Short-time power spectrum plus the shape descriptors the activity detector needs.
        prepare() allocates; push() and analyse() never do. */
    class SpectralAnalyzer
    {
    public:
        void prepare (double sampleRate, int numChannels);
        void reset() noexcept;

        /** Adds input samples to the analysis window. Above 50 kHz it keeps a filtered copy at half or a quarter of the
            rate: nothing here looks over 15 kHz, and the cost stays the same at every sample rate. */
        void push (const float* const* input, int numChannels, int start, int numSamples) noexcept;

        /** Analyses the window that ends at the last pushed sample. Fills everything except loudDb. */
        void analyse (HopFeatures& out) noexcept;

        const float* getPower() const noexcept   { return power.data(); }
        int    getNumBins() const noexcept       { return bins; }
        double getBinHz() const noexcept         { return binHz; }

    private:
        std::unique_ptr<juce::dsp::FFT> fft;
        std::vector<float> window, power, work, lagWeight;
        std::vector<std::vector<float>> ring;
        std::vector<std::vector<float>> history;        // last input samples, for the decimation filter
        std::vector<float> taps;
        static constexpr int historyMask = 63;
        int factor = 1, phase = 0, historyPos = 0;
        int size = 0, bins = 0, writePos = 0, channels = 0;
        int lagLo = 0, lagHi = 0;
        int binLow150 = 0, binHigh4500 = 0, binPitchLo = 0, binPitchHi = 0;
        float norm = 1.0f;
        double binHz = 1.0;
    };
}
