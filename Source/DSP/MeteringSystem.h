#pragma once

#include "Common.h"
#include <array>

namespace cray
{
    /** One-way, lock-free channel from the audio thread to the interface. Everything shown on screen comes from here. */
    class MeteringSystem
    {
    public:
        static constexpr int historySize = 8192;            // about 40 s of 5 ms hops

        struct Point { float gainDb = 0.0f, levelDb = -100.0f; bool voice = false; };

        std::atomic<float> inputDb     { -100.0f };         // RMS level, 100 ms
        std::atomic<float> inputPeakDb { -100.0f };
        std::atomic<float> perceivedDb { -100.0f };
        std::atomic<float> outputDb    { -100.0f };
        std::atomic<float> gainDb      { 0.0f };            // gain on the audio leaving the plug-in now
        std::atomic<float> writeGainDb { 0.0f };            // value handed to the host in WRITE
        std::atomic<float> longTermDb  { -100.0f };
        std::atomic<float> heardSeconds { 0.0f };
        std::atomic<int>   sound       { 0 };
        std::atomic<bool>  usingCurve  { false };
        std::atomic<bool>  playing     { false };
        std::atomic<bool>  hasTimeline { false };
        std::atomic<double> songSeconds { 0.0 };            // song time of the audio leaving the plug-in
        std::atomic<std::uint32_t> blocks { 0 };            // proof that the host is still calling

        /** Audio thread. */
        void addPoint (float gain, float level, bool voice) noexcept
        {
            const auto i = written.load (std::memory_order_relaxed);
            auto& slot = history[i % historySize];
            slot.gain.store (gain, std::memory_order_relaxed);
            slot.level.store (level, std::memory_order_relaxed);
            slot.voice.store (voice, std::memory_order_relaxed);
            written.store (i + 1, std::memory_order_release);
        }

        /** Interface thread. */
        std::uint32_t getNumWritten() const noexcept   { return written.load (std::memory_order_acquire); }

        Point getPoint (std::uint32_t index) const noexcept
        {
            const auto& slot = history[index % historySize];
            return { slot.gain.load (std::memory_order_relaxed),
                     slot.level.load (std::memory_order_relaxed),
                     slot.voice.load (std::memory_order_relaxed) };
        }

        void reset() noexcept
        {
            for (auto* a : { &inputDb, &inputPeakDb, &perceivedDb, &outputDb, &longTermDb })
                a->store (-100.0f);
            gainDb = 0.0f;
            writeGainDb = 0.0f;
            heardSeconds = 0.0f;
            sound = 0;
            usingCurve = false;
            playing = false;
        }

    private:
        struct Slot { std::atomic<float> gain { 0.0f }, level { -100.0f }; std::atomic<bool> voice { false }; };
        std::array<Slot, historySize> history;
        std::atomic<std::uint32_t> written { 0 };
    };
}
