#pragma once

#include "Common.h"

namespace cray
{
    /** Labels each hop as voice, sibilance, plosive, breath, silence or other.
        Only voice (and, much less, "other") may move the gain. */
    class VocalActivityDetector
    {
    public:
        void reset() noexcept;
        SoundClass classify (const HopFeatures& f) noexcept;

        float getNoiseFloorDb() const noexcept      { return noiseFloor; }
        float getVoiceReferenceDb() const noexcept  { return voiceRef; }

    private:
        float noiseFloor = -70.0f;      // follows drops at once, climbs slowly
        float voiceRef   = -30.0f;      // running level of voiced sound
        float history[6] {};
        int   historyPos = 0, plosiveHold = 0;
    };
}
