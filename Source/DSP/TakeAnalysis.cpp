#include "TakeAnalysis.h"

#include <algorithm>

namespace cray
{
    namespace
    {
        /** Gaussian-like smoothing made of three box averages: the cost does not depend on the width.
            Values outside the vector count as zero, so callers divide by the smoothed weights. */
        void blur (std::vector<double>& v, double sigmaCells)
        {
            const int n = (int) v.size();
            const int half = juce::jmax (0, ((int) std::lround (std::sqrt (4.0 * sigmaCells * sigmaCells + 1.0)) | 1) / 2);
            if (n == 0 || half == 0)
                return;

            std::vector<double> sum ((size_t) n + 1, 0.0);
            const double scale = 1.0 / (2 * half + 1);
            for (int pass = 0; pass < 3; ++pass)
            {
                for (int i = 0; i < n; ++i)
                    sum[(size_t) i + 1] = sum[(size_t) i] + v[(size_t) i];
                for (int i = 0; i < n; ++i)
                    v[(size_t) i] = (sum[(size_t) juce::jmin (n, i + half + 1)] - sum[(size_t) juce::jmax (0, i - half)]) * scale;
            }
        }
    }

    //==============================================================================
    void TakeAnalysis::arm()
    {
        if (cells.empty())
        {
            std::vector<Cell> fresh ((size_t) maxCells);
            const juce::ScopedLock sl (saveGuard);
            const juce::SpinLock::ScopedLockType lock (cellGuard);
            cells.swap (fresh);
        }

        captured = 0;
        state.store (State::armed, std::memory_order_release);
    }

    void TakeAnalysis::disarm()
    {
        state.store (hasCurve() ? State::ready : State::empty, std::memory_order_release);
    }

    void TakeAnalysis::clear()
    {
        state.store (State::empty, std::memory_order_release);
        captured = 0;

        std::vector<Cell> oldCells;
        std::vector<float> oldCurve;
        {
            const juce::ScopedLock sl (saveGuard);
            {
                const juce::SpinLock::ScopedLockType lock (cellGuard);
                cells.swap (oldCells);
            }
            const juce::SpinLock::ScopedLockType lock (curveGuard);
            curve.swap (oldCurve);
            curveStart = 0;
        }
    }

    bool TakeAnalysis::finish (const RideSettings& s)
    {
        state.store (State::ready, std::memory_order_release);

        float level = 0.0f;
        if (! getMeasuredLevel (level))
        {
            if (hasCurve())   disarm();
            else              clear();
            return false;
        }

        rebuild (s);
        return true;
    }

    std::vector<TakeAnalysis::Cell> TakeAnalysis::copyUsedCells (int& first) const
    {
        const juce::ScopedLock sl (saveGuard);
        std::vector<Cell> copy;
        first = 0;

        // Only the message thread resizes the vector, so its size can be read here. The copy is made in
        // short pieces: the audio thread never finds the lock taken for longer than a few microseconds.
        const int total = (int) cells.size();
        copy.resize ((size_t) total);
        constexpr int piece = 4096;
        for (int i = 0; i < total; i += piece)
        {
            const juce::SpinLock::ScopedLockType lock (cellGuard);
            std::copy_n (cells.begin() + i, juce::jmin (piece, total - i), copy.begin() + i);
        }

        const auto used = [] (const Cell& c) { return c.valid != 0; };
        const auto begin = std::find_if (copy.begin(), copy.end(), used);
        if (begin == copy.end())
            return {};

        const auto end = std::find_if (copy.rbegin(), copy.rend(), used).base();
        first = (int) std::distance (copy.begin(), begin);
        return { begin, end };
    }

    bool TakeAnalysis::getMeasuredLevel (float& db) const
    {
        int first = 0;
        return voiceLevelOf (copyUsedCells (first), db);
    }

    bool TakeAnalysis::voiceLevelOf (const std::vector<Cell>& used, float& db)
    {
        std::vector<float> levels;
        levels.reserve (used.size());
        for (const auto& c : used)
            if (c.valid != 0 && (SoundClass) c.sound == SoundClass::voiced)
                levels.push_back (c.level);

        if (levels.size() < 60)      // less than 0.3 s of voice is not a take
            return false;

        const auto mid = levels.begin() + (std::ptrdiff_t) (levels.size() / 2);
        std::nth_element (levels.begin(), mid, levels.end());
        db = *mid;
        return true;
    }

    void TakeAnalysis::rebuild (const RideSettings& s)
    {
        int first = 0;
        const auto used = copyUsedCells (first);
        if (used.empty())
            return;

        auto fresh = computeCurve (used, s);
        const juce::ScopedLock sl (saveGuard);
        const juce::SpinLock::ScopedLockType lock (curveGuard);
        curve.swap (fresh);
        curveStart = first;
    }

    std::vector<float> TakeAnalysis::computeCurve (const std::vector<Cell>& used, const RideSettings& s) const
    {
        const size_t n = used.size();
        std::vector<double> weight (n);
        WordEnding ending;
        float voice = -200.0f;
        voiceLevelOf (used, voice);

        for (size_t i = 0; i < n; ++i)
        {
            weight[i] = used[i].valid != 0 ? (double) (confidenceOf ((SoundClass) used[i].sound) * trustAgainstBackground (voice - used[i].level)) : 0.0;
            if (ending.process (used[i].level, weight[i] > 0.0))        // expression, not evidence
                weight[i] *= WordEnding::trust;
        }

        const bool   perceptual  = s.mode == RideMode::perceptual;
        const double detail      = juce::jlimit (0.5, 5.0, s.smoothingMs / 60.0);
        const double phraseSigma = (perceptual ? 700.0 : 450.0) * std::sqrt (detail) / hopMs;
        const double wordSigma   = (perceptual ? 130.0 : 80.0) * detail / hopMs;

        std::vector<double> phraseW (weight), wordW (weight), phraseL (n), wordL (n);
        for (size_t i = 0; i < n; ++i)
            phraseL[i] = wordL[i] = weight[i] * used[i].level;

        blur (phraseW, phraseSigma);
        blur (phraseL, phraseSigma);
        blur (wordW, wordSigma);
        blur (wordL, wordSigma);

        const auto   k   = ModeWeights::of (s.mode);
        const double top = juce::jmin (gainLimitDb, s.maxBoostDb), bottom = -juce::jmin (gainLimitDb, s.maxCutDb);

        // Gain where there is enough voice around; word endings and gaps are filled in afterwards.
        const double enough = 0.25 / juce::jmax (1.0, detail);
        std::vector<double> gain (n, 0.0);
        std::vector<char> known (n, 0);
        for (size_t i = 0; i < n; ++i)
        {
            if (wordW[i] <= enough)
                continue;
            const double lp = phraseL[i] / juce::jmax (1.0e-9, phraseW[i]);
            const double lw = wordL[i] / juce::jmax (1.0e-9, wordW[i]);
            gain[i]  = juce::jlimit (bottom, top, (k.phrase * (s.targetDb - lp) + k.word * (lp - lw)) * s.sensitivity);
            known[i] = 1;
        }

        const int count = (int) n;
        int previous = -1;
        for (int i = 0; i <= count; ++i)
        {
            if (i < count && known[(size_t) i] == 0)
                continue;

            const int gapStart = previous + 1, gapLength = i - gapStart;
            if (gapLength > 0 && (previous >= 0 || i < count))
            {
                const double a = previous >= 0 ? gain[(size_t) previous] : gain[(size_t) i];
                const double b = i < count ? gain[(size_t) i] : a;
                for (int j = 0; j < gapLength; ++j)
                {
                    double v = a + (b - a) * (j + 1.0) / (gapLength + 1.0);
                    // Long gaps hold only room noise: keep them unboosted, away from the neighbouring words.
                    const int fromVoice = juce::jmin (previous >= 0 ? j : count, i < count ? gapLength - 1 - j : count);
                    if (gapLength > 200 && fromVoice > 70)
                        v = juce::jmin (v, 0.0);
                    gain[(size_t) (gapStart + j)] = v;
                }
            }
            previous = i;
        }

        // Shape of the fader movement.
        std::vector<double> ones (n, 1.0);
        const double shape = s.smoothingMs / hopMs;
        blur (gain, shape);
        blur (ones, shape);

        std::vector<float> out (n);
        for (size_t i = 0; i < n; ++i)
            out[i] = (float) juce::jlimit (bottom, top, gain[i] / juce::jmax (1.0e-9, ones[i]));
        return out;
    }

    bool TakeAnalysis::sample (const std::vector<float>& c, int start, double songSeconds, float& db) noexcept
    {
        const double x = songSeconds / hopSeconds - 1.0 + detectorDelayCells - start;
        const int last = (int) c.size() - 1;
        if (last < 1 || x < -40.0 || x > last + 40.0)
            return false;

        const double p = juce::jlimit (0.0, (double) last, x);
        const int i = juce::jmin ((int) p, last - 1);
        const float f = (float) (p - i);
        db = c[(size_t) i] + (c[(size_t) i + 1] - c[(size_t) i]) * f;
        return true;
    }

    void TakeAnalysis::AudioAccess::capture (double songSeconds, float level, SoundClass sound) noexcept
    {
        const auto st = owner.state.load (std::memory_order_acquire);
        if ((st != State::armed && st != State::capturing) || ! cellLock.isLocked())
            return;

        const auto index = std::llround (songSeconds / hopSeconds) - 1;
        if (index < 0 || index >= (long long) owner.cells.size())
            return;

        owner.cells[(size_t) index] = { level, (std::uint8_t) sound, 1 };
        owner.captured.fetch_add (1, std::memory_order_relaxed);
        if (st == State::armed)
        {
            auto expected = State::armed;
            owner.state.compare_exchange_strong (expected, State::capturing, std::memory_order_acq_rel);
        }
    }

    //==============================================================================
    juce::ValueTree TakeAnalysis::toValueTree() const
    {
        juce::ValueTree tree ("TAKE");
        const juce::ScopedLock sl (saveGuard);
        if (! hasCurve())
            return tree;

        int first = 0;
        const auto used = copyUsedCells (first);
        juce::MemoryOutputStream raw;
        {
            juce::GZIPCompressorOutputStream zip (raw, 6);
            for (const auto& c : used)
                zip.writeShort ((short) juce::jlimit (-20000, 20000, juce::roundToInt (c.level * 100.0f)));
            for (const auto& c : used)
                zip.writeByte ((char) (c.valid != 0 ? c.sound : 0xff));
        }
        tree.setProperty ("version", 1, nullptr);
        tree.setProperty ("first", first, nullptr);
        tree.setProperty ("count", (int) used.size(), nullptr);
        tree.setProperty ("data", raw.getMemoryBlock().toBase64Encoding(), nullptr);
        return tree;
    }

    bool TakeAnalysis::fromValueTree (const juce::ValueTree& tree, const RideSettings& s)
    {
        clear();

        const int first = tree.getProperty ("first", 0), count = tree.getProperty ("count", 0);
        if (! tree.hasType ("TAKE") || (int) tree.getProperty ("version", 0) != 1
            || count < 1 || first < 0 || first > maxCells - count)
            return false;

        juce::MemoryBlock packed;
        if (! packed.fromBase64Encoding (tree.getProperty ("data").toString()))
            return false;

        juce::MemoryInputStream in (packed, false);
        juce::GZIPDecompressorInputStream unzip (in);
        std::vector<Cell> fresh ((size_t) maxCells);
        for (int i = 0; i < count; ++i)
            fresh[(size_t) (first + i)].level = unzip.readShort() * 0.01f;
        for (int i = 0; i < count; ++i)
        {
            const auto sound = (std::uint8_t) unzip.readByte();
            auto& c = fresh[(size_t) (first + i)];
            c.valid = sound <= (std::uint8_t) SoundClass::other ? 1 : 0;
            c.sound = c.valid != 0 ? sound : (std::uint8_t) 0;
        }

        {
            const juce::ScopedLock sl (saveGuard);
            const juce::SpinLock::ScopedLockType lock (cellGuard);
            cells.swap (fresh);
        }
        return finish (s);
    }
}
