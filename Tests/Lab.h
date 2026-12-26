#pragma once

#include "SyntheticVoice.h"
#include "../Source/DSP/RiderEngine.h"
#include <functional>
#include <iostream>

namespace lab
{
    struct Report
    {
        int passed = 0, failed = 0;
        void section (const juce::String& title)
        {
            std::cout << "\n== " << title << " ==" << std::endl;
        }
        void check (bool ok, const juce::String& what, const juce::String& detail = {})
        {
            ++(ok ? passed : failed);
            std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << std::endl;
        }
        void note (const juce::String& text)   { std::cout << "        " << text << std::endl; }
    };

    /** Heap allocations made by this thread while counting is on. */
    void startCountingAllocations();
    int  stopCountingAllocations();

    struct RideResult
    {
        std::vector<float> audio;       // with the latency removed
        std::vector<float> gains;       // gain at each 5 ms hop, dB
        int latency = 0;
    };

    struct RideOptions
    {
        cray::RideSettings ride;
        double lookaheadMs = 120.0;
        std::function<int (int)> blockSize;         // block index to size; 256 if empty
        bool playing = false, bypass = false;
        cray::TakeAnalysis* take = nullptr;
        cray::AutomationMode automation = cray::AutomationMode::live;
    };

    RideResult ride (const std::vector<float>& input, double sampleRate, const RideOptions&);

    /** Two passes, as the user does: analyse, then play with the curve. The target goes to the measured level. */
    RideResult rideAnalysed (const std::vector<float>& input, double sampleRate, RideOptions, float* measuredTarget = nullptr);

    void runEngineTests (Report&);
    void runPluginTests (Report&);
    void runCpuTests (Report&);
    int  runHost (const juce::StringArray&);
}
