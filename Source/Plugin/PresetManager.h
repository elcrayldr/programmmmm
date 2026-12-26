#pragma once

#include "Parameters.h"

namespace cray
{
    /** Factory presets (fixed) and user presets (XML files in Documents/CRAY LDR/Vocal Rider/Presets). */
    class PresetManager
    {
    public:
        explicit PresetManager (juce::AudioProcessorValueTreeState&);

        static juce::StringArray getFactoryNames();
        juce::StringArray getUserNames() const;

        bool load (const juce::String& name);
        void step (int direction);                          // next or previous, factory and user together
        bool saveUser (const juce::String& name);           // refuses factory names and names with no valid characters
        bool removeUser (const juce::String& name);         // moves the file to the recycle bin

        juce::String getCurrentName() const                 { return current; }
        void setCurrentName (const juce::String& n)         { current = n; }

        /** True if a control has been moved since the preset was loaded. */
        bool isModified() const;

        static juce::File getUserFolder();
        static bool isFactory (const juce::String& name);

    private:
        struct Factory { const char* name; float sensitivity, boost, cut, attack, release, lookahead, smoothing; int mode; };
        static const std::vector<Factory>& factory();

        juce::File fileFor (const juce::String& name) const;
        bool valuesOf (const juce::String& name, juce::NamedValueSet&) const;

        juce::AudioProcessorValueTreeState& state;
        juce::String current { "CRAY Default" };
    };
}
