#pragma once

#include "AfterglowTooltipData.h"
#include <map>

namespace uiCatalog
{
inline const auto& rows()
{
    static const auto result = []
    {
        std::map<juce::String, juce::StringArray> translations;
        const auto source = juce::String::fromUTF8(AfterglowTooltipData::UiCatalog_txt,
                                                   AfterglowTooltipData::UiCatalog_txtSize);
        for (const auto& line : juce::StringArray::fromLines(source))
        {
            if (line.isEmpty()) continue;
            juce::StringArray row;
            row.addTokens(line, "|", {});
            jassert(row.size() == 15);
            translations.emplace(row[0], row);
        }
        return translations;
    }();
    return result;
}

inline juce::String text(int language, const juce::String& key)
{
    if (language <= 0) return key;
    const auto& translations = rows();
    const auto row = translations.find(key);
    if (row == translations.end() || row->second[language].isEmpty())
        return key;
    return row->second[language];
}
}
