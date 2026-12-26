#include "PluginProcessor.h"
#include "../GUI/PluginEditor.h"

namespace cray
{
    VocalRiderProcessor::VocalRiderProcessor()
        : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "PARAMETERS", createParameterLayout()),
          automation (*this, state, meters),
          presets (state)
    {
        const auto get = [this] (const char* id) { return state.getRawParameterValue (id); };
        raw = { get (ids::riderGain), get (ids::target), get (ids::sensitivity), get (ids::maxBoost), get (ids::maxCut),
                get (ids::attack), get (ids::release), get (ids::lookahead), get (ids::smoothing), get (ids::mode),
                get (ids::automation), get (ids::bypass) };

        state.addParameterListener (ids::lookahead, this);
        otherSlot = captureControls();
        curveSettings = getRideSettings();
        startTimerHz (20);
    }

    VocalRiderProcessor::~VocalRiderProcessor()
    {
        stopTimer();
        cancelPendingUpdate();
        state.removeParameterListener (ids::lookahead, this);
    }

    //==============================================================================
    bool VocalRiderProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
    {
        const auto in = layout.getMainInputChannelSet(), out = layout.getMainOutputChannelSet();
        return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
    }

    int VocalRiderProcessor::lookaheadSamples() const noexcept
    {
        const double rate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
        return juce::roundToInt (raw.lookahead->load() * 0.001 * rate);
    }

    void VocalRiderProcessor::prepareToPlay (double sampleRate, int)
    {
        const int samples = juce::roundToInt (raw.lookahead->load() * 0.001 * sampleRate);
        engine.prepare (sampleRate, juce::jmax (1, getMainBusNumInputChannels()), samples);
        meters.reset();
        setLatencySamples (samples);
    }

    void VocalRiderProcessor::reset()   { engine.reset(); }

    void VocalRiderProcessor::applyLookahead()
    {
        const int samples = lookaheadSamples();
        engine.setLookahead (samples);
        if (samples != getLatencySamples())
            setLatencySamples (samples);
    }

    RideSettings VocalRiderProcessor::getRideSettings() const noexcept
    {
        RideSettings s;
        s.targetDb    = raw.target->load (std::memory_order_relaxed);
        s.sensitivity = raw.sensitivity->load (std::memory_order_relaxed) * 0.01f;
        s.maxBoostDb  = raw.maxBoost->load (std::memory_order_relaxed);
        s.maxCutDb    = raw.maxCut->load (std::memory_order_relaxed);
        s.attackMs    = raw.attack->load (std::memory_order_relaxed);
        s.releaseMs   = raw.release->load (std::memory_order_relaxed);
        s.smoothingMs = raw.smoothing->load (std::memory_order_relaxed);
        s.mode        = raw.mode->load (std::memory_order_relaxed) > 0.5f ? RideMode::ultra : RideMode::perceptual;
        return s;
    }

    void VocalRiderProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)          { run (buffer, false); }
    void VocalRiderProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)  { run (buffer, true); }

    void VocalRiderProcessor::run (juce::AudioBuffer<float>& buffer, bool forceBypass) noexcept
    {
        const juce::ScopedNoDenormals noDenormals;

        for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c)
            buffer.clear (c, 0, buffer.getNumSamples());

        RiderEngine::Transport transport;
        if (auto* host = getPlayHead())
        {
            if (const auto position = host->getPosition())
            {
                transport.playing = position->getIsPlaying();
                if (const auto samples = position->getTimeInSamples())
                {
                    transport.hasTimeline = true;
                    transport.samples = *samples;
                }
            }
        }

        RiderEngine::BlockSettings settings;
        settings.ride       = getRideSettings();
        settings.automation = (AutomationMode) juce::jlimit (0, 2, juce::roundToInt (raw.automation->load (std::memory_order_relaxed)));
        settings.hostGainDb = raw.riderGain->load (std::memory_order_relaxed);
        settings.bypass     = forceBypass || raw.bypass->load (std::memory_order_relaxed) > 0.5f;

        engine.process (buffer, settings, transport, take, meters);
    }

    //==============================================================================
    void VocalRiderProcessor::analyzePressed()
    {
        switch (take.getState())
        {
            case TakeAnalysis::State::armed:      take.disarm(); break;
            case TakeAnalysis::State::capturing:  finishAnalysis(); break;
            case TakeAnalysis::State::empty:
            case TakeAnalysis::State::ready:
            default:                              lastFailedAnalysis = 0; take.arm(); break;
        }
    }

    void VocalRiderProcessor::finishAnalysis()
    {
        const bool first = ! take.hasCurve();
        if (! take.finish (getRideSettings()))
        {
            lastFailedAnalysis = juce::Time::getMillisecondCounter();
            return;
        }

        // A first analysis knows the level of the whole take: start with the target there, so the rider
        // corrects differences instead of pushing the complete track up or down.
        if (first)
            matchTarget();

        curveSettings = getRideSettings();
        take.rebuild (curveSettings);
    }

    void VocalRiderProcessor::resetAnalysis()
    {
        take.clear();
        lastFailedAnalysis = 0;
    }

    bool VocalRiderProcessor::canMatchTarget() const
    {
        return take.getState() == TakeAnalysis::State::ready || meters.heardSeconds.load() >= 1.0f;
    }

    bool VocalRiderProcessor::matchTarget()
    {
        float level = -100.0f;
        if (take.getState() != TakeAnalysis::State::ready || ! take.getMeasuredLevel (level))
        {
            if (meters.heardSeconds.load() < 1.0f)
                return false;
            level = meters.longTermDb.load();
        }
        moveParameter (state, ids::target, level);
        return true;
    }

    void VocalRiderProcessor::resetControls()
    {
        for (auto* id : ids::resetIds)
            if (auto* p = state.getParameter (id))
                moveParameter (state, id, p->convertFrom0to1 (p->getDefaultValue()));
        presets.setCurrentName ("CRAY Default");
    }

    juce::NamedValueSet VocalRiderProcessor::captureControls() const
    {
        juce::NamedValueSet values;
        for (auto* id : ids::compareIds)
            values.set (id, (double) state.getRawParameterValue (id)->load());
        return values;
    }

    void VocalRiderProcessor::toggleCompare()
    {
        const auto current = captureControls();
        for (auto* id : ids::compareIds)
            if (otherSlot.contains (id))
                moveParameter (state, id, (float) (double) otherSlot[id]);
        otherSlot = current;
        const auto name = presets.getCurrentName();
        presets.setCurrentName (otherPreset);
        otherPreset = name;
        slotB = ! slotB;
    }

    void VocalRiderProcessor::housekeeping()
    {
        if (take.getState() == TakeAnalysis::State::capturing && ! clock.isPlaying())
            finishAnalysis();

        if (take.getState() == TakeAnalysis::State::ready)
        {
            const auto now = getRideSettings();
            if (now != curveSettings)
            {
                curveSettings = now;
                take.rebuild (now);
            }
        }
    }

    //==============================================================================
    void VocalRiderProcessor::getStateInformation (juce::MemoryBlock& block)
    {
        juce::ValueTree root ("CRAY_LDR_VOCAL_RIDER");
        root.setProperty ("version", 1, nullptr);
        root.setProperty ("preset", presets.getCurrentName(), nullptr);
        root.setProperty ("otherPreset", otherPreset, nullptr);
        root.setProperty ("width", editorSize.x, nullptr);
        root.setProperty ("height", editorSize.y, nullptr);
        root.setProperty ("slotB", slotB, nullptr);
        root.appendChild (state.copyState(), nullptr);

        juce::ValueTree other ("OTHER_SLOT");
        for (const auto& v : otherSlot)
            other.setProperty (v.name, v.value, nullptr);
        root.appendChild (other, nullptr);

        if (take.hasCurve())
            root.appendChild (take.toValueTree(), nullptr);

        if (const auto xml = root.createXml())
            copyXmlToBinary (*xml, block);
    }

    void VocalRiderProcessor::setStateInformation (const void* data, int size)
    {
        const auto xml = getXmlFromBinary (data, size);
        if (xml == nullptr || ! xml->hasTagName ("CRAY_LDR_VOCAL_RIDER"))
            return;

        const auto root = juce::ValueTree::fromXml (*xml);
        if (const auto parameters = root.getChildWithName (state.state.getType()); parameters.isValid())
            state.replaceState (parameters.createCopy());

        presets.setCurrentName (root.getProperty ("preset", "CRAY Default").toString());
        otherPreset = root.getProperty ("otherPreset", "CRAY Default").toString();
        editorSize = { juce::jlimit (720, 2400, (int) root.getProperty ("width", 1080)),
                       juce::jlimit (420, 1400, (int) root.getProperty ("height", 630)) };
        slotB = root.getProperty ("slotB", false);

        if (const auto other = root.getChildWithName ("OTHER_SLOT"); other.isValid())
        {
            otherSlot.clear();
            for (int i = 0; i < other.getNumProperties(); ++i)
                otherSlot.set (other.getPropertyName (i), other.getProperty (other.getPropertyName (i)));
        }

        curveSettings = getRideSettings();
        if (const auto analysed = root.getChildWithName ("TAKE"); analysed.isValid())
            take.fromValueTree (analysed, curveSettings);
        else
            take.clear();

        triggerAsyncUpdate();
    }

    juce::AudioProcessorEditor* VocalRiderProcessor::createEditor()   { return new VocalRiderEditor (*this); }
}
