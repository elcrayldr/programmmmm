#include "GainDecisionEngine.h"

namespace cray
{
    void GainDecisionEngine::reset() noexcept
    {
        started = hasVoiceLevel = false;
        phraseLevel = wordLevel = 0.0f;
        longTerm = -60.0f;
        phraseEvidence = wordEvidence = held = silenceMs = heardMs = 0.0f;
        ending.reset();
    }

    float GainDecisionEngine::decide (float level, SoundClass sound, const RideSettings& s) noexcept
    {
        const bool  perceptual = s.mode == RideMode::perceptual;
        const float phraseMs = s.smoothingMs * (perceptual ? 7.0f : 5.0f);
        const float wordMs   = s.smoothingMs * (perceptual ? 1.15f : 1.0f);

        float w = confidenceOf (sound);

        // Usual level of the voice: rises in 200 ms and falls slowly, so the background never becomes the reference.
        // Before any voice is heard, TARGET says where to expect it.
        if (! hasVoiceLevel)
        {
            hasVoiceLevel = true;
            voiceLevel = s.targetDb - 6.0f;
        }
        if (w > 0.0f)
        {
            if (level > voiceLevel)   voiceLevel += (level - voiceLevel) * 0.025f * w;
            else                      voiceLevel -= (started ? 0.5f : 1.5f) * (float) hopSeconds;
            w *= trustAgainstBackground (voiceLevel - level);
        }

        // The natural fall of a word ending is expression, not a level problem: do not chase it.
        if (ending.process (level, w > 0.0f) || (started && level < wordLevel - 9.0f))
            w *= WordEnding::trust;

        if (w > 0.0f)
        {
            if (! started)
            {
                started = true;
                phraseLevel = wordLevel = longTerm = level;
            }

            // Averages weighted by confidence. With little evidence they move fast, so a new phrase is caught early.
            phraseEvidence = juce::jmin (phraseEvidence + w * hopMs, phraseMs);
            wordEvidence   = juce::jmin (wordEvidence   + w * hopMs, wordMs);
            phraseLevel += (level - phraseLevel) * juce::jmin (1.0f, w * hopMs / juce::jmax (phraseEvidence, 40.0f));
            wordLevel   += (level - wordLevel)   * juce::jmin (1.0f, w * hopMs / juce::jmax (wordEvidence, 25.0f));

            heardMs   = juce::jmin (heardMs + w * hopMs, 6000.0f);
            longTerm += (level - longTerm) * juce::jmin (1.0f, w * hopMs / juce::jmax (heardMs, 100.0f));
            silenceMs = 0.0f;

            const auto  k    = ModeWeights::of (s.mode);
            const float want = k.phrase * (s.targetDb - phraseLevel) + k.word * (phraseLevel - wordLevel);

            // Hysteresis: the fader rests until the correction is worth making.
            const float dead = juce::jmap (juce::jlimit (0.0f, 1.0f, s.sensitivity), 1.5f, 0.4f);
            if (want > held + dead)        held = want - dead;
            else if (want < held - dead)   held = want + dead;
        }
        else
        {
            silenceMs += hopMs;
            if (silenceMs > 250.0f)
            {
                phraseEvidence = juce::jmin (phraseEvidence, 150.0f);
                wordEvidence   = juce::jmin (wordEvidence, 30.0f);
            }
        }

        float out = juce::jlimit (-juce::jmin (gainLimitDb, s.maxCutDb), juce::jmin (gainLimitDb, s.maxBoostDb), held * s.sensitivity);

        // In a long gap there is only room noise and spill: never leave it boosted.
        if (silenceMs > 600.0f)
            out = juce::jmin (out, 0.0f);

        return out;
    }

    float GainSmoothing::process (float wanted, float attackMs, float releaseMs) noexcept
    {
        constexpr float maxStep = maxSlopeDbPerSecond * (float) hopSeconds;
        const float step = (wanted - gain) * onePole (wanted < gain ? attackMs : releaseMs);
        gain += juce::jlimit (-maxStep, maxStep, step);
        return gain;
    }
}
