#include "AutomationManager.h"

namespace cray
{
    AutomationManager::AutomationManager (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s, const MeteringSystem& m)
        : processor (p), state (s), meters (m), clock (m),
          gain (*s.getParameter (ids::riderGain)), mode (*s.getRawParameterValue (ids::automation))
    {
        state.addParameterListener (ids::riderGain, this);
        startTimerHz (100);
    }

    AutomationManager::~AutomationManager()
    {
        stopTimer();
        state.removeParameterListener (ids::riderGain, this);
        if (inGesture)
            gain.endChangeGesture();
    }

    void AutomationManager::parameterChanged (const juce::String&, float)
    {
        if (! sending.load (std::memory_order_relaxed))
            hostMoves.fetch_add (1, std::memory_order_relaxed);
    }

    void AutomationManager::beginPass()
    {
        gain.beginChangeGesture();
        inGesture = true;
        sent = 0;
        lastSent = 1000.0f;
    }

    void AutomationManager::endPass (bool finished)
    {
        gain.endChangeGesture();
        inGesture = false;

        // The curve is now in the host's hands. Reading it back is what makes later edits of the curve audible.
        if (finished && sent > 20)
            moveParameter (state, ids::automation, (float) AutomationMode::read);
    }

    void AutomationManager::tick()
    {
        const auto wanted  = (AutomationMode) juce::roundToInt (mode.load());
        const bool playing = clock.isPlaying();

        if (wanted == AutomationMode::write)
        {
            // An offline render is not a pass in real time: sending from a timer would misplace every value.
            if (playing && ! processor.isNonRealtime())
            {
                if (! inGesture)
                    beginPass();

                const float db = meters.writeGainDb.load (std::memory_order_relaxed);
                if (std::abs (db - lastSent) > 0.005f)
                {
                    sending = true;
                    gain.setValueNotifyingHost (gain.convertTo0to1 (db));
                    sending = false;
                    lastSent = db;
                    ++sent;
                }
                status = Status::writing;
            }
            else
            {
                status = Status::writeArmed;
                if (inGesture)
                    endPass (true);
            }
            readTicks = 0;
            return;
        }

        if (inGesture)
            endPass (false);

        if (wanted == AutomationMode::read)
        {
            const int moves = hostMoves.load (std::memory_order_relaxed);
            if (! playing || moves != movesAtStart)
                readTicks = 0;
            else
                ++readTicks;
            movesAtStart = moves;
            status = readTicks > 400 ? Status::readWithoutData : Status::reading;     // 4 s of playback without a single value
            return;
        }

        readTicks = 0;
        status = Status::live;
    }
}
