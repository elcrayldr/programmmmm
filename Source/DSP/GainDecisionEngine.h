#pragma once

#include "Common.h"

namespace cray
{
    /** The user's settings, in the units the engine works with. */
    struct RideSettings
    {
        float targetDb    = -20.0f;
        float sensitivity = 0.9f;      // 0..1, share of the computed correction that is applied
        float maxBoostDb  = 9.0f;
        float maxCutDb    = 9.0f;
        float attackMs    = 40.0f;     // speed of the fader going down
        float releaseMs   = 120.0f;    // speed of the fader going up
        float smoothingMs = 60.0f;     // size of the detail the rider follows
        RideMode mode     = RideMode::perceptual;

        bool operator== (const RideSettings& o) const noexcept
        {
            return targetDb == o.targetDb && sensitivity == o.sensitivity && maxBoostDb == o.maxBoostDb
                && maxCutDb == o.maxCutDb && attackMs == o.attackMs && releaseMs == o.releaseMs
                && smoothingMs == o.smoothingMs && mode == o.mode;
        }
        bool operator!= (const RideSettings& o) const noexcept   { return ! operator== (o); }
    };

    /** How strongly each mode corrects whole phrases and the words inside them. */
    struct ModeWeights
    {
        float phrase, word;
        static ModeWeights of (RideMode m) noexcept
        {
            return m == RideMode::perceptual ? ModeWeights { 0.90f, 0.45f } : ModeWeights { 1.00f, 0.82f };
        }
    };

    /** Spill from the headphones, hum and room noise can pass for a very quiet voice. A sound counts in full while it is
        less than 18 dB under the usual level of the voice, and nothing at all from 24 dB: no fader would lift it. */
    inline float trustAgainstBackground (float dbUnderTheVoice) noexcept
    {
        return juce::jlimit (0.0f, 1.0f, (24.0f - dbUnderTheVoice) / 6.0f);
    }

    /** Recognises the natural fall at the end of a word, which is expression and must not be turned back up.
        A sound is an ending while it is 8 dB under the recent peak of the word. The memory of that peak falls 12 dB per
        second, so a phrase that is really softer is corrected soon, and it is forgotten after a gap of 60 ms. */
    class WordEnding
    {
    public:
        /** How much an ending still counts as evidence of the level of the voice. */
        static constexpr float trust = 0.03f;

        void reset() noexcept   { peak = -200.0f; gapMs = 0.0f; }

        bool process (float levelDb, bool voice) noexcept
        {
            peak -= 12.0f * (float) hopSeconds;
            if (! voice)
            {
                gapMs += hopMs;
                if (gapMs > 60.0f)
                    peak = -200.0f;
                return false;
            }

            gapMs = 0.0f;
            const bool ending = levelDb < peak - 8.0f;
            peak = juce::jmax (peak, levelDb);
            return ending;
        }

    private:
        float peak = -200.0f, gapMs = 0.0f;
    };

    /** Causal decision: which gain the voice needs now, before the movement of the fader is shaped. */
    class GainDecisionEngine
    {
    public:
        void reset() noexcept;

        /** levelDb is the short-term perceived level. Returns the wanted gain in dB. */
        float decide (float levelDb, SoundClass sound, const RideSettings& s) noexcept;

        /** Slow average of the voice level, used by MATCH TARGET when there is no analysed take. */
        float getLongTermLevelDb() const noexcept   { return longTerm; }
        bool  hasHeardVoice() const noexcept        { return started; }
        float getHeardSeconds() const noexcept      { return heardMs * 0.001f; }

    private:
        bool  started = false;
        float phraseLevel = 0.0f, wordLevel = 0.0f, longTerm = -60.0f;
        float phraseEvidence = 0.0f, wordEvidence = 0.0f;       // ms of trusted voice behind each average
        float held = 0.0f, silenceMs = 0.0f, heardMs = 0.0f;
        float voiceLevel = 0.0f;                                // reference to tell the voice from the background
        bool  hasVoiceLevel = false;
        WordEnding ending;
    };

    /** Shape of the fader movement: one attack/release stage and a limit on its speed. */
    class GainSmoothing
    {
    public:
        static constexpr float maxSlopeDbPerSecond = 60.0f;

        void  reset (float db = 0.0f) noexcept   { gain = db; }
        float process (float wantedDb, float attackMs, float releaseMs) noexcept;

    private:
        float gain = 0.0f;
    };
}
