#include "PresetManager.h"

namespace cray
{
    const std::vector<PresetManager::Factory>& PresetManager::factory()
    {
        //                        sens  boost   cut   att   rel  look  smooth  mode
        static const std::vector<Factory> list {
            { "CRAY Default",      90,  9.0f,  9.0f,  40,  120,  120,   60,   0 },
            { "Spoken Word",       85,  9.0f,  9.0f,  50,  180,  120,   80,   0 },
            { "Expressive Singing",65,  6.0f,  6.0f,  60,  260,  150,  120,   0 },
            { "Fast Rap",          95,  8.0f,  9.0f,  30,   90,  120,   45,   0 },
            { "Reggaeton Lead",    95,  8.0f,  8.0f,  40,  120,  120,   55,   0 },
            { "Trap Lead",         92,  8.0f,  9.0f,  35,  130,  140,   55,   0 },
            { "Soft Voice",        80, 10.0f,  6.0f,  60,  220,  150,  100,   0 },
            { "Aggressive Voice",  95,  6.0f, 11.0f,  30,  140,  140,   55,   0 },
            { "Uneven Take",      100, 12.0f, 12.0f,  35,  110,  160,   60,   1 },
            { "Ultra Control",    100, 10.0f, 10.0f,  30,  100,  160,   50,   1 },
        };
        return list;
    }

    PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : state (s) {}

    juce::StringArray PresetManager::getFactoryNames()
    {
        juce::StringArray names;
        for (const auto& f : factory())
            names.add (f.name);
        return names;
    }

    bool PresetManager::isFactory (const juce::String& name)   { return getFactoryNames().contains (name, true); }

    juce::File PresetManager::getUserFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                 .getChildFile ("CRAY LDR").getChildFile ("Vocal Rider").getChildFile ("Presets");
    }

    juce::StringArray PresetManager::getUserNames() const
    {
        juce::StringArray names;
        for (const auto& f : getUserFolder().findChildFiles (juce::File::findFiles, false, "*.crayrider"))
            names.add (f.getFileNameWithoutExtension());
        names.sortNatural();
        return names;
    }

    juce::File PresetManager::fileFor (const juce::String& name) const
    {
        return getUserFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + ".crayrider");
    }

    bool PresetManager::valuesOf (const juce::String& name, juce::NamedValueSet& values) const
    {
        for (const auto& f : factory())
        {
            if (name != f.name)
                continue;
            values.set (ids::sensitivity, f.sensitivity);
            values.set (ids::maxBoost, f.boost);
            values.set (ids::maxCut, f.cut);
            values.set (ids::attack, f.attack);
            values.set (ids::release, f.release);
            values.set (ids::lookahead, f.lookahead);
            values.set (ids::smoothing, f.smoothing);
            values.set (ids::mode, f.mode);
            return true;
        }

        const auto file = fileFor (name);
        const auto xml = file.existsAsFile() ? juce::parseXML (file) : nullptr;
        if (xml == nullptr || ! xml->hasTagName ("CRAY_RIDER_PRESET"))
            return false;

        for (auto* id : ids::presetIds)
            if (xml->hasAttribute (id))
                values.set (id, xml->getDoubleAttribute (id));
        return values.size() > 0;
    }

    bool PresetManager::load (const juce::String& name)
    {
        juce::NamedValueSet values;
        if (! valuesOf (name, values))
            return false;

        for (auto* id : ids::presetIds)
            if (values.contains (id))
                moveParameter (state, id, (float) (double) values[id]);
        current = name;
        return true;
    }

    bool PresetManager::isModified() const
    {
        juce::NamedValueSet values;
        if (! valuesOf (current, values))
            return false;

        for (auto* id : ids::presetIds)
        {
            if (! values.contains (id))
                continue;
            const auto* p = state.getParameter (id);
            if (std::abs (p->convertTo0to1 ((float) (double) values[id]) - p->getValue()) > 0.002f)
                return true;
        }
        return false;
    }

    void PresetManager::step (int direction)
    {
        auto names = getFactoryNames();
        names.addArray (getUserNames());
        const int index = names.indexOf (current);
        const int count = names.size();
        load (names[index < 0 ? 0 : (index + direction + count) % count]);
    }

    bool PresetManager::saveUser (const juce::String& name)
    {
        const auto clean = juce::File::createLegalFileName (name.trim());
        if (clean.isEmpty() || isFactory (clean))
            return false;

        juce::XmlElement xml ("CRAY_RIDER_PRESET");
        xml.setAttribute ("version", 1);
        for (auto* id : ids::presetIds)
        {
            const auto* p = state.getParameter (id);
            xml.setAttribute (id, p->convertFrom0to1 (p->getValue()));
        }

        const auto file = fileFor (clean);
        if (file.getParentDirectory().createDirectory().failed() || ! xml.writeTo (file))
            return false;
        current = clean;
        return true;
    }

    bool PresetManager::removeUser (const juce::String& name)
    {
        return ! isFactory (name) && fileFor (name).existsAsFile() && fileFor (name).moveToTrash();
    }
}
