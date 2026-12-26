#include "Parameters.h"
#include "../DSP/Common.h"

namespace cray
{
    namespace
    {
        using Attributes = juce::AudioParameterFloatAttributes;

        enum class Sign { plain, plus, cut };

        float parse (const juce::String& s)
        {
            return s.replaceCharacter (',', '.').retainCharacters ("0123456789.-").getFloatValue();
        }

        /** Text of a value without its unit: hosts add the label themselves. */
        Attributes unit (const char* label, int decimals, Sign sign, bool automatable = true)
        {
            return Attributes()
                .withLabel (label)
                .withAutomatable (automatable)
                .withStringFromValueFunction ([decimals, sign] (float v, int)
                {
                    if (std::abs (v) < 0.5f * std::pow (10.0f, (float) -decimals))
                        v = 0.0f;
                    const auto number = decimals == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, decimals);
                    if (v > 0.0f && sign != Sign::plain)
                        return (sign == Sign::plus ? "+" : "-") + number;
                    return number;
                })
                .withValueFromStringFunction ([sign] (const juce::String& s) { return sign == Sign::cut ? std::abs (parse (s)) : parse (s); });
        }

        std::unique_ptr<juce::AudioParameterFloat> number (const char* id, const char* name, float lo, float hi, float step,
                                                           float def, const Attributes& attributes)
        {
            return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
                                                                juce::NormalisableRange<float> (lo, hi, step), def, attributes);
        }
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;

        layout.add (number (ids::riderGain,   "Rider Gain",  -gainLimitDb, gainLimitDb, 0.0f, 0.0f,  unit ("dB", 1, Sign::plus)));
        layout.add (number (ids::target,      "Target",      -40.0f, -8.0f,  0.1f, -20.0f, unit ("dB", 1, Sign::plain)));
        layout.add (number (ids::sensitivity, "Sensitivity",   0.0f, 100.0f, 1.0f,  90.0f, unit ("%", 0, Sign::plain)));
        layout.add (number (ids::maxBoost,    "Max Boost",     0.0f, gainLimitDb, 0.1f, 9.0f, unit ("dB", 1, Sign::plus)));
        layout.add (number (ids::maxCut,      "Max Cut",       0.0f, gainLimitDb, 0.1f, 9.0f, unit ("dB", 1, Sign::cut)));
        layout.add (number (ids::attack,      "Attack",       20.0f, 150.0f, 1.0f,  40.0f, unit ("ms", 0, Sign::plain)));
        layout.add (number (ids::release,     "Release",      80.0f, 600.0f, 1.0f, 120.0f, unit ("ms", 0, Sign::plain)));
        layout.add (number (ids::lookahead,   "Lookahead", minLookaheadMs, maxLookaheadMs, 1.0f, 120.0f, unit ("ms", 0, Sign::plain, false)));
        layout.add (number (ids::smoothing,   "Smoothing",    30.0f, 300.0f, 1.0f,  60.0f, unit ("ms", 0, Sign::plain)));

        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::mode, 1 }, "Mode",
                                                                  juce::StringArray { "Perceptual", "Ultra Rider" }, 0));
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::automation, 1 }, "Automation",
                                                                  juce::StringArray { "Live", "Write", "Read" }, 0,
                                                                  juce::AudioParameterChoiceAttributes().withAutomatable (false)));
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::bypass, 1 }, "Bypass", false));
        return layout;
    }
}
