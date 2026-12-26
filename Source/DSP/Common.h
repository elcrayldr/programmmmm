#pragma once

#include <juce_core/juce_core.h>
#include <cmath>
#include <cstdint>
#include <vector>

namespace cray
{
    /** What the detector hears in one 5 ms hop. The numeric values are saved in the project state: do not reorder. */
    enum class SoundClass : std::uint8_t { silence = 0, breath, sibilance, plosive, voiced, other };

    enum class RideMode       { perceptual = 0, ultra };
    enum class AutomationMode { live = 0, write, read };

    /** All decisions are taken on a fixed 5 ms grid, whatever the sample rate or buffer size. */
    inline constexpr double hopSeconds = 0.005;
    inline constexpr float  hopMs      = 5.0f;

    /** Hard limits of the plug-in, not design suggestions: the gain can never leave this range. */
    inline constexpr float  gainLimitDb = 12.0f;

    inline constexpr float  minLookaheadMs = 5.0f;
    inline constexpr float  maxLookaheadMs = 200.0f;

    /** How much each class is trusted as evidence of "how loud the voice is". */
    inline float confidenceOf (SoundClass c) noexcept
    {
        switch (c)
        {
            case SoundClass::voiced: return 1.0f;
            case SoundClass::other:  return 0.35f;
            case SoundClass::silence:
            case SoundClass::breath:
            case SoundClass::sibilance:
            case SoundClass::plosive:
            default:                 return 0.0f;
        }
    }

    inline float onePole (float ms) noexcept        { return 1.0f - std::exp (-hopMs / juce::jmax (0.1f, ms)); }
    inline float dbToGain (float db) noexcept       { return std::pow (10.0f, db * 0.05f); }

    /** Features of one hop. */
    struct HopFeatures
    {
        float rmsDb       = -140.0f;   // plain level, used only by the activity detector
        float loudDb      = -140.0f;   // perceived level
        float highRatio   = 0.0f;      // share of energy above 4.5 kHz
        float lowRatio    = 0.0f;      // share of energy below 150 Hz
        float periodicity = 0.0f;      // 0 noise .. 1 pitched
    };
}
