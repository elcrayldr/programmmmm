#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace cray::ids
{
    // The order below is the order the host sees. Identifiers are saved in projects: never rename them.
    inline constexpr const char* riderGain   = "riderGain";
    inline constexpr const char* target      = "target";
    inline constexpr const char* sensitivity = "sensitivity";
    inline constexpr const char* maxBoost    = "maxBoost";
    inline constexpr const char* maxCut      = "maxCut";
    inline constexpr const char* attack      = "attack";
    inline constexpr const char* release     = "release";
    inline constexpr const char* lookahead   = "lookahead";
    inline constexpr const char* smoothing   = "smoothing";
    inline constexpr const char* mode        = "mode";
    inline constexpr const char* automation  = "automation";
    inline constexpr const char* bypass      = "bypass";

    /** What a preset stores. TARGET depends on the recording, so presets leave it alone. */
    inline constexpr const char* presetIds[] { sensitivity, maxBoost, maxCut, attack, release, lookahead, smoothing, mode };

    /** What A/B compares. LOOKAHEAD is left out because changing the latency interrupts the host. */
    inline constexpr const char* compareIds[] { target, sensitivity, maxBoost, maxCut, attack, release, smoothing, mode };

    /** What RESET returns to its default value. */
    inline constexpr const char* resetIds[] { target, sensitivity, maxBoost, maxCut, attack, release, lookahead, smoothing, mode, riderGain };
}

namespace cray
{
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    /** Moves a parameter the way a hand on the control would, so the host sees and can undo it. */
    inline void moveParameter (juce::AudioProcessorValueTreeState& state, const char* id, float plainValue)
    {
        if (auto* p = state.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
            p->endChangeGesture();
        }
    }
}
