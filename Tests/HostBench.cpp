// A minimal VST3 host. It runs compiled plug-ins, ours or another rider that is installed on the computer, through
// the same voices and the same measurement, so both are compared under equal conditions.

#include "Lab.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace lab
{
    namespace
    {
        struct BenchPlayHead : juce::AudioPlayHead
        {
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo p;
                p.setIsPlaying (playing);
                p.setTimeInSamples (samples);
                p.setTimeInSeconds ((double) samples / 48000.0);
                p.setBpm (120.0);
                p.setPpqPosition ((double) samples / 24000.0);
                p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
                return p;
            }
            bool playing = true;
            std::int64_t samples = 0;
        };

        void pump (int milliseconds)   { juce::MessageManager::getInstance()->runDispatchLoopUntil (milliseconds); }

        std::unique_ptr<juce::AudioPluginInstance> load (const juce::String& path, const juce::String& name, juce::String& error)
        {
            static juce::VST3PluginFormat format;
            juce::OwnedArray<juce::PluginDescription> found;
            format.findAllTypesForFile (found, path);
            for (const auto* d : found)
                if (name.isEmpty() ? found.size() == 1 : d->name == name)
                    return format.createInstanceFromDescription (*d, 48000.0, 480, error);
            error = "Plug-in not found. In that file:";
            for (const auto* d : found)
                error << "\n  " << d->name;
            return {};
        }

        /** One pass from the start of the song. Returns the output with the reported latency removed. */
        std::vector<float> pass (juce::AudioPluginInstance& p, BenchPlayHead& head, const std::vector<float>& x, int block, int messageEvery = 0)
        {
            const int channels = juce::jmax (1, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels());
            const int latency = p.getLatencySamples();
            juce::AudioBuffer<float> b (channels, block);
            juce::MidiBuffer midi;
            std::vector<float> out;
            out.reserve (x.size() + (size_t) (latency + block));
            head.playing = true;
            int count = 0;
            for (size_t at = 0; at < x.size() + (size_t) latency; at += (size_t) block)
            {
                head.samples = (std::int64_t) at;
                for (int c = 0; c < channels; ++c)
                    for (int i = 0; i < block; ++i)
                        b.setSample (c, i, at + (size_t) i < x.size() ? x[at + (size_t) i] : 0.0f);
                p.processBlock (b, midi);
                out.insert (out.end(), b.getReadPointer (0), b.getReadPointer (0) + block);
                if (messageEvery > 0 && ++count % messageEvery == 0)
                    pump (2);
            }
            out.erase (out.begin(), out.begin() + juce::jmin ((std::ptrdiff_t) out.size(), (std::ptrdiff_t) latency));
            out.resize (x.size());
            return out;
        }
    }

    /** host <file.vst3> <name or -> params
        host <file.vst3> <name or -> render <folder of .f32> <output folder> [set=index:0..1]... [sweep=index] [tag=text] */
    int runHost (const juce::StringArray& args)
    {
        if (args.size() < 3)
            return 2;

        juce::String error;
        auto plugin = load (args[0], args[1] == "-" ? juce::String() : args[1], error);
        if (plugin == nullptr)
        {
            std::cout << error << std::endl;
            return 1;
        }

        BenchPlayHead head;
        plugin->setPlayHead (&head);
        plugin->prepareToPlay (48000.0, 480);
        pump (300);

        const auto& parameters = plugin->getParameters();
        std::cout << plugin->getName() << ", " << plugin->getTotalNumInputChannels() << " in, " << plugin->getTotalNumOutputChannels()
                  << " out, latency " << plugin->getLatencySamples() << " samples" << std::endl;

        if (args[2] == "params")
        {
            for (int i = 0; i < parameters.size(); ++i)
                std::cout << i << "\t" << parameters[i]->getName (60) << "\t" << parameters[i]->getValue() << "\t" << parameters[i]->getCurrentValueAsText() << std::endl;
            return 0;
        }

        if (args[2] != "render" || args.size() < 5)
            return 2;

        const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile (args[3]);
        const auto output = juce::File::getCurrentWorkingDirectory().getChildFile (args[4]);
        output.createDirectory();
        int sweep = -1;
        juce::String tag ("host");
        for (int i = 5; i < args.size(); ++i)
        {
            const auto key = args[i].upToFirstOccurrenceOf ("=", false, false), value = args[i].fromFirstOccurrenceOf ("=", false, false);
            if (key == "set")
                parameters[value.upToFirstOccurrenceOf (":", false, false).getIntValue()]->setValueNotifyingHost (value.fromFirstOccurrenceOf (":", false, false).getFloatValue());
            else if (key == "sweep")
                sweep = value.getIntValue();
            else if (key == "tag")
                tag = value;
        }
        pump (200);

        std::cout << "take,in_range,in_dev,out_range,out_dev,setting" << std::endl;
        for (const auto& file : folder.findChildFiles (juce::File::findFiles, false, "*.f32"))
        {
            juce::MemoryBlock raw;
            file.loadFileAsData (raw);
            const auto* samples = static_cast<const float*> (raw.getData());
            const std::vector<float> x (samples, samples + raw.getSize() / sizeof (float));
            const auto in = loudnessSpread (x, x, 48000.0);

            // The best setting of the swept control for this take: each rider gets its target adjusted.
            Spread best;
            best.deviation = 1000.0f;
            std::vector<float> bestAudio;
            juce::String setting ("-");
            for (int step = 0; step <= (sweep >= 0 ? 16 : 0); ++step)
            {
                if (sweep >= 0)
                    parameters[sweep]->setValueNotifyingHost ((float) step / 16.0f);
                plugin->reset();
                pump (5);
                auto out = pass (*plugin, head, x, 480);
                const auto s = loudnessSpread (x, out, 48000.0);
                if (s.deviation < best.deviation && s.median > -60.0f)
                {
                    best = s;
                    bestAudio.swap (out);
                    if (sweep >= 0)
                        setting = parameters[sweep]->getCurrentValueAsText();
                }
            }
            std::cout << file.getFileNameWithoutExtension() << "," << in.range << "," << in.deviation << "," << best.range << "," << best.deviation << "," << setting << std::endl;
            writeWav (output.getChildFile (file.getFileNameWithoutExtension() + "_" + tag + ".wav"), bestAudio, 48000.0);
        }
        plugin->releaseResources();
        return 0;
    }
}
