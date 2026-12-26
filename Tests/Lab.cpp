// CrayRiderLab: tests, offline renderer and screenshots of the plug-in, from the same sources as the VST3.
//
//   CrayRiderLab test                              all the automatic tests (engine, plugin and cpu are also commands)
//   CrayRiderLab render <folder> <output folder>   rides every 48 kHz mono .f32 file and prints a table
//   CrayRiderLab shots <output folder>             screenshots of the real interface with a synthetic voice playing
//   CrayRiderLab host ...                          runs a compiled VST3, see HostBench.cpp

#include "Lab.h"
#include "../Source/GUI/PluginEditor.h"

#include <cstdlib>
#include <new>

namespace
{
    thread_local bool counting = false;
    thread_local int allocations = 0;
}

void* operator new (std::size_t size)
{
    if (counting) ++allocations;
    if (auto* p = std::malloc (size > 0 ? size : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t size)                       { return operator new (size); }
void operator delete (void* p) noexcept                       { std::free (p); }
void operator delete[] (void* p) noexcept                     { std::free (p); }
void operator delete (void* p, std::size_t) noexcept          { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept        { std::free (p); }

namespace lab
{
    using namespace cray;

    void startCountingAllocations()   { allocations = 0; counting = true; }
    int  stopCountingAllocations()    { counting = false; return allocations; }

    //==============================================================================
    static int render (const juce::File& folder, const juce::File& output)
    {
        output.createDirectory();
        constexpr double rate = 48000.0;
        const auto files = folder.findChildFiles (juce::File::findFiles, false, "*.f32");
        std::cout << "take,target,in_range,in_dev,perc_live_range,perc_live_dev,ultra_live_range,ultra_live_dev,perc_take_range,perc_take_dev,ultra_take_range,ultra_take_dev" << std::endl;
        for (const auto& file : files)
        {
            juce::MemoryBlock raw;
            file.loadFileAsData (raw);
            const auto* samples = static_cast<const float*> (raw.getData());
            const std::vector<float> x (samples, samples + raw.getSize() / sizeof (float));

            float target = -20.0f;
            RideOptions probe;
            rideAnalysed (x, rate, probe, &target);
            const auto in = loudnessSpread (x, x, rate);
            std::cout << file.getFileNameWithoutExtension() << "," << target << "," << in.range << "," << in.deviation;

            for (const bool analysed : { false, true })
                for (const auto mode : { RideMode::perceptual, RideMode::ultra })
                {
                    RideOptions o;
                    o.ride.mode = mode;
                    o.ride.targetDb = target;
                    const auto out = analysed ? rideAnalysed (x, rate, o) : ride (x, rate, o);
                    const auto s = loudnessSpread (x, out.audio, rate);
                    std::cout << "," << s.range << "," << s.deviation;

                    const auto name = file.getFileNameWithoutExtension() + (mode == RideMode::ultra ? "_ultra" : "_perc") + (analysed ? "_take" : "_live");
                    writeWav (output.getChildFile (name + ".wav"), out.audio, rate);
                    output.getChildFile (name + ".gain").replaceWithData (out.gains.data(), out.gains.size() * sizeof (float));
                }
            std::cout << std::endl;
        }
        return files.isEmpty() ? 1 : 0;
    }

    //==============================================================================
    struct ShotHost : juce::AudioPlayHead
    {
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p;
            p.setIsPlaying (playing);
            p.setTimeInSamples (samples);
            return p;
        }
        bool playing = true;
        std::int64_t samples = 0;
    };

    static int shots (const juce::File& output)
    {
        output.createDirectory();
        constexpr double rate = 48000.0;
        constexpr int block = 480;
        const auto voice = makeVoice (styles()[9], rate, 26.0, -23.0f, 12);
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> buffer (2, block);

        VocalRiderProcessor p;
        ShotHost host;
        p.setPlayHead (&host);
        p.prepareToPlay (rate, block);
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        auto& panel = static_cast<VocalRiderEditor*> (editor.get())->getPanel();

        const auto run = [&] (double from, double to, bool playing)
        {
            host.playing = playing;
            int count = 0;
            const auto last = (std::int64_t) (to * rate);
            for (auto at = (std::int64_t) (from * rate); at + block <= last; at += block, ++count)
            {
                host.samples = at;
                for (int c = 0; c < 2; ++c)
                    buffer.copyFrom (c, 0, voice.audio.data() + at, block);
                p.processBlock (buffer, midi);
                p.automation.tick();
                if (count % 3 == 2)
                {
                    if (last - at < 40 * block) juce::Thread::sleep (16);       // real time at the end, so the needle settles
                    panel.refresh();
                }
            }
            p.housekeeping();
        };
        std::vector<juce::Image> sheet;
        const auto shoot = [&] (const juce::String& name, int width, float zoom)
        {
            editor->setSize (width, juce::roundToInt (width * 7.0 / 12.0));
            panel.refresh();
            const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, zoom);
            if (width == 1200 && zoom == 1.0f)
                sheet.push_back (image);
            const auto file = output.getChildFile (name + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            juce::PNGImageFormat png;
            const bool ok = stream.openedOk() && png.writeImageToStream (image, stream);
            std::cout << name << " " << image.getWidth() << "x" << image.getHeight() << (ok ? " ok" : " FAILED") << std::endl;
        };

        run (0.0, 8.0, true);
        p.matchTarget();
        run (0.0, 14.3, true);
        shoot ("01-live", 1200, 1.0f);
        shoot ("02-live-small", 720, 1.0f);

        p.analyzePressed();
        run (0.0, 6.0, true);
        shoot ("03-analyzing", 1200, 1.0f);
        run (6.0, 26.0, true);
        p.analyzePressed();
        run (0.0, 12.1, true);
        shoot ("04-analyzed-playing", 1200, 1.0f);
        run (12.1, 12.4, false);
        shoot ("05-analyzed-overview", 1200, 1.0f);

        moveParameter (p.state, ids::mode, 1.0f);
        p.housekeeping();
        moveParameter (p.state, ids::automation, (float) AutomationMode::write);
        run (0.0, 16.2, true);
        shoot ("06-writing-ultra", 1200, 1.0f);
        shoot ("07-writing-large", 1200, 2.0f);
        run (16.2, 16.6, false);
        run (0.0, 9.0, true);
        shoot ("08-read-without-automation", 1200, 1.0f);

        moveParameter (p.state, ids::bypass, 1.0f);
        run (9.0, 10.0, true);
        shoot ("09-bypass", 1200, 1.0f);

        // All of them in one picture.
        juce::Image all (juce::Image::RGB, 2400, 700 * (((int) sheet.size() + 1) / 2), true);
        {
            juce::Graphics g (all);
            for (int i = 0; i < (int) sheet.size(); ++i)
                g.drawImageAt (sheet[(size_t) i], (i % 2) * 1200, (i / 2) * 700);
        }
        const auto file = output.getChildFile ("sheet.png");
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat png;
        return stream.openedOk() && png.writeImageToStream (all, stream) ? 0 : 1;
    }
}

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const juce::String command (argc > 1 ? argv[1] : "test");
    const auto path = [&] (int i) { return juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[i])); };

    if (command == "render" && argc > 3)   return lab::render (path (2), path (3));
    if (command == "shots" && argc > 2)    return lab::shots (path (2));
    if (command == "host")
    {
        juce::StringArray args;
        for (int i = 2; i < argc; ++i)
            args.add (juce::String::fromUTF8 (argv[i]));
        return lab::runHost (args);
    }

    lab::Report report;
    if (command == "test" || command == "engine")   lab::runEngineTests (report);
    if (command == "test" || command == "plugin")   lab::runPluginTests (report);
    if (command == "test" || command == "cpu")      lab::runCpuTests (report);
    std::cout << "\nRESULT: " << report.passed << " passed, " << report.failed << " failed" << std::endl;
    return report.failed == 0 && report.passed > 0 ? 0 : 1;
}
