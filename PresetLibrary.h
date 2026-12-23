#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace presetLibrary
{
inline constexpr std::array<unsigned, 6> colours {
    0xff83ddbb, 0xff80baff, 0xffd0a6ff, 0xffff9fb1, 0xffffc57f, 0xfff0e78c
};
inline constexpr std::array<const char*, 6> names { "Mint", "Blue", "Lilac", "Rose", "Amber", "Yellow" };

inline juce::File file()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Home Made Audio").getChildFile("Afterglow Presets.xml");
}

inline juce::ValueTree read()
{
    if (const auto xml = juce::parseXML(file()))
        if (auto saved = juce::ValueTree::fromXml(*xml); saved.hasType("AfterglowPresets"))
            return saved;
    return juce::ValueTree("AfterglowPresets");
}

inline bool write(const juce::ValueTree& library)
{
    const auto target = file();
    if (!target.getParentDirectory().createDirectory()) return false;
    juce::TemporaryFile pending(target);
    const auto xml = library.createXml();
    return xml != nullptr && xml->writeTo(pending.getFile()) && pending.overwriteTargetFileWithTemporary();
}

inline juce::ValueTree find(const juce::ValueTree& library, const juce::String& key)
{
    return library.getChildWithProperty("key", key);
}

}
