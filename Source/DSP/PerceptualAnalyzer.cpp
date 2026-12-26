#include "PerceptualAnalyzer.h"

namespace cray
{
    namespace
    {
        double erbRate (double hz)   { return 21.4 * std::log10 (1.0 + 0.00437 * hz); }

        /** Free-field transfer of the outer and middle ear, in dB relative to 1 kHz. */
        double earWeightDb (double hz)
        {
            const double k = juce::jmax (20.0, hz) / 1000.0;
            const double w = -(3.64 * std::pow (k, -0.8)
                               - 6.5 * std::exp (-0.6 * (k - 3.3) * (k - 3.3))
                               + 1.0e-3 * std::pow (k, 4.0)) + 3.64;
            return juce::jmin (8.0, w);
        }
    }

    void PerceptualAnalyzer::prepare (int numBins, double binHz)
    {
        const double top = juce::jmin (15000.0, 0.95 * binHz * (numBins - 1));
        const double lo = erbRate (80.0), hi = erbRate (top);
        const double step = (hi - lo) / (numBands + 1);

        bands.assign (numBands, {});
        for (int b = 0; b < numBands; ++b)
        {
            const double left = lo + b * step, centre = left + step, right = centre + step;
            auto& band = bands[(size_t) b];
            band.first = -1;
            for (int k = 0; k < numBins; ++k)
            {
                const double e = erbRate (k * binHz);
                const double w = juce::jmin ((e - left) / step, (right - e) / step);
                if (w <= 0.0)
                    continue;
                if (band.first < 0)
                    band.first = k;
                band.weights.push_back ((float) (w * std::pow (10.0, earWeightDb (k * binHz) / 10.0)));
            }
            if (band.first < 0)
                band.first = 0;
        }

        // Calibration: a smooth voice-like spectrum (flat to 500 Hz, then -6 dB per octave) reads its own RMS, plus the
        // measured difference between that smooth spectrum and real voices.
        std::vector<float> shape ((size_t) numBins, 0.0f);
        double sum = 0.0;
        for (int k = 0; k < numBins; ++k)
        {
            const double hz = k * binHz;
            const double v = hz <= 80.0 ? 0.0 : (hz < 500.0 ? 1.0 : std::pow (500.0 / hz, 2.0));
            shape[(size_t) k] = (float) v;
            sum += v;
        }
        for (auto& v : shape)
            v = (float) (v / sum);

        calibration = 0.0f;
        calibration = voiceOffsetDb - loudness (shape.data());

        up   = onePole (22.0f);
        down = onePole (50.0f);
        reset();
    }

    float PerceptualAnalyzer::loudness (const float* power) const noexcept
    {
        float sum = 0.0f;
        for (const auto& b : bands)
        {
            float e = 1.0e-15f;
            const float* p = power + b.first;
            for (size_t i = 0; i < b.weights.size(); ++i)
                e += p[i] * b.weights[i];
            sum += std::pow (e, alpha);
        }
        return (10.0f / alpha) * std::log10 (sum / (float) numBands) + calibration;
    }

    float PerceptualAnalyzer::integrate (float instantaneousDb, bool burst) noexcept
    {
        float n = std::pow (10.0f, juce::jlimit (-150.0f, 40.0f, instantaneousDb) * alpha * 0.1f);
        if (burst)
            n = juce::jmin (n, smoothed);
        smoothed += (n - smoothed) * (n > smoothed ? up : down);
        return (10.0f / alpha) * std::log10 (smoothed + 1.0e-9f);
    }
}
