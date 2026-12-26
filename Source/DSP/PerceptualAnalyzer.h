#pragma once

#include "Common.h"

namespace cray
{
    /** Perceived level of a power spectrum.

        Energy is grouped in 32 bands spaced on the ERB-rate scale (80 Hz - 15 kHz), weighted by the
        transfer of the outer and middle ear, compressed to specific loudness (E^0.27) and averaged.
        The result is written back in dB, calibrated so a recorded voice reads its own RMS level while it sings.

        Because every band is compressed by the same power law, applying g dB of gain to the voice moves
        the reading by exactly g dB: that is what lets the rider compute the gain instead of searching for it. */
    class PerceptualAnalyzer
    {
    public:
        static constexpr int   numBands = 32;
        static constexpr float alpha    = 0.27f;

        /** The energy of a voice sits in a few harmonics, so it reads lower than noise of the same RMS. Measured on 12 real
            recordings: 5.7 dB lower in the median, with a spread of 0.6 dB between recordings. */
        static constexpr float voiceOffsetDb = 5.7f;

        void prepare (int numBins, double binHz);
        void reset() noexcept   { smoothed = 0.0f; }

        /** Instantaneous perceived level of one spectrum, in dB. */
        float loudness (const float* power) const noexcept;

        /** Short-term perceived level: temporal integration in the loudness domain, 22 ms up and 50 ms down.
            While a sibilant or a plosive sounds (burst) it may fall but not rise, so the noise does not leak into the next vowel. */
        float integrate (float instantaneousDb, bool burst) noexcept;

    private:
        struct Band { int first = 0; std::vector<float> weights; };
        std::vector<Band> bands;
        float calibration = 0.0f, smoothed = 0.0f;
        float up = 0.0f, down = 0.0f;
    };
}
