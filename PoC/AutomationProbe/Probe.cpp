// CRAY LDR AUTOMATION PROBE
// Phase 2 proof of concept. It answers one question with data instead of assumptions:
// which plug-in generated parameter changes does the host record as automation, and how late?
//
// Every driven parameter follows the same ramp, locked to the song position:
//     value = frac (ppq / 16)
// so each recorded event encodes the position it was computed for, and
//     delay = recordedPosition - value * 16
//
//   ui_gesture   : message thread, beginEdit ... performEdit ... endEdit around the whole pass
//   ui_nogesture : message thread, performEdit only
//   audio_out    : audio thread (JUCE turns it into ProcessData::outputParameterChanges)
//
// With "Drive" off the probe moves nothing and only logs the values it receives, which shows
// whether recorded automation is really played back into the plug-in.

#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>
#include <cmath>
#include <memory>

namespace
{
constexpr double rampLengthInQuarters = 16.0;

struct LogEntry
{
    double ppq = 0.0;
    float driven = 0.0f, uiGesture = 0.0f, uiNoGesture = 0.0f, audioOut = 0.0f;
    int numSamples = 0;
    bool playing = false, recording = false;
};
}

class ProbeProcessor final : public juce::AudioProcessor,
                             private juce::Timer
{
public:
    ProbeProcessor()
        : AudioProcessor (BusesProperties()
                              .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    {
        addParameter (uiGesture = makeFloat ("ui_gesture", "UI Gesture"));
        addParameter (uiNoGesture = makeFloat ("ui_nogesture", "UI No Gesture"));
        addParameter (audioOut = makeFloat ("audio_out", "Audio Out"));
        addParameter (drive = new juce::AudioParameterBool (juce::ParameterID { "drive", 1 }, "Drive", true));
        startTimer (10);
    }

    ~ProbeProcessor() override { stopTimer(); }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override
    {
        return layouts.getMainInputChannelSet() == layouts.getMainOutputChannelSet();
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;

        LogEntry entry;
        entry.numSamples = buffer.getNumSamples();

        if (auto* head = getPlayHead())
        {
            if (const auto position = head->getPosition())
            {
                entry.playing = position->getIsPlaying();
                entry.recording = position->getIsRecording();
                entry.ppq = position->getPpqPosition().orFallback (0.0);
            }
        }

        entry.driven = rampAt (entry.ppq);

        if (entry.playing && drive->get())
            audioOut->setValueNotifyingHost (entry.driven);

        entry.uiGesture = uiGesture->get();
        entry.uiNoGesture = uiNoGesture->get();
        entry.audioOut = audioOut->get();

        currentPpq.store (entry.ppq);
        currentlyPlaying.store (entry.playing);

        const auto scope = fifo.write (1);
        if (scope.blockSize1 > 0)
            entries[(size_t) scope.startIndex1] = entry;
    }

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override
    {
        return new juce::GenericAudioProcessorEditor (*this);
    }

    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    static juce::AudioParameterFloat* makeFloat (const char* id, const char* name)
    {
        return new juce::AudioParameterFloat (juce::ParameterID { id, 1 }, name,
                                              juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f);
    }

    static float rampAt (double ppq)
    {
        const auto phase = ppq / rampLengthInQuarters;
        return (float) (phase - std::floor (phase));
    }

    void timerCallback() override
    {
        const auto active = currentlyPlaying.load() && drive->get();

        if (active != gestureOpen)
        {
            if (active)
                uiGesture->beginChangeGesture();
            else
                uiGesture->endChangeGesture();

            gestureOpen = active;
        }

        if (active)
        {
            const auto value = rampAt (currentPpq.load());
            uiGesture->setValueNotifyingHost (value);
            uiNoGesture->setValueNotifyingHost (value);
        }

        flushLog();
    }

    void flushLog()
    {
        const auto ready = fifo.getNumReady();
        if (ready == 0)
            return;

        juce::String text;
        const auto scope = fifo.read (ready);
        scope.forEach ([&] (int index)
        {
            const auto& e = entries[(size_t) index];
            if (! e.playing)
                return;

            text << juce::String (e.ppq, 6) << ',' << e.numSamples << ',' << (e.recording ? 1 : 0) << ','
                 << juce::String (e.driven, 6) << ',' << juce::String (e.uiGesture, 6) << ','
                 << juce::String (e.uiNoGesture, 6) << ',' << juce::String (e.audioOut, 6) << '\n';
        });

        if (text.isEmpty())
            return;

        if (log == nullptr)
        {
            const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                  .getNonexistentChildFile ("cray_automation_probe", ".csv");
            log = std::make_unique<juce::FileOutputStream> (file);
            if (log->openedOk())
                log->writeText ("ppq,samples,recording,driven,ui_gesture,ui_nogesture,audio_out\n", false, false, nullptr);
        }

        if (log->openedOk())
        {
            log->writeText (text, false, false, nullptr);
            log->flush();
        }
    }

    juce::AudioParameterFloat* uiGesture = nullptr;
    juce::AudioParameterFloat* uiNoGesture = nullptr;
    juce::AudioParameterFloat* audioOut = nullptr;
    juce::AudioParameterBool* drive = nullptr;

    std::atomic<double> currentPpq { 0.0 };
    std::atomic<bool> currentlyPlaying { false };
    bool gestureOpen = false;

    static constexpr int fifoSize = 8192;
    juce::AbstractFifo fifo { fifoSize };
    std::array<LogEntry, fifoSize> entries;
    std::unique_ptr<juce::FileOutputStream> log;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProbeProcessor)
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ProbeProcessor();
}
