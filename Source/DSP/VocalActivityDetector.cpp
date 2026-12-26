#include "VocalActivityDetector.h"

namespace cray
{
    void VocalActivityDetector::reset() noexcept
    {
        noiseFloor = -70.0f;
        voiceRef = -30.0f;
        historyPos = plosiveHold = 0;
        for (auto& h : history)
            h = -100.0f;
    }

    SoundClass VocalActivityDetector::classify (const HopFeatures& f) noexcept
    {
        const float r = f.rmsDb;
        const bool voiced = f.periodicity > 0.55f && f.highRatio < 0.35f;

        // A held note is not background noise: the floor barely climbs while the sound is pitched.
        const float climb = (voiced ? 0.3f : 3.0f) * (float) hopSeconds;
        noiseFloor = r < noiseFloor ? juce::jmax (-90.0f, r) : juce::jmin (noiseFloor + climb, r);

        const float rise = r - history[historyPos];           // change over the last 30 ms
        history[historyPos] = r;
        historyPos = (historyPos + 1) % 6;

        if (voiced && r > voiceRef - 25.0f)
            voiceRef += (r - voiceRef) * (r > voiceRef ? 0.01f : 0.002f);

        const float gate = juce::jmax (noiseFloor + 9.0f, voiceRef - 32.0f, -65.0f);

        SoundClass c;
        if (r < gate)                                               c = SoundClass::silence;
        else if (f.highRatio > 0.45f && f.periodicity < 0.6f)       c = SoundClass::sibilance;
        else if (rise > 14.0f && f.periodicity < 0.55f)           { c = SoundClass::plosive; plosiveHold = 5; }
        else if (plosiveHold > 0 && f.periodicity < 0.55f)          c = SoundClass::plosive;
        else if (voiced)                                            c = SoundClass::voiced;
        else if (r < voiceRef - 11.0f)                              c = SoundClass::breath;
        else                                                        c = SoundClass::other;

        plosiveHold = juce::jmax (0, plosiveHold - 1);
        return c;
    }
}
