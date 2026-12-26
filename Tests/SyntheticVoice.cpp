#include "SyntheticVoice.h"

#include <algorithm>

namespace lab
{
    const std::vector<VoiceStyle>& styles()
    {
        //  name                      pitch  syll  phrase word bright breath vibr  plos
        static const std::vector<VoiceStyle> list {
            { "Spoken",                 120, 4.5f,  5,  3, 0.45f, -30,   0, false },
            { "Sung",                   220, 2.0f,  6,  3, 0.55f, -28,  35, false },
            { "Fast rap",               130, 7.5f,  6,  4, 0.65f, -30,   0, true  },
            { "Reggaeton",              150, 5.0f,  6,  4, 0.60f, -28,  10, true  },
            { "Trap",                   140, 4.0f,  7,  4, 0.50f, -26,  15, false },
            { "Low voice",               85, 4.0f,  5,  3, 0.45f, -30,   0, false },
            { "High voice",             330, 3.0f,  6,  3, 0.60f, -28,  30, false },
            { "Soft",                   190, 3.5f,  5,  3, 0.15f, -18,  10, false },
            { "Aggressive",             170, 5.0f,  5,  4, 0.95f, -30,   0, true  },
            { "Big phrase differences", 150, 4.5f, 14,  4, 0.55f, -28,   0, false },
            { "Strong breaths",         180, 3.5f,  6,  3, 0.45f, -10,   0, false },
            { "Plosives",               140, 4.5f,  6,  3, 0.55f, -28,   0, true  },
        };
        return list;
    }

    namespace
    {
        /** Two-pole resonator with unit gain at its centre. */
        struct Resonator
        {
            double a1 = 0, a2 = 0, g = 0, y1 = 0, y2 = 0;
            void set (double hz, double bandwidth, double rate)
            {
                const double r = std::exp (-juce::MathConstants<double>::pi * bandwidth / rate);
                a1 = 2.0 * r * std::cos (juce::MathConstants<double>::twoPi * hz / rate);
                a2 = -r * r;
                g = (1.0 - r) * std::sqrt (1.0 - 2.0 * r * std::cos (2.0 * juce::MathConstants<double>::twoPi * hz / rate) + r * r);
            }
            double tick (double x)
            {
                const double y = g * x + a1 * y1 + a2 * y2;
                y2 = y1;
                y1 = y;
                return y;
            }
        };

        double rmsOf (const std::vector<double>& v)
        {
            double s = 0;
            for (double x : v) s += x * x;
            return std::sqrt (s / (double) juce::jmax ((size_t) 1, v.size()));
        }
    }

    Voice makeVoice (const VoiceStyle& style, double rate, double seconds, float levelDb, int seed)
    {
        juce::Random rnd (seed);
        const auto uniform = [&rnd] { return rnd.nextDouble() * 2.0 - 1.0; };

        Voice voice;
        voice.sampleRate = rate;
        const auto total = (size_t) (seconds * rate);
        voice.audio.assign (total, 0.0f);
        voice.marks.assign ((size_t) (seconds / cray::hopSeconds) + 1, Mark::gap);

        const auto mark = [&] (double from, double to, Mark m)
        {
            for (auto i = (size_t) (from / cray::hopSeconds); i < juce::jmin (voice.marks.size(), (size_t) (to / cray::hopSeconds)); ++i)
                voice.marks[i] = m;
        };
        const auto add = [&] (double at, const std::vector<double>& s, double gain)
        {
            const auto first = (size_t) (at * rate);
            for (size_t i = 0; i < s.size() && first + i < total; ++i)
                voice.audio[first + i] += (float) (s[i] * gain);
        };
        const auto gainOf = [] (double db) { return std::pow (10.0, db / 20.0); };

        /** Noise band with a smooth envelope, unit RMS. */
        const auto noise = [&] (double length, double hz, double bandwidth, double rise)
        {
            Resonator f;
            f.set (juce::jmin (hz, rate * 0.42), bandwidth, rate);
            std::vector<double> s ((size_t) (length * rate));
            for (auto& x : s) x = f.tick (uniform());
            const double r = juce::jmax (1.0e-9, rmsOf (s));
            for (size_t i = 0; i < s.size(); ++i)
            {
                const double t = (double) i / rate, left = length - t;
                s[i] *= juce::jmin (1.0, t / rise, left / rise) / r;
            }
            return s;
        };

        static constexpr double vowels[5][3] { { 730, 1200, 2500 }, { 500, 1850, 2500 }, { 320, 2300, 3000 }, { 500, 900, 2450 }, { 340, 800, 2300 } };

        double t = 0.45, phase = 0.0;
        int phraseIndex = 0;
        while (t < seconds - 1.0)
        {
            // Breath before the phrase.
            const double breath = 0.22;
            add (t, noise (breath, 1700, 1500, 0.06), gainOf (levelDb + style.breathDb));
            mark (t, t + breath, Mark::breath);
            t += breath + 0.05;

            const double phraseDb = levelDb + style.phraseSpreadDb * (phraseIndex % 2 == 0 ? 0.5 : -0.5) + uniform() * 0.5;
            const double phraseEnd = juce::jmin (seconds - 0.8, t + 1.8 + rnd.nextDouble() * 1.2);
            const int firstHop = (int) (t / cray::hopSeconds);

            while (t < phraseEnd)
            {
                const double syllable = (1.0 / style.syllablesPerSecond) * (0.8 + 0.4 * rnd.nextDouble());
                const double wordDb = phraseDb + uniform() * style.wordSpreadDb * 0.5;
                double consonant = 0.0;

                const double dice = rnd.nextDouble();
                if (style.plosives && dice < 0.35)
                {
                    consonant = 0.045;
                    add (t, noise (0.030, 95, 90, 0.003), gainOf (wordDb + 5.0));
                    mark (t, t + consonant, Mark::plosive);
                }
                else if (dice < 0.62)
                {
                    consonant = juce::jmin (0.09, syllable * 0.35);
                    add (t, noise (consonant, 7200, 2600, 0.012), gainOf (wordDb - 3.0));
                    mark (t, t + consonant, Mark::fricative);
                }
                t += consonant;

                // Vowel: band-limited pulses through three formants.
                const double length = juce::jmax (0.05, syllable - consonant);
                const auto* v = vowels[rnd.nextInt (5)];
                Resonator f[3];
                for (int k = 0; k < 3; ++k)
                    f[k].set (v[k] * (style.pitchHz > 180 ? 1.12 : 1.0), 80.0 + 40.0 * k, rate);

                std::vector<double> s ((size_t) (length * rate));
                const double pitch = style.pitchHz * (1.0 + 0.08 * uniform());
                double tilt = 0.0;
                const double soften = 1.0 - std::exp (-juce::MathConstants<double>::twoPi * (400.0 + 5000.0 * style.brightness) / rate);
                for (size_t i = 0; i < s.size(); ++i)
                {
                    const double time = (double) i / rate;
                    const double hz = pitch * std::pow (2.0, style.vibratoCents / 1200.0 * std::sin (juce::MathConstants<double>::twoPi * 5.5 * time));
                    const double step = hz / rate;
                    phase += step;
                    if (phase >= 1.0) phase -= 1.0;

                    // PolyBLEP sawtooth as the glottal source.
                    double saw = 2.0 * phase - 1.0;
                    if (phase < step)            { const double x = phase / step;         saw -= x + x - x * x - 1.0; }
                    else if (phase > 1.0 - step) { const double x = (phase - 1.0) / step; saw -= x * x + x + x + 1.0; }
                    tilt += (saw - tilt) * soften;
                    s[i] = f[0].tick (tilt) + 0.55 * f[1].tick (tilt) + 0.30 * f[2].tick (tilt) + 0.0015 * uniform();
                }
                const double r = juce::jmax (1.0e-9, rmsOf (s));
                const double rise = juce::jmin (0.02, length * 0.2), fall = juce::jmin (0.05, length * 0.3);
                for (size_t i = 0; i < s.size(); ++i)
                {
                    const double time = (double) i / rate;
                    s[i] *= juce::jmin (1.0, time / rise, (length - time) / fall) / r;
                }
                add (t, s, gainOf (wordDb));
                mark (t, t + length, Mark::vowel);
                t += length;
            }

            voice.phrases.push_back ({ firstHop, (int) (t / cray::hopSeconds) });
            t += 0.45 + rnd.nextDouble() * 0.4;
            ++phraseIndex;
        }

        for (auto& x : voice.audio)         // room noise at -75 dBFS
            x += (float) (uniform() * 0.000308);
        return voice;
    }

    //==============================================================================
    std::vector<float> momentaryLoudness (const std::vector<float>& x, double rate)
    {
        // BS.1770 K-weighting, designed for the sample rate in use.
        struct Biquad
        {
            double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
            double tick (double v)
            {
                const double y = b0 * v + z1;
                z1 = b1 * v - a1 * y + z2;
                z2 = b2 * v - a2 * y;
                return y;
            }
        };
        const auto shelf = [rate]
        {
            const double f0 = 1681.974450955533, gainDb = 3.999843853973347, q = 0.7071752369554196;
            const double k = std::tan (juce::MathConstants<double>::pi * f0 / rate), vh = std::pow (10.0, gainDb / 20.0), vb = std::pow (vh, 0.4996667741545416);
            const double a0 = 1.0 + k / q + k * k;
            return Biquad { (vh + vb * k / q + k * k) / a0, 2.0 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 };
        };
        const auto highPass = [rate]
        {
            const double f0 = 38.13547087602444, q = 0.5003270373238773;
            const double k = std::tan (juce::MathConstants<double>::pi * f0 / rate), a0 = 1.0 + k / q + k * k;
            return Biquad { 1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 };
        };

        auto s = shelf();
        auto h = highPass();
        std::vector<double> sum (x.size() + 1, 0.0);
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double y = h.tick (s.tick (x[i]));
            sum[i + 1] = sum[i] + y * y;
        }

        std::vector<float> out;
        const auto window = (size_t) (0.4 * rate), step = (size_t) (0.05 * rate);
        for (size_t i = 0; i + window < x.size(); i += step)
            out.push_back ((float) (-0.691 + 10.0 * std::log10 ((sum[i + window] - sum[i]) / (double) window + 1.0e-12)));
        return out;
    }

    Spread loudnessSpread (const std::vector<float>& reference, const std::vector<float>& signal, double rate)
    {
        const auto ref = momentaryLoudness (reference, rate), out = momentaryLoudness (signal, rate);
        const auto percentile = [] (std::vector<float> v, double p)
        {
            std::sort (v.begin(), v.end());
            return v.empty() ? 0.0f : v[(size_t) juce::jlimit (0.0, (double) v.size() - 1.0, p * ((double) v.size() - 1.0) + 0.5)];
        };

        const float gate = percentile (ref, 0.95) - 22.0f;
        std::vector<float> active;
        for (size_t i = 0; i < juce::jmin (ref.size(), out.size()); ++i)
            if (ref[i] > gate)
                active.push_back (out[i]);

        double mean = 0, var = 0;
        for (float v : active) mean += v;
        mean /= (double) juce::jmax ((size_t) 1, active.size());
        for (float v : active) var += (v - mean) * (v - mean);
        return { percentile (active, 0.9) - percentile (active, 0.1), (float) std::sqrt (var / (double) juce::jmax ((size_t) 1, active.size())), percentile (active, 0.5) };
    }

    bool writeWav (const juce::File& file, const std::vector<float>& x, double rate)
    {
        file.deleteFile();
        juce::FileOutputStream out (file);
        if (! out.openedOk())
            return false;
        const int bytes = (int) x.size() * 4;
        out.write ("RIFF", 4);  out.writeInt (36 + bytes);  out.write ("WAVEfmt ", 8);  out.writeInt (16);
        out.writeShort (3);  out.writeShort (1);  out.writeInt ((int) rate);  out.writeInt ((int) rate * 4);
        out.writeShort (4);  out.writeShort (32);  out.write ("data", 4);  out.writeInt (bytes);
        return out.write (x.data(), (size_t) bytes);
    }
}
