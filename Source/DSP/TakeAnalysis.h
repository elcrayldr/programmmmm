#pragma once

#include "Common.h"
#include "GainDecisionEngine.h"
#include <juce_data_structures/juce_data_structures.h>

namespace cray
{
    /** ANALYZE: remembers what the detector heard at every point of the song during one playback pass and
        computes a complete gain curve from it, looking at both sides of each word.

        Audio is never stored: only the perceived level and the sound class of each 5 ms cell.

        Threads: the message thread owns everything. The audio thread only enters through AudioAccess, which
        uses try-locks, so it can miss one hop but can never wait. */
    class TakeAnalysis
    {
    public:
        enum class State { empty = 0, armed, capturing, ready };

        static constexpr int maxCells = 30 * 60 * 200;      // 30 minutes of song

        //==============================================================================  message thread
        void arm();
        void disarm();                      // leaves a capture without using it
        bool finish (const RideSettings&);  // false if there was no voice in the pass
        void clear();
        void rebuild (const RideSettings&);

        State  getState() const noexcept            { return state.load (std::memory_order_acquire); }
        double getCapturedSeconds() const noexcept  { return captured.load (std::memory_order_relaxed) * hopSeconds; }
        bool   hasCurve() const noexcept            { return ! curve.empty(); }
        double getStartSeconds() const noexcept     { return curveStart * hopSeconds; }
        double getEndSeconds() const noexcept       { return (curveStart + (double) curve.size()) * hopSeconds; }

        /** Curve value for the interface. Same numbers the audio thread uses. */
        bool   getCurveAt (double songSeconds, float& db) const noexcept   { return sample (curve, curveStart, songSeconds, db); }

        /** Median perceived level of the voiced cells. */
        bool   getMeasuredLevel (float& db) const;

        juce::ValueTree toValueTree() const;
        bool   fromValueTree (const juce::ValueTree&, const RideSettings&);

        //==============================================================================  audio thread
        class AudioAccess
        {
        public:
            explicit AudioAccess (TakeAnalysis& t) noexcept
                : owner (t), cellLock (t.cellGuard), curveLock (t.curveGuard) {}

            /** Stores the hop that ends at the given song time. */
            void capture (double songSeconds, float levelDb, SoundClass sound) noexcept;

            /** Gain of the curve for the audio that sits at the given song time. False outside the analysed zone. */
            bool gainAt (double songSeconds, float& db) const noexcept
            {
                return curveLock.isLocked() && sample (owner.curve, owner.curveStart, songSeconds, db);
            }

            bool couldReadCurve() const noexcept   { return curveLock.isLocked(); }

        private:
            TakeAnalysis& owner;
            const juce::SpinLock::ScopedTryLockType cellLock, curveLock;
        };

    private:
        struct Cell
        {
            float level = 0.0f;
            std::uint8_t sound = 0, valid = 0;
        };

        /** The analysis window and the integration of loudness run late; the curve is read this much ahead. */
        static constexpr double detectorDelayCells = 6.0;

        static bool sample (const std::vector<float>&, int start, double songSeconds, float& db) noexcept;
        std::vector<float> computeCurve (const std::vector<Cell>&, const RideSettings&) const;
        std::vector<Cell>  copyUsedCells (int& first) const;
        static bool voiceLevelOf (const std::vector<Cell>&, float& db);

        std::atomic<State> state { State::empty };
        std::atomic<int>   captured { 0 };

        std::vector<Cell>  cells;           // guarded by cellGuard while a capture is possible
        std::vector<float> curve;           // guarded by curveGuard
        int curveStart = 0;

        mutable juce::SpinLock cellGuard, curveGuard;
        mutable juce::CriticalSection saveGuard;     // getStateInformation can come from another thread
    };
}
