#include "Lab.h"

#include <algorithm>

namespace lab
{
    using namespace cray;

    RideResult ride (const std::vector<float>& input, double rate, const RideOptions& o)
    {
        RiderEngine engine;
        TakeAnalysis none;
        auto& take = o.take != nullptr ? *o.take : none;
        auto meters = std::make_unique<MeteringSystem>();

        RideResult result;
        result.latency = juce::roundToInt (o.lookaheadMs * 0.001 * rate);
        engine.prepare (rate, 1, result.latency);

        RiderEngine::BlockSettings s;
        s.ride = o.ride;
        s.bypass = o.bypass;
        s.automation = o.automation;

        const size_t total = input.size() + (size_t) result.latency;
        std::vector<float> out;
        out.reserve (total);
        size_t done = 0;
        std::uint32_t seen = 0;
        for (int block = 0; done < total; ++block)
        {
            const int n = (int) juce::jmin ((size_t) (o.blockSize ? o.blockSize (block) : 256), total - done);
            juce::AudioBuffer<float> buffer (1, n);
            for (int i = 0; i < n; ++i)
                buffer.setSample (0, i, done + (size_t) i < input.size() ? input[done + (size_t) i] : 0.0f);

            engine.process (buffer, s, { o.playing, o.playing, (std::int64_t) done }, take, *meters);
            out.insert (out.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + n);
            for (; seen < meters->getNumWritten(); ++seen)
                result.gains.push_back (meters->getPoint (seen).gainDb);
            done += (size_t) n;
        }
        result.audio.assign (out.begin() + result.latency, out.end());
        return result;
    }

    RideResult rideAnalysed (const std::vector<float>& input, double rate, RideOptions o, float* measured)
    {
        TakeAnalysis take;
        o.take = &take;
        o.playing = true;
        take.arm();
        ride (input, rate, o);
        if (! take.finish (o.ride))
            return {};
        take.getMeasuredLevel (o.ride.targetDb);
        if (measured != nullptr)
            *measured = o.ride.targetDb;
        take.rebuild (o.ride);
        return ride (input, rate, o);
    }

    namespace
    {
        juce::String f1 (double v)   { return juce::String (v, 1); }
        juce::String f2 (double v)   { return juce::String (v, 2); }

        float measuredLevel (const std::vector<float>& input, double rate)
        {
            TakeAnalysis take;
            RideOptions o;
            o.take = &take;
            o.playing = true;
            take.arm();
            ride (input, rate, o);
            float level = -20.0f;
            if (take.finish (o.ride))
                take.getMeasuredLevel (level);
            return level;
        }

        /** Steady vowel with a level per segment. */
        std::vector<float> vowel (double rate, double seconds, float levelDb, double pitch = 150.0)
        {
            std::vector<float> x ((size_t) (seconds * rate));
            double power = 0.0;
            for (size_t i = 0; i < x.size(); ++i)
            {
                double v = 0.0;
                for (int h = 1; h * pitch < juce::jmin (6000.0, rate * 0.45); ++h)
                {
                    const double hz = h * pitch;
                    const double shape = 1.0 / (1.0 + std::pow ((hz - 650.0) / 350.0, 2.0)) + 0.35 / (1.0 + std::pow ((hz - 1500.0) / 400.0, 2.0)) + 0.02;
                    v += shape * std::sin (juce::MathConstants<double>::twoPi * std::fmod (hz * (double) i / rate, 1.0) + h * h * 0.7);
                }
                x[i] = (float) v;
                power += v * v;
            }
            const auto g = (float) (std::pow (10.0, levelDb / 20.0) / std::sqrt (power / (double) x.size()));
            for (auto& v : x) v *= g;
            return x;
        }

        void addNoise (std::vector<float>& x, double rate, double at, double length, double hz, float levelDb)
        {
            juce::Random rnd (99);
            const double r = std::exp (-juce::MathConstants<double>::pi * 900.0 / rate), a1 = 2.0 * r * std::cos (juce::MathConstants<double>::twoPi * hz / rate), a2 = -r * r;
            double y1 = 0, y2 = 0, p = 0;
            std::vector<double> n ((size_t) (length * rate));
            for (auto& v : n)
            {
                const double y = (rnd.nextDouble() * 2.0 - 1.0) + a1 * y1 + a2 * y2;
                y2 = y1; y1 = y; v = y; p += y * y;
            }
            const double g = std::pow (10.0, levelDb / 20.0) / std::sqrt (p / (double) n.size());
            for (size_t i = 0; i < n.size(); ++i)
            {
                const double t = (double) i / rate;
                x[(size_t) (at * rate) + i] += (float) (n[i] * g * juce::jmin (1.0, t / 0.004, (length - t) / 0.004));
            }
        }

        float maxDifference (const std::vector<float>& a, const std::vector<float>& b, size_t from = 0, size_t to = ~(size_t) 0)
        {
            float d = 0.0f;
            for (size_t i = from; i < juce::jmin (a.size(), b.size(), to); ++i)
                d = juce::jmax (d, std::abs (a[i] - b[i]));
            return d;
        }

        float largest (const std::vector<float>& v)    { return v.empty() ? 0.0f : *std::max_element (v.begin(), v.end()); }
        float smallest (const std::vector<float>& v)   { return v.empty() ? 0.0f : *std::min_element (v.begin(), v.end()); }

        //==============================================================================
        void testPerceptualModel (Report& r)
        {
            r.section ("Perceptual model");
            float lowest = 100.0f, highest = -100.0f;
            for (const double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
            {
                // Speech-shaped noise: flat to 500 Hz and -12 dB per octave, at -20 dB RMS.
                juce::Random rnd (7);
                std::vector<float> x ((size_t) (2.0 * rate));
                const double k = 1.0 - std::exp (-juce::MathConstants<double>::twoPi * 500.0 / rate), h = std::exp (-juce::MathConstants<double>::twoPi * 80.0 / rate);
                double a = 0, b = 0, px = 0, hp = 0, power = 0;
                for (auto& v : x)
                {
                    a += (rnd.nextDouble() * 2.0 - 1.0 - a) * k;
                    b += (a - b) * k;
                    hp = h * (hp + b - px);
                    px = b;
                    v = (float) hp;
                    power += hp * hp;
                }
                const auto g = (float) (0.1 / std::sqrt (power / (double) x.size()));
                for (auto& v : x) v *= g;

                SpectralAnalyzer spectral;
                PerceptualAnalyzer model;
                spectral.prepare (rate, 1);
                model.prepare (spectral.getNumBins(), spectral.getBinHz());
                double sum = 0;
                int count = 0;
                const int hop = (int) (rate * hopSeconds);
                HopFeatures f;
                for (int at = 0; at + hop <= (int) x.size(); at += hop)
                {
                    const float* data[] { x.data() + at };
                    spectral.push (data, 1, 0, hop);
                    spectral.analyse (f);
                    if (at > (int) (rate * 0.1))
                    {
                        sum += model.loudness (spectral.getPower());
                        ++count;
                    }
                }
                const auto mean = (float) (sum / count);
                lowest = juce::jmin (lowest, mean);
                highest = juce::jmax (highest, mean);
                r.note (juce::String (rate, 0) + " Hz: speech-shaped noise at -20.0 dB RMS reads " + f2 (mean) + " dB");
            }
            r.check (lowest > -22.0f && highest < -18.0f, "Speech-shaped noise at -20 dB reads close to its own level", f2 (lowest) + " to " + f2 (highest) + " dB");
            r.check (highest - lowest < 0.8f, "Same reading at every sample rate", "spread " + f2 (highest - lowest) + " dB");

            std::vector<float> power (513);
            juce::Random rnd (3);
            for (auto& p : power) p = 1.0e-5f * (0.05f + rnd.nextFloat());
            PerceptualAnalyzer model;
            model.prepare (513, 46.875);
            const float before = model.loudness (power.data());
            for (auto& p : power) p *= std::pow (10.0f, -1.2f);
            const float moved = model.loudness (power.data()) - before;
            r.check (std::abs (moved + 12.0f) < 0.02f, "Turning the voice down 12 dB moves the reading 12 dB", f2 (moved) + " dB");
        }

        void testTransparency (Report& r)
        {
            r.section ("Transparency and latency");
            for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
            {
                const auto v = makeVoice (styles()[2], rate, 4.0, -18.0f, 11);
                for (const double look : { 5.0, 120.0, 200.0 })
                {
                    RideOptions o;
                    o.bypass = true;
                    o.lookaheadMs = look;
                    const auto out = ride (v.audio, rate, o);
                    int different = 0;
                    for (size_t i = 0; i < v.audio.size(); ++i)
                        different += v.audio[i] != out.audio[i];
                    r.check (different == 0, juce::String (rate, 0) + " Hz, lookahead " + f1 (look) + " ms: bypass is the input delayed " + juce::String (out.latency) + " samples, bit for bit",
                             juce::String (different) + " different samples");
                }
            }

            // With a constant gain there is nothing left but that gain.
            const auto tone = vowel (48000.0, 12.0, -30.0f);
            RideOptions o;
            o.ride.targetDb = -20.0f;
            const auto out = ride (tone, 48000.0, o);
            double xy = 0, xx = 0, err = 0;
            const size_t from = tone.size() - 48000, to = tone.size() - 2400;
            for (size_t i = from; i < to; ++i) { xy += (double) tone[i] * out.audio[i]; xx += (double) tone[i] * tone[i]; }
            const double g = xy / xx;
            for (size_t i = from; i < to; ++i) err += std::pow (out.audio[i] - g * tone[i], 2.0);
            const double residual = 10.0 * std::log10 (err / (xx * g * g) + 1.0e-20);
            r.check (residual < -90.0, "Steady voice: anything that is not the input times a gain", f1 (residual) + " dB, gain " + f2 (20.0 * std::log10 (g)) + " dB");
        }

        void testBlockSizes (Report& r)
        {
            r.section ("Buffer size and sample rate");
            const auto v = makeVoice (styles()[4], 48000.0, 8.0, -20.0f, 5);
            RideOptions o;
            const auto reference = ride (v.audio, 48000.0, o);
            juce::Random rnd (21);
            for (const int size : { 1, 16, 63, 128, 441, 1024, 4096, 0 })
            {
                o.blockSize = [size, &rnd] (int) { return size > 0 ? size : 1 + rnd.nextInt (1500); };
                const auto out = ride (v.audio, 48000.0, o);
                const float d = maxDifference (reference.audio, out.audio);
                r.check (d < 2.0e-6f, size > 0 ? "Buffer " + juce::String (size) + ": same output as buffer 256" : juce::String ("Random buffers 1-1500: same output as buffer 256"),
                         "largest difference " + juce::String (d, 9));
            }

            std::vector<float> spreads;
            for (const double rate : { 22050.0, 32000.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
            {
                const auto x = makeVoice (styles()[0], rate, 8.0, -20.0f, 5);
                RideOptions p;
                p.ride.targetDb = measuredLevel (x.audio, rate);
                const auto out = ride (x.audio, rate, p);
                bool finite = true;
                for (float s : out.audio) finite = finite && std::isfinite (s) && std::abs (s) < 8.0f;
                spreads.push_back (loudnessSpread (x.audio, out.audio, rate).deviation / loudnessSpread (x.audio, x.audio, rate).deviation);
                r.check (finite, juce::String (rate, 0) + " Hz: finite output", "remaining variation " + f1 (spreads.back() * 100.0f) + " %, target " + f1 (p.ride.targetDb));
            }
            r.check (largest (spreads) - smallest (spreads) < 0.25f, "Similar control at every sample rate");
        }

        void testBehaviour (Report& r)
        {
            r.section ("Behaviour of the rider");
            constexpr double rate = 48000.0;
            RideOptions o;

            {   // Sibilance much brighter and louder than the vowel.
                auto clean = vowel (rate, 5.0, -24.0f), dirty = clean;
                for (size_t i = (size_t) (3.0 * rate); i < (size_t) (3.14 * rate); ++i) clean[i] = dirty[i] = dirty[i] * 0.02f;
                addNoise (dirty, rate, 3.0, 0.14, 7500.0, -17.0f);
                o.ride.targetDb = -20.0f;
                const auto a = ride (clean, rate, o), b = ride (dirty, rate, o);
                const float d = maxDifference (a.gains, b.gains);
                r.check (d < 0.7f, "A sibilant 7 dB louder than the vowel does not move the gain", "largest change " + f2 (d) + " dB");
            }
            {   // Plosive after a short closure.
                auto clean = vowel (rate, 5.0, -24.0f), dirty = clean;
                for (size_t i = (size_t) (2.9 * rate); i < (size_t) (3.04 * rate); ++i) clean[i] = dirty[i] = 0.0f;
                addNoise (dirty, rate, 2.99, 0.045, 90.0, -14.0f);
                const auto a = ride (clean, rate, o), b = ride (dirty, rate, o);
                const float d = maxDifference (a.gains, b.gains);
                r.check (d < 1.0f, "A plosive 10 dB louder than the vowel hardly moves the gain", "largest change " + f2 (d) + " dB");
            }
            {   // Room noise after the last word.
                auto x = vowel (rate, 3.0, -34.0f);
                x.resize ((size_t) (7.0 * rate), 0.0f);
                juce::Random rnd (4);
                for (auto& s : x) s += (rnd.nextFloat() * 2.0f - 1.0f) * 0.0012f;
                const auto a = ride (x, rate, o);
                const float during = a.gains[(size_t) (2.9 / hopSeconds)], atEnd = a.gains[(size_t) (3.02 / hopSeconds)];
                float later = -100.0f, highest = -100.0f;
                for (size_t i = (size_t) (3.02 / hopSeconds); i < a.gains.size(); ++i)
                {
                    highest = juce::jmax (highest, a.gains[i]);
                    if (i > (size_t) (4.8 / hopSeconds)) later = juce::jmax (later, a.gains[i]);
                }
                r.check (during > 5.0f && later < 0.1f, "Silence is not left boosted", "voice " + f1 (during) + " dB, 1.8 s later " + f1 (later) + " dB");
                r.check (highest <= atEnd + 0.3f, "The gain never rises on room noise", "rise " + f2 (highest - atEnd) + " dB");
            }
            {   // Spill from the headphones 34 dB under the voice, before it and between two phrases.
                auto x = vowel (rate, 16.0, -20.0f);       // more than half at full level, so that is the level measured
                const auto scale = [&x, rate] (double from, double to, float db)
                {
                    for (size_t i = (size_t) (from * rate); i < juce::jmin (x.size(), (size_t) (to * rate)); ++i)
                        x[i] *= juce::Decibels::decibelsToGain (db);
                };
                scale (0.0, 2.0, -34.0f);
                scale (6.0, 8.0, -34.0f);
                scale (8.0, 11.0, -12.0f);       // a softer phrase is voice and has to come up
                RideOptions p;
                p.ride.targetDb = measuredLevel (vowel (rate, 3.0, -20.0f), rate);
                for (const auto mode : { RideMode::perceptual, RideMode::ultra })
                    for (const bool analysed : { false, true })
                    {
                        p.ride.mode = mode;
                        const auto a = analysed ? rideAnalysed (x, rate, p) : ride (x, rate, p);
                        const auto most = [&a] (double from, double to)
                        {
                            float g = -100.0f;
                            for (size_t i = (size_t) (from / hopSeconds); i < juce::jmin (a.gains.size(), (size_t) (to / hopSeconds)); ++i)
                                g = juce::jmax (g, a.gains[i]);
                            return g;
                        };
                        const juce::String name (juce::String (mode == RideMode::ultra ? "ULTRA" : "PERCEPTUAL") + (analysed ? ", analyzed take" : ", live"));
                        const float before = most (0.3, 1.6), approach = most (1.6, 1.9), between = most (7.0, 7.5), soft = most (9.0, 10.8);
                        r.check (before < 1.0f && between < 1.0f, name + ": spill far below the voice is not boosted", "before " + f1 (before) + " dB, between phrases " + f1 (between) + " dB");
                        r.check (approach < 4.0f, name + ": the fader arrives at the first word without lifting the spill", f1 (approach) + " dB in the last 0.4 s");
                        r.check (soft > 5.0f, name + ": a phrase 12 dB softer comes up", f1 (soft) + " dB");
                    }
            }
            {   // Natural end of a word, 40 dB per second, a gap and another word. Starts at TARGET, so there is room to rise.
                const auto word = vowel (rate, 3.0, -20.0f);
                auto x = word;
                for (size_t i = (size_t) (2.0 * rate); i < x.size(); ++i)
                    x[i] *= (float) std::pow (10.0, -40.0 * ((double) i / rate - 2.0) / 20.0);
                x.resize (x.size() + (size_t) (0.7 * rate), 0.0f);
                x.insert (x.end(), word.begin(), word.end());
                RideOptions p;
                p.ride.targetDb = measuredLevel (word, rate);
                for (const auto mode : { RideMode::perceptual, RideMode::ultra })
                    for (const bool analysed : { false, true })
                    {
                        p.ride.mode = mode;
                        const auto a = analysed ? rideAnalysed (x, rate, p) : ride (x, rate, p);
                        // The gain that is heard with the sound of instant t is written one look-ahead later.
                        const auto at = [&a] (double t) { return a.gains[(size_t) ((t + 0.12) / hopSeconds)]; };
                        const float rise = at (2.6) - at (1.5);
                        const juce::String name (juce::String (mode == RideMode::ultra ? "ULTRA" : "PERCEPTUAL") + (analysed ? ", analyzed take" : ", live"));
                        const auto detail = "gain rises " + f1 (rise) + " dB while the voice falls 24 dB";
                        if (mode == RideMode::perceptual)  r.check (rise < 6.0f, name + ": the natural end of a word is not chased", detail);
                        else                               r.note (name + ": " + detail);
                    }
            }
            {   // Held note.
                const auto x = vowel (rate, 22.0, -26.0f, 220.0);
                const auto a = ride (x, rate, o);
                float lo = 100.0f, hi = -100.0f;
                for (size_t i = (size_t) (2.0 / hopSeconds); i < (size_t) (21.8 / hopSeconds); ++i) { lo = juce::jmin (lo, a.gains[i]); hi = juce::jmax (hi, a.gains[i]); }
                r.check (hi - lo < 0.4f && lo > 2.0f, "A 20 s note keeps the same gain", "variation " + f2 (hi - lo) + " dB at " + f1 (lo) + " dB");
            }
            for (const auto mode : { RideMode::perceptual, RideMode::ultra })
            {   // Limits and speed.
                const auto v = makeVoice (styles()[9], rate, 14.0, -22.0f, 8);
                RideOptions p;
                p.ride.mode = mode;
                p.ride.sensitivity = 1.0f;
                p.ride.maxBoostDb = 4.0f;
                p.ride.maxCutDb = 3.0f;
                p.ride.attackMs = 20.0f;
                p.ride.releaseMs = 80.0f;
                p.ride.targetDb = measuredLevel (v.audio, rate);
                const auto a = ride (v.audio, rate, p), b = rideAnalysed (v.audio, rate, p);
                const juce::String name (mode == RideMode::ultra ? "ULTRA: " : "PERCEPTUAL: ");
                r.check (largest (a.gains) <= 4.001f && smallest (a.gains) >= -3.001f, name + "live gain inside MAX BOOST and MAX CUT", f1 (smallest (a.gains)) + " to " + f1 (largest (a.gains)));
                r.check (largest (b.gains) <= 4.001f && smallest (b.gains) >= -3.001f, name + "analyzed gain inside MAX BOOST and MAX CUT", f1 (smallest (b.gains)) + " to " + f1 (largest (b.gains)));
                float slope = 0.0f;
                for (const auto* g : { &a.gains, &b.gains })
                    for (size_t i = 1; i < g->size(); ++i) slope = juce::jmax (slope, std::abs ((*g)[i] - (*g)[i - 1]));
                r.check (slope <= 1.501f, name + "no jumps in the gain", "largest step " + f2 (slope) + " dB in 5 ms");
            }
            {   // Sensitivity at zero is a straight wire.
                const auto v = makeVoice (styles()[9], rate, 6.0, -22.0f, 8);
                RideOptions p;
                p.ride.sensitivity = 0.0f;
                const auto a = ride (v.audio, rate, p);
                r.check (maxDifference (v.audio, a.audio) == 0.0f, "SENSITIVITY 0 %: the output is the input");
            }
        }

        /** What is left of the differences between words: standard deviation of the perceived level inside the vowels. */
        float wordDeviation (const Voice& v, const std::vector<float>& x, double rate)
        {
            SpectralAnalyzer spectral;
            PerceptualAnalyzer model;
            spectral.prepare (rate, 1);
            model.prepare (spectral.getNumBins(), spectral.getBinHz());
            HopFeatures f;
            const int hop = juce::roundToInt (rate * hopSeconds);
            double sum = 0, squares = 0;
            int count = 0, inside = 0;
            for (size_t i = 0; i < v.marks.size() && (i + 1) * (size_t) hop <= x.size(); ++i)
            {
                const float* data[] { x.data() + i * (size_t) hop };
                spectral.push (data, 1, 0, hop);
                spectral.analyse (f);
                inside = v.marks[i] == Mark::vowel ? inside + 1 : 0;
                if (inside >= 5)        // the analysis window holds nothing but vowel
                {
                    const double level = model.loudness (spectral.getPower());
                    sum += level;
                    squares += level * level;
                    ++count;
                }
            }
            const double mean = sum / juce::jmax (1, count);
            return (float) std::sqrt (juce::jmax (0.0, squares / juce::jmax (1, count) - mean * mean));
        }

        void testVoices (Report& r)
        {
            r.section ("Twelve synthetic voices: BS.1770 momentary loudness, p90-p10 in dB (standard deviation)");
            r.note (juce::String ("voice").paddedRight (' ', 24) + "input        PERC live    ULTRA live   PERC take    ULTRA take");
            constexpr double rate = 48000.0;
            double totals[5] {}, words[3] {};
            int worse = 0;
            const auto cell = [] (const Spread& s) { return (f1 (s.range) + " (" + f2 (s.deviation) + ")").paddedRight (' ', 13); };

            for (size_t i = 0; i < styles().size(); ++i)
            {
                const auto v = makeVoice (styles()[i], rate, 24.0, -20.0f, 100 + (int) i);
                const auto in = loudnessSpread (v.audio, v.audio, rate);
                juce::String line = juce::String (styles()[i].name).paddedRight (' ', 24) + cell (in);
                totals[0] += in.deviation;
                words[0] += wordDeviation (v, v.audio, rate);

                RideOptions o;
                o.ride.targetDb = measuredLevel (v.audio, rate);
                int column = 1;
                for (const bool analysed : { false, true })
                    for (const auto mode : { RideMode::perceptual, RideMode::ultra })
                    {
                        o.ride.mode = mode;
                        const auto out = analysed ? rideAnalysed (v.audio, rate, o) : ride (v.audio, rate, o);
                        const auto s = loudnessSpread (v.audio, out.audio, rate);
                        line << cell (s);
                        totals[column++] += s.deviation;
                        worse += s.deviation >= in.deviation;
                        if (analysed)
                            words[mode == RideMode::ultra ? 2 : 1] += wordDeviation (v, out.audio, rate);
                    }
                r.note (line);
            }
            juce::String mean ("Mean standard deviation: ");
            for (double t : totals) mean << f2 (t / (double) styles().size()) << "   ";
            r.note (mean);
            r.check (worse == 0, "Every voice ends more even than it started, in every mode", juce::String (worse) + " of 48 cases worse");
            r.check (totals[3] < totals[0] * 0.75, "PERCEPTUAL with an analyzed take removes at least a quarter of the variation", f1 (100.0 * totals[3] / totals[0]) + " % remains");
            for (double& w : words) w /= (double) styles().size();
            r.check (words[2] < words[1] && words[1] < words[0], "ULTRA RIDER leaves less difference between words than PERCEPTUAL",
                     "perceived level inside the vowels, standard deviation: input " + f2 (words[0]) + ", PERCEPTUAL " + f2 (words[1]) + ", ULTRA " + f2 (words[2]) + " dB");
        }

        void testTake (Report& r)
        {
            r.section ("ANALYZE");
            for (const double rate : { 44100.0, 48000.0, 96000.0 })
            {
                const auto v = makeVoice (styles()[3], rate, 10.0, -24.0f, 31);
                TakeAnalysis take;
                RideOptions o;
                o.take = &take;
                o.playing = true;
                take.arm();
                ride (v.audio, rate, o);
                const bool ok = take.finish (o.ride);
                const double expected = (double) v.audio.size() / rate;
                r.check (ok && take.getState() == TakeAnalysis::State::ready && std::abs (take.getEndSeconds() - take.getStartSeconds() - expected) < 0.35,
                         juce::String (rate, 0) + " Hz: the complete take is captured", f2 (take.getEndSeconds() - take.getStartSeconds()) + " s of " + f2 (expected) + " s");

                const auto out = ride (v.audio, rate, o);
                double error = 0;
                int count = 0;
                const double lag = out.latency / rate;
                for (size_t i = 40; i < (size_t) (expected / hopSeconds) - 40; ++i)
                {
                    // Point i is measured when hop i ends; the audio heard then entered the plug-in "lag" earlier.
                    const double heard = (double) (i + 1) * hopSeconds - lag;
                    float db = 0.0f;
                    if (heard > 0.1 && take.getCurveAt (heard + hopSeconds, db))
                    {
                        error = juce::jmax (error, (double) std::abs (db - out.gains[i]));
                        ++count;
                    }
                }
                r.check (count > 500 && error < 0.15, juce::String (rate, 0) + " Hz: playback applies exactly the analyzed curve", "largest error " + f2 (error) + " dB in " + juce::String (count) + " points");

                TakeAnalysis copy;
                const bool restored = copy.fromValueTree (take.toValueTree(), o.ride);
                double difference = 0;
                for (double t = 0.2; t < expected - 0.2; t += 0.01)
                {
                    float a = 0, b = 100;
                    take.getCurveAt (t, a);
                    copy.getCurveAt (t, b);
                    difference = juce::jmax (difference, (double) std::abs (a - b));
                }
                r.check (restored && difference < 0.02, juce::String (rate, 0) + " Hz: the saved take gives the same curve", "largest difference " + juce::String (difference, 4) + " dB");
            }

            TakeAnalysis take;
            RideOptions o;
            o.take = &take;
            o.playing = true;
            take.arm();
            ride (std::vector<float> (96000, 0.0f), 48000.0, o);
            r.check (! take.finish (o.ride) && take.getState() == TakeAnalysis::State::empty, "A pass without voice is reported and not used");

            juce::ValueTree broken ("TAKE");
            broken.setProperty ("version", 1, nullptr);
            broken.setProperty ("first", 100, nullptr);
            broken.setProperty ("count", 2000000000, nullptr);
            broken.setProperty ("data", "zzz", nullptr);
            r.check (! take.fromValueTree (broken, o.ride), "A damaged saved take is rejected");
        }
    }

    void runEngineTests (Report& r)
    {
        testPerceptualModel (r);
        testTransparency (r);
        testBlockSizes (r);
        testBehaviour (r);
        testTake (r);
        testVoices (r);
    }
}
