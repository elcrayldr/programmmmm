#include "Lab.h"
#include "../Source/GUI/PluginEditor.h"

#include <thread>

namespace lab
{
    using namespace cray;

    namespace
    {
        struct FakeHost : juce::AudioPlayHead
        {
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo p;
                p.setIsPlaying (playing);
                p.setTimeInSamples (samples);
                return p;
            }
            bool playing = false;
            std::int64_t samples = 0;
        };

        juce::String f2 (double v)   { return juce::String (v, 2); }

        float value (VocalRiderProcessor& p, const char* id)   { return p.state.getRawParameterValue (id)->load(); }

        /** Plays audio through the processor from the start of the song. onBlock runs after every block, as the message thread would. */
        std::vector<float> play (VocalRiderProcessor& p, FakeHost& host, const std::vector<float>& audio, int block, const std::function<void (std::int64_t)>& beforeBlock = {},
                                 const std::function<void()>& afterBlock = {})
        {
            std::vector<float> gains;
            juce::MidiBuffer midi;
            const int channels = p.getTotalNumInputChannels();
            juce::AudioBuffer<float> buffer (channels, block);
            host.playing = true;
            auto seen = p.meters.getNumWritten();
            for (size_t at = 0; at + (size_t) block <= audio.size(); at += (size_t) block)
            {
                host.samples = (std::int64_t) at;
                if (beforeBlock) beforeBlock ((std::int64_t) at);
                for (int c = 0; c < channels; ++c)
                    buffer.copyFrom (c, 0, audio.data() + at, block);
                p.processBlock (buffer, midi);
                if (afterBlock) afterBlock();
                for (; seen < p.meters.getNumWritten(); ++seen)
                    gains.push_back (p.meters.getPoint (seen).gainDb);
            }
            host.playing = false;
            buffer.clear();
            p.processBlock (buffer, midi);
            return gains;
        }

        /** Records what a host would: the parameter value, at most once every 40 ms, as measured in FL Studio. */
        struct Recorder : juce::AudioProcessorParameter::Listener
        {
            void parameterValueChanged (int, float v) override      { pending = v; changed = true; ++changes; }
            void parameterGestureChanged (int, bool on) override    { on ? ++begins : ++ends; }
            void sample (std::int64_t at, double rate)
            {
                if (changed && (points.empty() || (double) (at - points.back().first) >= 0.04 * rate))
                {
                    points.push_back ({ at, pending });
                    changed = false;
                }
            }
            float pending = 0.0f;
            bool changed = false;
            int changes = 0, begins = 0, ends = 0;
            std::vector<std::pair<std::int64_t, float>> points;
        };

        //==============================================================================
        void testParametersAndState (Report& r)
        {
            r.section ("Parameters, state and presets");
            VocalRiderProcessor p;
            FakeHost host;
            p.setPlayHead (&host);
            p.prepareToPlay (48000.0, 512);

            r.check (p.getParameters().size() == 12 && p.getParameters()[0]->getName (64) == "Rider Gain", "12 parameters, Rider Gain first");
            r.check (p.getParameters()[0]->isAutomatable() && ! p.state.getParameter (ids::lookahead)->isAutomatable(), "Rider Gain can be automated and Lookahead cannot");
            r.check (p.getLatencySamples() == 5760, "Latency reported to the host", juce::String (p.getLatencySamples()) + " samples at 48 kHz");
            r.check (p.state.getParameter (ids::maxCut)->getText (0.75f, 64) == "-9.0" && p.state.getParameter (ids::maxCut)->getValueForText ("-6") == 0.5f, "Values can be read and typed",
                     p.state.getParameter (ids::maxCut)->getText (0.75f, 64));

            // Analysed take, moved controls, B slot, and everything back in a second instance.
            const auto v = makeVoice (styles()[3], 48000.0, 9.0, -27.0f, 77);
            p.analyzePressed();
            play (p, host, v.audio, 512);
            p.housekeeping();
            r.check (p.take.getState() == TakeAnalysis::State::ready, "ANALYZE: captured and ready when the host stops");
            {
                const auto gains = play (p, host, v.audio, 512);
                double sum = 0;
                int count = 0;
                for (size_t i = 0; i < v.marks.size() && i + 24 < gains.size(); ++i)        // 24 hops: the look-ahead
                    if (v.marks[i] == Mark::vowel) { sum += gains[i + 24]; ++count; }
                r.check (count > 500 && std::abs (sum / count) < 1.5, "The first analysis sets TARGET so the rider does not change the overall level",
                         "TARGET " + f2 (value (p, ids::target)) + ", mean gain in the voice " + f2 (sum / juce::jmax (1, count)) + " dB");
            }

            moveParameter (p.state, ids::sensitivity, 77.0f);
            moveParameter (p.state, ids::smoothing, 90.0f);
            moveParameter (p.state, ids::mode, 1.0f);
            p.toggleCompare();
            moveParameter (p.state, ids::attack, 99.0f);
            p.housekeeping();
            p.presets.setCurrentName ("Trap Lead");
            juce::MemoryBlock saved;
            p.getStateInformation (saved);

            VocalRiderProcessor q;
            q.setStateInformation (saved.getData(), (int) saved.getSize());
            bool same = true;
            for (int i = 0; i < p.getParameters().size(); ++i)
                same = same && std::abs (p.getParameters()[i]->getValue() - q.getParameters()[i]->getValue()) < 1.0e-5f;
            float largest = 0.0f;
            for (double t = 0.2; t < 8.8; t += 0.01)
            {
                float a = 0, b = 50;
                p.take.getCurveAt (t, a);
                q.take.getCurveAt (t, b);
                largest = juce::jmax (largest, std::abs (a - b));
            }
            r.check (same && q.isSlotB() && q.presets.getCurrentName() == "Trap Lead", "A saved project returns every control, A/B and preset name", juce::String ((int) saved.getSize() / 1024) + " kB");
            r.check (largest < 0.02f, "A saved project returns the analyzed take", "largest difference " + juce::String (largest, 4) + " dB");
            q.toggleCompare();
            r.check (std::abs (value (q, ids::sensitivity) - 77.0f) < 0.01f && value (q, ids::mode) == 1.0f && q.presets.getCurrentName() == "CRAY Default", "A/B returns the other group of settings and its preset name", q.presets.getCurrentName());
            q.toggleCompare();
            r.check (q.presets.getCurrentName() == "Trap Lead", "A/B twice returns the first preset name", q.presets.getCurrentName());

            juce::MemoryBlock rubbish ("this is not a state", 19);
            const float before = value (q, ids::target);
            q.setStateInformation (rubbish.getData(), (int) rubbish.getSize());
            q.setStateInformation (saved.getData(), (int) saved.getSize() / 2);
            r.check (value (q, ids::target) == before || q.take.getState() != TakeAnalysis::State::capturing, "Damaged states do not break the plug-in");

            bool loaded = true;
            for (const auto& name : PresetManager::getFactoryNames())
                loaded = loaded && p.presets.load (name) && ! p.presets.isModified();
            r.check (loaded, juce::String (PresetManager::getFactoryNames().size()) + " factory presets load");
            const float target = value (p, ids::target);
            p.presets.load ("Soft Voice");
            r.check (value (p, ids::target) == target, "Presets do not touch TARGET");
            moveParameter (p.state, ids::attack, 61.0f + 20.0f);
            r.check (p.presets.isModified(), "A moved control marks the preset as modified");

            if (juce::SystemStats::getEnvironmentVariable ("CI", {}).isNotEmpty())      // writes in Documents: only on the build machine
            {
                const bool wrote = p.presets.saveUser ("Lab: user preset?");
                const auto name = p.presets.getCurrentName();
                p.presets.load ("CRAY Default");
                const bool back = p.presets.load (name) && std::abs (value (p, ids::attack) - 81.0f) < 0.01f;
                r.check (wrote && back && p.presets.getUserNames().contains (name) && ! p.presets.saveUser ("Fast Rap") && ! p.presets.saveUser ("  "), "User presets: save, list, load and protected names", name);
                r.check (p.presets.removeUser (name) && ! p.presets.getUserNames().contains (name), "User presets: delete");
            }

            p.resetControls();
            bool defaults = true;
            for (auto* id : ids::resetIds)
                defaults = defaults && std::abs (p.state.getParameter (id)->getValue() - p.state.getParameter (id)->getDefaultValue()) < 1.0e-5f;
            r.check (defaults && p.take.hasCurve(), "RESET returns the defaults and keeps the analyzed take");
            p.resetAnalysis();
            r.check (! p.take.hasCurve() && p.take.getState() == TakeAnalysis::State::empty, "RESET ANALYSIS forgets the take");
            r.check (p.matchTarget(), "MATCH TARGET works with live detection too", "TARGET " + f2 (value (p, ids::target)));
        }

        void testAutomation (Report& r)
        {
            r.section ("Automation: WRITE, host recording and READ");
            constexpr double rate = 48000.0;
            constexpr int block = 480;
            const auto v = makeVoice (styles()[9], rate, 16.0, -22.0f, 55);

            for (const bool analysed : { false, true })
            {
                const juce::String name (analysed ? "Analyzed take: " : "Live: ");
                VocalRiderProcessor p;
                FakeHost host;
                p.setPlayHead (&host);
                p.prepareToPlay (rate, block);
                if (analysed)
                {
                    p.analyzePressed();
                    play (p, host, v.audio, block);
                    p.housekeeping();
                }
                else
                {
                    moveParameter (p.state, ids::target, -22.0f);
                }
                for (int i = 0; i < 40; ++i)        // the needle at rest before the pass
                    p.automation.tick();

                auto* gain = p.state.getParameter (ids::riderGain);
                Recorder recorder;
                gain->addListener (&recorder);
                moveParameter (p.state, ids::automation, (float) AutomationMode::write);
                p.automation.tick();
                r.check (recorder.changes == 0 && p.automation.getStatus() == AutomationManager::Status::writeArmed, name + "nothing is sent while the host is stopped");

                p.prepareToPlay (rate, block);
                std::int64_t now = 0;
                const auto written = play (p, host, v.audio, block, [&now] (std::int64_t at) { now = at; }, [&] { p.automation.tick(); recorder.sample (now, rate); });
                r.check (recorder.points.size() > 100 && recorder.begins == 1, name + "values reach the host inside one gesture", juce::String (recorder.changes) + " sent, " + juce::String ((int) recorder.points.size()) + " recorded");
                p.automation.tick();
                r.check (recorder.ends == 1 && value (p, ids::automation) == (float) AutomationMode::read, name + "when playback stops the gesture ends and the mode changes to READ");

                // Now the host plays what it recorded.
                gain->removeListener (&recorder);
                p.prepareToPlay (rate, block);
                size_t next = 0;
                const auto read = play (p, host, v.audio, block, [&] (std::int64_t at)
                {
                    while (next < recorder.points.size() && recorder.points[next].first <= at)
                        gain->setValueNotifyingHost (recorder.points[next++].second);
                }, [&] { p.automation.tick(); });

                double sum = 0, worst = 0;
                const size_t from = 100, to = juce::jmin (written.size(), read.size()) - 20;
                for (size_t i = from; i < to; ++i)
                {
                    const double e = std::abs (written[i] - read[i]);
                    sum += e * e;
                    worst = juce::jmax (worst, e);
                }
                const double rms = std::sqrt (sum / (double) (to - from));
                r.check (rms < 0.45 && worst < 2.5, name + "READ repeats what WRITE did", "RMS error " + f2 (rms) + " dB, largest " + f2 (worst) + " dB");
                r.check (p.automation.getStatus() == AutomationManager::Status::reading || p.automation.getStatus() == AutomationManager::Status::readWithoutData, name + "status shown while reading");

                // READ without a host that moves the parameter must say so.
                play (p, host, v.audio, block, {}, [&] { p.automation.tick(); });
                p.automation.tick();
                host.playing = true;
                juce::AudioBuffer<float> silence (2, block);
                juce::MidiBuffer midi;
                for (int i = 0; i < 450; ++i) { silence.clear(); p.processBlock (silence, midi); p.automation.tick(); }
                r.check (p.automation.getStatus() == AutomationManager::Status::readWithoutData, name + "READ warns when no automation arrives");
            }

            VocalRiderProcessor p;
            FakeHost host;
            p.setPlayHead (&host);
            p.setNonRealtime (true);
            p.prepareToPlay (rate, block);
            Recorder recorder;
            p.state.getParameter (ids::riderGain)->addListener (&recorder);
            moveParameter (p.state, ids::automation, (float) AutomationMode::write);
            play (p, host, v.audio, block, {}, [&] { p.automation.tick(); });
            r.check (recorder.changes == 0, "An offline render sends no automation");
            p.state.getParameter (ids::riderGain)->removeListener (&recorder);
        }

        /** Draws the real interface in every state and at several sizes, and looks for text that does not fit. */
        void testInterface (Report& r)
        {
            r.section ("Interface");
            const auto v = makeVoice (styles()[9], 48000.0, 5.0, -22.0f, 55);
            VocalRiderProcessor p;
            FakeHost host;
            p.setPlayHead (&host);
            p.prepareToPlay (48000.0, 480);
            std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
            auto& panel = static_cast<VocalRiderEditor*> (editor.get())->getPanel();

            juce::StringArray cut;
            theme::textAudit = &cut;
            int drawings = 0;
            const auto draw = [&]
            {
                for (const int width : { 720, 1200, 2400 })
                {
                    editor->setSize (width, juce::roundToInt (width * 7.0 / 12.0));
                    panel.refresh();
                    drawings += editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f).isValid();
                }
            };
            const auto pass = [&] (bool drawWhilePlaying)
            {
                int count = 0;
                play (p, host, v.audio, 480, {}, [&] { p.automation.tick(); if (drawWhilePlaying && ++count == 250) draw(); });
                p.housekeeping();
            };

            draw();
            pass (true);
            p.analyzePressed();
            draw();
            pass (true);
            draw();
            moveParameter (p.state, ids::automation, (float) AutomationMode::write);
            p.automation.tick();
            draw();
            pass (true);
            p.automation.tick();
            draw();
            pass (true);
            for (const char* id : { ids::target, ids::sensitivity, ids::maxBoost, ids::maxCut, ids::attack, ids::release, ids::lookahead, ids::smoothing })
                p.state.getParameter (id)->setValueNotifyingHost (1.0f);
            moveParameter (p.state, ids::bypass, 1.0f);
            p.toggleCompare();
            draw();
            theme::textAudit = nullptr;

            r.check (drawings == 30 && cut.isEmpty(), "No text is cut, in any state and at 720, 1200 and 2400 pixels", juce::String (drawings) + " drawings" + (cut.isEmpty() ? "" : ": " + cut.joinIntoString ("; ")));
        }

        void testRobustness (Report& r)
        {
            r.section ("Robustness");
            const auto v = makeVoice (styles()[2], 48000.0, 6.0, -20.0f, 9);
            {
                VocalRiderProcessor p;
                juce::MidiBuffer midi;
                bool finite = true;
                juce::Random rnd (17);
                for (const int channels : { 1, 2 })
                {
                    juce::AudioProcessor::BusesLayout layout;
                    const auto set = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
                    layout.inputBuses.add (set);
                    layout.outputBuses.add (set);
                    r.check (p.setBusesLayout (layout), channels == 1 ? "Mono layout accepted" : "Stereo layout accepted");
                    for (const double rate : { 44100.0, 192000.0, 48000.0, 96000.0 })
                        for (const int size : { 32, 2048, 64 })
                        {
                            p.prepareToPlay (rate, size);
                            for (int i = 0; i < 60; ++i)
                            {
                                const int n = i % 7 == 3 ? 1 + rnd.nextInt (size) : i % 11 == 5 ? 0 : size;
                                juce::AudioBuffer<float> b (channels, n);
                                for (int c = 0; c < channels; ++c)
                                    for (int s = 0; s < n; ++s)
                                        b.setSample (c, s, v.audio[(size_t) ((i * size + s) % (int) v.audio.size())]);
                                p.processBlock (b, midi);
                                for (int c = 0; c < channels; ++c)
                                    for (int s = 0; s < n; ++s)
                                        finite = finite && std::isfinite (b.getSample (c, s));
                            }
                        }
                }
                r.check (finite, "Changes of layout, sample rate and buffer size, with empty blocks: finite output");
                juce::AudioProcessor::BusesLayout odd;
                odd.inputBuses.add (juce::AudioChannelSet::mono());
                odd.outputBuses.add (juce::AudioChannelSet::stereo());
                r.check (! p.checkBusesLayoutSupported (odd), "Unsupported layouts are refused");
            }
            {
                VocalRiderProcessor p;
                p.prepareToPlay (48000.0, 256);
                juce::MidiBuffer midi;
                juce::AudioBuffer<float> b (2, 256);
                startCountingAllocations();
                for (int i = 0; i < 2000; ++i)
                {
                    for (int c = 0; c < 2; ++c)
                        b.copyFrom (c, 0, v.audio.data() + (i * 256) % ((int) v.audio.size() - 256), 256);
                    p.processBlock (b, midi);
                }
                const int count = stopCountingAllocations();
                r.check (count == 0, "The audio thread does not allocate memory", juce::String (count) + " allocations in 2000 blocks");
            }
            {
                // Four instances on four threads while the "interface" thread rebuilds, saves and moves controls.
                std::vector<std::unique_ptr<VocalRiderProcessor>> all;
                std::vector<std::unique_ptr<FakeHost>> hosts;
                for (int i = 0; i < 4; ++i)
                {
                    all.push_back (std::make_unique<VocalRiderProcessor>());
                    hosts.push_back (std::make_unique<FakeHost>());
                    all.back()->setPlayHead (hosts.back().get());
                    all.back()->prepareToPlay (48000.0, 128);
                    all.back()->analyzePressed();
                }
                std::atomic<int> running { 4 };
                std::atomic<bool> finite { true };
                std::vector<std::thread> threads;
                for (int i = 0; i < 4; ++i)
                    threads.emplace_back ([&, i]
                    {
                        juce::MidiBuffer midi;
                        juce::AudioBuffer<float> b (2, 128);
                        auto& host = *hosts[(size_t) i];
                        host.playing = true;
                        for (int k = 0; k < 15000; ++k)
                        {
                            const auto at = (size_t) ((k * 128) % ((int) v.audio.size() - 128));
                            host.samples = (std::int64_t) at;
                            for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, v.audio.data() + at, 128);
                            all[(size_t) i]->processBlock (b, midi);
                            if (! std::isfinite (b.getSample (0, 64))) finite = false;
                        }
                        --running;
                    });
                juce::Random rnd (2);
                int rounds = 0;
                while (running > 0)
                {
                    auto& p = *all[(size_t) rnd.nextInt (4)];
                    switch (rnd.nextInt (6))
                    {
                        case 0: p.analyzePressed(); break;
                        case 1: moveParameter (p.state, ids::target, -30.0f + 15.0f * rnd.nextFloat()); p.housekeeping(); break;
                        case 2: { juce::MemoryBlock m; p.getStateInformation (m); if (rnd.nextBool()) p.setStateInformation (m.getData(), (int) m.getSize()); break; }
                        case 3: p.resetAnalysis(); break;
                        case 4: p.toggleCompare(); break;
                        default: p.automation.tick(); break;
                    }
                    ++rounds;
                }
                for (auto& t : threads) t.join();
                r.check (finite, "Four instances in parallel while controls, analysis and state change", juce::String (rounds) + " operations");
            }
            {
                VocalRiderProcessor p;
                p.prepareToPlay (48000.0, 256);
                bool sized = true;
                for (int i = 0; i < 25; ++i)
                {
                    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
                    e->setSize (720 + i * 60, 420 + i * 35);
                    sized = sized && e->getWidth() == 720 + i * 60 && p.editorSize.x == e->getWidth();
                }
                r.check (sized, "The window opens, resizes and closes 25 times");
            }
        }

        void testCpu (Report& r)
        {
            r.section ("CPU (one core of the build machine)");
            for (const double rate : { 48000.0, 96000.0, 192000.0 })
                for (const int block : { 64, 512 })
                {
                    const auto v = makeVoice (styles()[2], rate, 5.0, -20.0f, 9);
                    VocalRiderProcessor p;
                    p.prepareToPlay (rate, block);
                    juce::MidiBuffer midi;
                    juce::AudioBuffer<float> b (2, block);
                    const int blocks = (int) (20.0 * rate) / block;
                    double total = 0, worst = 0;
                    for (int i = 0; i < blocks; ++i)
                    {
                        for (int c = 0; c < 2; ++c)
                            b.copyFrom (c, 0, v.audio.data() + ((size_t) i * (size_t) block) % (v.audio.size() - (size_t) block), block);
                        const auto t0 = juce::Time::getHighResolutionTicks();
                        p.processBlock (b, midi);
                        const double t = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
                        total += t;
                        worst = juce::jmax (worst, t);
                    }
                    const double load = 100.0 * total / (blocks * (double) block / rate);
                    r.check (load < 3.0, juce::String (rate, 0) + " Hz, buffer " + juce::String (block) + ", stereo", "mean load " + f2 (load) + " %, slowest block " + juce::String (worst * 1.0e6, 0) + " us of " + juce::String (1.0e6 * block / rate, 0) + " us");
                }
        }
    }

    void runPluginTests (Report& r)
    {
        testParametersAndState (r);
        testAutomation (r);
        testInterface (r);
        testRobustness (r);
    }

    void runCpuTests (Report& r)   { testCpu (r); }
}
