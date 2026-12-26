#pragma once

#include "../Source/DSP/Common.h"

namespace lab
{
    /** Test voices made from scratch: a pulse source through three moving formants, with fricatives, plosives and breaths.
        They are not a substitute for real takes; they give exact, repeatable conditions with a known correct answer. */
    struct VoiceStyle
    {
        const char* name;
        float pitchHz;              // mean pitch
        float syllablesPerSecond;
        float phraseSpreadDb;       // level difference between phrases
        float wordSpreadDb;         // level difference between words
        float brightness;           // 0 soft .. 1 pressed
        float breathDb;             // breath level relative to the voice
        float vibratoCents;
        bool  plosives;
    };

    const std::vector<VoiceStyle>& styles();

    enum class Mark : std::uint8_t { gap, breath, fricative, plosive, vowel, tail };

    struct Voice
    {
        std::vector<float> audio;
        std::vector<Mark>  marks;           // one per 5 ms
        std::vector<std::pair<int, int>> phrases;   // first and last hop of each phrase
        double sampleRate = 48000.0;
    };

    Voice makeVoice (const VoiceStyle&, double sampleRate, double seconds, float levelDb, int seed);

    /** ITU-R BS.1770 momentary loudness (400 ms) every 50 ms. Independent from the engine's own model. */
    std::vector<float> momentaryLoudness (const std::vector<float>&, double sampleRate);

    struct Spread { float range = 0.0f, deviation = 0.0f, median = 0.0f; };      // p90-p10, standard deviation

    /** Spread of the loudness of the parts that sound, chosen on the reference signal. */
    Spread loudnessSpread (const std::vector<float>& reference, const std::vector<float>& signal, double sampleRate);

    bool writeWav (const juce::File&, const std::vector<float>&, double sampleRate);
}
