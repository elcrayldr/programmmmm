#include "RiderEngine.h"

namespace cray
{
    void RiderEngine::prepare (double newSampleRate, int numChannels, int lookaheadSamples)
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        channels   = juce::jmax (1, numChannels);

        spectral.prepare (sampleRate, channels);
        perceptual.prepare (spectral.getNumBins(), spectral.getBinHz());

        maxDelay = (int) std::ceil (sampleRate * maxLookaheadMs * 0.001) + 1;
        int size = 1;
        while (size < maxDelay + 64)
            size <<= 1;
        delayMask = size - 1;
        delay.assign ((size_t) channels, std::vector<float> ((size_t) size, 0.0f));

        fadeLength = juce::jmax (1, (int) (0.01 * sampleRate));
        setLookahead (lookaheadSamples);
        reset();
    }

    void RiderEngine::reset() noexcept
    {
        spectral.reset();
        perceptual.reset();
        activity.reset();
        decision.reset();
        smoothing.reset();

        for (auto& d : delay)
            std::fill (d.begin(), d.end(), 0.0f);
        writePos = 0;
        currentDelay = previousDelay = wantedDelay.load();
        fadeLeft = 0;

        hopRemainder = 0.0;
        hopLeft = nextHopLength();

        gain = gainEnd = 1.0f;
        gainStep = gainDb = 0.0f;
        hopPos = 0;
        hostRamp = hostRampStep = 0.0f;
        hostRampLeft = 0;
        lastHostGain = 1000.0f;

        inputPower = outputPower = blockIn = blockOut = 0.0;
        peak = peakHold = 0.0f;
        levelPos = 0;
        for (auto& l : levels)  l = -100.0f;
        for (auto& v : voices)  v = false;
    }

    int RiderEngine::nextHopLength() noexcept
    {
        // 5 ms is not a whole number of samples at 44.1 kHz: carry the remainder so the grid never drifts.
        hopRemainder += sampleRate * hopSeconds;
        hopLength = juce::jmax (1, (int) hopRemainder);
        hopRemainder -= hopLength;
        return hopLength;
    }

    void RiderEngine::process (juce::AudioBuffer<float>& buffer, const BlockSettings& settings, const Transport& transport,
                               TakeAnalysis& take, MeteringSystem& meters) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = juce::jmin (channels, buffer.getNumChannels());
        if (numSamples == 0 || numChannels == 0)
            return;

        TakeAnalysis::AudioAccess access (take);

        if (fadeLeft == 0 && wantedDelay.load (std::memory_order_relaxed) != currentDelay)
        {
            previousDelay = currentDelay;
            currentDelay = wantedDelay.load (std::memory_order_relaxed);
            fadeLeft = fadeLength;
        }

        auto* const* data = buffer.getArrayOfWritePointers();
        int done = 0;

        while (done < numSamples)
        {
            const int todo = juce::jmin (numSamples - done, hopLeft);
            spectral.push (data, numChannels, done, todo);

            for (int c = 0; c < numChannels; ++c)
            {
                float* io = data[c] + done;
                float* line = delay[(size_t) c].data();
                double in2 = 0.0, out2 = 0.0;

                for (int i = 0; i < todo; ++i)
                {
                    const int w = writePos + i;
                    const float x = io[i];
                    line[w & delayMask] = x;

                    float y = line[(w - currentDelay) & delayMask];
                    if (i < fadeLeft)
                    {
                        const float old = line[(w - previousDelay) & delayMask];
                        y += (old - y) * ((float) (fadeLeft - i) / (float) fadeLength);
                    }
                    y *= gain + gainStep * (float) (hopPos + i);
                    io[i] = y;

                    in2  += (double) x * x;
                    out2 += (double) y * y;
                    peak  = juce::jmax (peak, std::abs (x));
                }

                blockIn  += in2 / numChannels;
                blockOut += out2 / numChannels;
            }

            hopPos += todo;
            fadeLeft = juce::jmax (0, fadeLeft - todo);
            writePos = (writePos + todo) & delayMask;
            hopLeft -= todo;
            done += todo;

            if (hopLeft == 0)
                finishHop (settings, transport, done, numSamples, access, meters);
        }

        meters.playing.store (transport.playing, std::memory_order_relaxed);
        meters.hasTimeline.store (transport.hasTimeline, std::memory_order_relaxed);
        meters.songSeconds.store ((double) (transport.samples + numSamples - currentDelay) / sampleRate, std::memory_order_relaxed);
        meters.blocks.fetch_add (1, std::memory_order_release);
    }

    void RiderEngine::finishHop (const BlockSettings& settings, const Transport& transport, int samplesIntoBlock, int blockSize,
                                 TakeAnalysis::AudioAccess& take, MeteringSystem& meters) noexcept
    {
        const int finishedLength = hopLength;

        // 1. What is being sung in the hop that has just entered the plug-in.
        HopFeatures f;
        spectral.analyse (f);
        f.loudDb = perceptual.loudness (spectral.getPower());
        const SoundClass sound = activity.classify (f);
        const float level = perceptual.integrate (f.loudDb, sound == SoundClass::sibilance || sound == SoundClass::plosive);

        // 2. Gain the voice needs, decided live.
        const auto& ride = settings.ride;
        const float wanted = decision.decide (level, sound, ride);
        const float liveDb = smoothing.process (wanted, ride.attackMs, ride.releaseMs);

        // 3. Song time of this instant, for the analysed take.
        hopLeft = nextHopLength();
        const bool onTimeline = transport.playing && transport.hasTimeline;
        const double now = (double) (transport.samples + samplesIntoBlock) / sampleRate;
        if (onTimeline)
            take.capture (now, level, sound);

        // 4. Where the gain comes from: the host, the analysed curve or the live decision.
        float riderDb = liveDb, writeDb = liveDb;
        bool usingCurve = false;

        if (settings.automation == AutomationMode::read)
        {
            // The host sends a new value about every 40 ms. Join the values with straight lines.
            if (settings.hostGainDb != lastHostGain)
            {
                const int hops = juce::jmax (8, (int) std::ceil (blockSize / (sampleRate * hopSeconds)));
                hostRampLeft = lastHostGain > 900.0f ? 1 : hops;
                hostRampStep = (settings.hostGainDb - hostRamp) / (float) hostRampLeft;
                lastHostGain = settings.hostGainDb;
            }
            if (hostRampLeft > 0)
                hostRamp = --hostRampLeft == 0 ? settings.hostGainDb : hostRamp + hostRampStep;
            riderDb = writeDb = hostRamp;
        }
        else
        {
            lastHostGain = 1000.0f;
            hostRamp = gainDb;
            hostRampLeft = 0;

            if (onTimeline)
            {
                const double heard = now + hopLeft / sampleRate - currentDelay / sampleRate;
                float curveDb = 0.0f;
                if (take.gainAt (heard, curveDb))
                {
                    usingCurve = true;
                    riderDb = writeDb = curveDb;
                    take.gainAt (heard + writeLeadSeconds, writeDb);
                }
                else if (! take.couldReadCurve())
                {
                    riderDb = writeDb = gainDb;     // the curve is being replaced right now: hold for one hop
                }
            }
        }

        riderDb = juce::jlimit (-gainLimitDb, gainLimitDb, riderDb);
        writeDb = juce::jlimit (-gainLimitDb, gainLimitDb, writeDb);

        // 5. One gain, joined with straight segments.
        const float goal = settings.bypass ? 0.0f : riderDb;
        gainDb += juce::jlimit (-maxHopStepDb, maxHopStepDb, goal - gainDb);
        gain     = gainEnd;
        gainEnd  = gainDb == 0.0f ? 1.0f : dbToGain (gainDb);      // exactly 1 at 0 dB, so it is bit-transparent
        gainStep = (gainEnd - gain) / (float) hopLeft;
        hopPos   = 0;

        // 6. Meters.
        const double meterSpeed = onePole (100.0f);
        inputPower  += (blockIn / finishedLength - inputPower) * meterSpeed;
        outputPower += (blockOut / finishedLength - outputPower) * meterSpeed;
        peakHold = juce::jmax (peak, peakHold * 0.985f);
        blockIn = blockOut = 0.0;
        peak = 0.0f;

        const auto toDb = [] (double p) { return (float) (10.0 * std::log10 (p + 1.0e-10)); };
        const bool voice = sound == SoundClass::voiced || sound == SoundClass::other;
        levels[levelPos] = level;
        voices[levelPos] = voice;
        const int hopsBack = juce::jlimit (0, levelRing - 1, juce::roundToInt (currentDelay / (sampleRate * hopSeconds)));
        const int heardPos = (levelPos - hopsBack + levelRing) % levelRing;
        levelPos = (levelPos + 1) % levelRing;

        meters.inputDb.store (toDb (inputPower), std::memory_order_relaxed);
        meters.outputDb.store (toDb (outputPower), std::memory_order_relaxed);
        meters.inputPeakDb.store (juce::jmax (-100.0f, 20.0f * std::log10 (peakHold + 1.0e-5f)), std::memory_order_relaxed);
        meters.perceivedDb.store (juce::jmax (-100.0f, level), std::memory_order_relaxed);
        meters.gainDb.store (gainDb, std::memory_order_relaxed);
        meters.writeGainDb.store (writeDb, std::memory_order_relaxed);
        meters.longTermDb.store (decision.hasHeardVoice() ? decision.getLongTermLevelDb() : -100.0f, std::memory_order_relaxed);
        meters.heardSeconds.store (decision.getHeardSeconds(), std::memory_order_relaxed);
        meters.sound.store ((int) sound, std::memory_order_relaxed);
        meters.usingCurve.store (usingCurve, std::memory_order_relaxed);
        meters.addPoint (gainDb, juce::jmax (-100.0f, levels[heardPos]), voices[heardPos]);
    }
}
