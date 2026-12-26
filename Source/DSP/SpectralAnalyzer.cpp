#include "SpectralAnalyzer.h"

namespace cray
{
    void SpectralAnalyzer::prepare (double sampleRate, int numChannels)
    {
        factor = sampleRate >= 170000.0 ? 4 : sampleRate >= 85000.0 ? 2 : 1;
        taps.clear();
        if (factor > 1)
        {
            // Windowed sinc, flat to 15 kHz and at least 50 dB down where images would fold back under 15 kHz.
            const int length = 12 * factor + 1;
            double sum = 0.0;
            for (int i = 0; i < length; ++i)
            {
                const double t = i - (length - 1) * 0.5, x = juce::MathConstants<double>::pi * t / factor;
                const double w = 0.54 - 0.46 * std::cos (juce::MathConstants<double>::twoPi * i / (length - 1));
                taps.push_back ((float) (w * (std::abs (x) < 1.0e-9 ? 1.0 : std::sin (x) / x)));
                sum += taps.back();
            }
            for (auto& t : taps)
                t = (float) (t / sum);
        }
        sampleRate /= factor;

        // About 21 ms at any sample rate: long enough for the pitch of a low voice, short enough for consonants.
        int order = 8;
        while ((1 << order) < 0.018 * sampleRate)
            ++order;

        size     = 1 << order;
        bins     = size / 2 + 1;
        binHz    = sampleRate / size;
        channels = juce::jmax (1, numChannels);
        fft      = std::make_unique<juce::dsp::FFT> (order);

        window.resize ((size_t) size);
        double sumSquares = 0.0;
        for (int i = 0; i < size; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / size);
            window[(size_t) i] = (float) w;
            sumSquares += w * w;
        }
        norm = (float) (2.0 / (sumSquares * size));

        power.assign ((size_t) bins, 0.0f);
        work.assign ((size_t) size * 2, 0.0f);
        ring.assign ((size_t) channels, std::vector<float> ((size_t) size, 0.0f));
        history.assign ((size_t) channels, std::vector<float> ((size_t) historyMask + 1, 0.0f));
        writePos = phase = historyPos = 0;

        const auto firstBinAbove = [this] (double hz) { return juce::jlimit (0, bins, (int) std::floor (hz / binHz) + 1); };
        binLow150   = firstBinAbove (150.0);
        binHigh4500 = firstBinAbove (4500.0);
        binPitchLo  = firstBinAbove (60.0);
        binPitchHi  = firstBinAbove (4000.0);

        lagLo = juce::jmax (1, (int) (sampleRate / 900.0));
        lagHi = juce::jmin ((int) (sampleRate / 75.0), size / 2);

        // The window tapers the autocorrelation; its own autocorrelation removes that bias.
        std::copy (window.begin(), window.end(), work.begin());
        fft->performRealOnlyForwardTransform (work.data(), true);
        for (int k = 0; k < bins; ++k)
        {
            const float re = work[(size_t) k * 2], im = work[(size_t) k * 2 + 1];
            work[(size_t) k * 2]     = re * re + im * im;
            work[(size_t) k * 2 + 1] = 0.0f;
        }
        fft->performRealOnlyInverseTransform (work.data());
        lagWeight.assign ((size_t) size / 2 + 1, 1.0f);
        const float w0 = juce::jmax (1.0e-12f, work[0]);
        for (int l = 0; l <= size / 2; ++l)
            lagWeight[(size_t) l] = 1.0f / juce::jmax (0.25f, work[(size_t) l] / w0);
    }

    void SpectralAnalyzer::reset() noexcept
    {
        for (auto& r : ring)
            std::fill (r.begin(), r.end(), 0.0f);
        for (auto& h : history)
            std::fill (h.begin(), h.end(), 0.0f);
        std::fill (power.begin(), power.end(), 0.0f);
        writePos = phase = historyPos = 0;
    }

    void SpectralAnalyzer::push (const float* const* input, int numChannels, int start, int numSamples) noexcept
    {
        const int mask = size - 1;
        for (int c = 0; c < channels; ++c)
        {
            const float* src = input[juce::jmin (c, numChannels - 1)] + start;
            float* dst = ring[(size_t) c].data();
            if (factor == 1)
            {
                for (int i = 0; i < numSamples; ++i)
                    dst[(writePos + i) & mask] = src[i];
                continue;
            }

            float* past = history[(size_t) c].data();
            int w = writePos, h = historyPos, p = phase;
            for (int i = 0; i < numSamples; ++i)
            {
                past[h] = src[i];
                if (++p == factor)
                {
                    p = 0;
                    float sum = 0.0f;
                    for (int k = 0; k < (int) taps.size(); ++k)
                        sum += taps[(size_t) k] * past[(h - k) & historyMask];
                    dst[w] = sum;
                    w = (w + 1) & mask;
                }
                h = (h + 1) & historyMask;
            }
        }
        writePos   = (writePos + (phase + numSamples) / factor) & mask;
        phase      = (phase + numSamples) % factor;
        historyPos = (historyPos + numSamples) & historyMask;
    }

    void SpectralAnalyzer::analyse (HopFeatures& out) noexcept
    {
        std::fill (power.begin(), power.end(), 0.0f);
        const float scale = norm / (float) channels;
        const int mask = size - 1;

        for (int c = 0; c < channels; ++c)
        {
            const float* src = ring[(size_t) c].data();
            for (int i = 0; i < size; ++i)
                work[(size_t) i] = src[(writePos + i) & mask] * window[(size_t) i];
            std::fill (work.begin() + size, work.end(), 0.0f);

            fft->performRealOnlyForwardTransform (work.data(), true);
            for (int k = 0; k < bins; ++k)
            {
                const float re = work[(size_t) k * 2], im = work[(size_t) k * 2 + 1];
                power[(size_t) k] += (re * re + im * im) * scale;
            }
        }

        double total = 1.0e-14, high = 0.0, low = 0.0;
        for (int k = 0; k < bins; ++k)
        {
            total += power[(size_t) k];
            if (k < binLow150)     low  += power[(size_t) k];
            if (k >= binHigh4500)  high += power[(size_t) k];
        }

        // Periodicity: normalised autocorrelation of the band-limited power spectrum.
        for (int k = 0; k < bins; ++k)
        {
            work[(size_t) k * 2]     = (k >= binPitchLo && k < binPitchHi) ? power[(size_t) k] : 0.0f;
            work[(size_t) k * 2 + 1] = 0.0f;
        }
        std::fill (work.begin() + bins * 2, work.end(), 0.0f);
        fft->performRealOnlyInverseTransform (work.data());

        const float r0 = work[0];
        float best = 0.0f;
        if (r0 > 1.0e-20f)
            for (int l = lagLo; l < lagHi; ++l)
                best = juce::jmax (best, work[(size_t) l] * lagWeight[(size_t) l]);

        out.rmsDb       = (float) (10.0 * std::log10 (total));
        out.highRatio   = (float) (high / total);
        out.lowRatio    = (float) (low / total);
        out.periodicity = r0 > 1.0e-20f ? juce::jlimit (0.0f, 1.0f, best / r0) : 0.0f;
    }
}
