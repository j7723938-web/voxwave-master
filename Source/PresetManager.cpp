#include "PresetManager.h"

#include <cmath>
#include <map>

namespace
{
    constexpr auto presetTag = "VoxWaveMasterPreset";
    constexpr auto defaultPresetName = "Default";
    const juce::Identifier nameProperty { "presetName" };

    struct FactoryPreset
    {
        const char* name;
        std::map<juce::String, float> values; // anything not listed uses the parameter default
    };

    // Values in parameter units (%, dB); anything not listed uses the parameter default.
    const std::vector<FactoryPreset>& getFactoryPresets()
    {
        static const std::vector<FactoryPreset> presets {
            { "Clean",     { { "clipon", 0.0f } } },
            { "Loud",      { { "drive", 70.0f }, { "eqlow", 2.0f }, { "eqhigh", 1.0f }, { "width", 110.0f }, { "clipon", 1.0f }, { "clipceiling", -2.0f } } },
            { "Warm",      { { "drive", 40.0f }, { "eqlow", 3.0f }, { "eqhimid", -1.0f }, { "clipon", 1.0f }, { "clipceiling", -1.0f } } },
            { "Crisp",     { { "drive", 35.0f }, { "eqhigh", 3.0f }, { "eqlomid", -1.0f }, { "width", 120.0f }, { "clipon", 0.0f } } },
            { "808 Heavy", { { "sublevel", 6.0f }, { "punchlevel", 3.0f }, { "drive", 60.0f }, { "eqlow", 2.0f }, { "clipon", 1.0f }, { "clipceiling", -1.0f } } },
            { "Trap",      { { "sublevel", 4.0f }, { "punchlevel", 4.0f }, { "airlevel", 2.0f }, { "drive", 55.0f }, { "width", 130.0f }, { "clipon", 1.0f }, { "clipceiling", -2.0f } } },
            { "Boom Bap",  { { "punchlevel", 5.0f }, { "drive", 50.0f }, { "eqlomid", 2.0f }, { "width", 90.0f } } },
            { "Pop",       { { "drive", 30.0f }, { "eqlow", 1.0f }, { "eqhimid", 1.0f }, { "eqhigh", 2.0f }, { "width", 115.0f } } },
            { "Lo-Fi",     { { "drive", 65.0f }, { "eqhimid", -3.0f }, { "eqhigh", -2.0f }, { "width", 80.0f }, { "clipon", 1.0f }, { "clipceiling", -3.0f } } },
        };
        return presets;
    }
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : state (s)
{
    state.state.setProperty (nameProperty, defaultPresetName, nullptr);
}

template <typename ValueForParameter>
void PresetManager::apply (const juce::String& name, ValueForParameter&& valueFor)
{
    for (auto* p : state.processor.getParameters())
    {
        if (auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const std::optional<float> value = valueFor (parameter->paramID);
            const auto normalised = value.has_value() && std::isfinite (*value) ? parameter->convertTo0to1 (*value)
                                                                                : parameter->getDefaultValue();
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (normalised);
            parameter->endChangeGesture();
        }
    }

    state.state.setProperty (nameProperty, name, nullptr);
}

juce::StringArray PresetManager::getFactoryNames()
{
    juce::StringArray names;

    for (const auto& preset : getFactoryPresets())
        names.add (preset.name);

    return names;
}

void PresetManager::loadFactory (int index)
{
    const auto& preset = getFactoryPresets()[(size_t) index];

    apply (preset.name, [&preset] (const juce::String& id) -> std::optional<float>
    {
        const auto found = preset.values.find (id);
        return found != preset.values.end() ? std::optional<float> (found->second) : std::nullopt;
    });
}

juce::File PresetManager::getUserDirectory()
{
    auto directory = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);

   #if JUCE_MAC
    directory = directory.getChildFile ("Application Support");
   #endif

    return directory.getChildFile ("VoxWave").getChildFile ("Master").getChildFile ("Presets");
}

juce::Array<juce::File> PresetManager::getUserPresets()
{
    auto files = getUserDirectory().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    files.sort();
    return files;
}

juce::File PresetManager::getFileForName (const juce::String& name)
{
    const auto legal = juce::File::createLegalFileName (name.trim()).trimCharactersAtStart (".");
    return legal.isEmpty() ? juce::File() : getUserDirectory().getChildFile (legal + fileExtension);
}

bool PresetManager::save (const juce::File& file)
{
    juce::XmlElement xml (presetTag);
    xml.setAttribute ("version", 1);

    for (auto* p : state.processor.getParameters())
    {
        if (auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            auto* element = xml.createNewChildElement ("PARAM");
            element->setAttribute ("id", parameter->paramID);
            element->setAttribute ("value", parameter->convertFrom0to1 (parameter->getValue()));
        }
    }

    if (! file.getParentDirectory().createDirectory() || ! xml.writeTo (file))
        return false;

    state.state.setProperty (nameProperty, file.getFileNameWithoutExtension(), nullptr);
    return true;
}

bool PresetManager::load (const juce::File& file)
{
    const auto xml = juce::parseXMLIfTagMatches (file, presetTag);

    if (xml == nullptr)
        return false;

    apply (file.getFileNameWithoutExtension(), [&xml] (const juce::String& id) -> std::optional<float>
    {
        if (const auto* element = xml->getChildByAttribute ("id", id); element != nullptr && element->hasAttribute ("value"))
            return (float) element->getDoubleAttribute ("value");

        return std::nullopt;
    });

    return true;
}

juce::String PresetManager::getCurrentName() const
{
    return state.state.getProperty (nameProperty, defaultPresetName).toString();
}

void PresetManager::stateRestored()
{
    // A session without a preset name holds settings that are not a known preset.
    if (! state.state.hasProperty (nameProperty))
        state.state.setProperty (nameProperty, "Custom", nullptr);
}
