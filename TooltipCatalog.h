#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "AfterglowTooltipData.h"

namespace tooltipCatalog
{
struct Language
{
    juce::String code, name;
    std::array<juce::StringArray, 9> tips;
};

inline const std::vector<Language>& languages()
{
    static const auto result = []
    {
        std::vector<Language> items { { "en", "English", {} } };
        juce::StringArray lines;
        lines.addLines(juce::String::fromUTF8(AfterglowTooltipData::TooltipCatalog_txt,
                                             AfterglowTooltipData::TooltipCatalog_txtSize));
        lines.removeEmptyStrings();
        constexpr std::array<int, 9> sizes { 9, 9, 6, 3, 3, 3, 3, 4, 2 };
        for (int line = 0; line + 9 < lines.size(); line += 10)
        {
            Language language;
            const auto header = lines[line].trim();
            language.code = header.upToFirstOccurrenceOf("|", false, false);
            language.name = header.fromFirstOccurrenceOf("|", false, false);
            bool valid = language.code.isNotEmpty() && language.name.isNotEmpty();
            for (size_t group = 0; group < sizes.size(); ++group)
            {
                auto& row = language.tips[group];
                row.addTokens(lines[line + 1 + static_cast<int>(group)], "|", {});
                valid = valid && row.size() == sizes[group];
            }
            if (valid)
                items.push_back(std::move(language));
        }
        return items;
    }();
    return result;
}

inline int indexOf(const juce::String& code)
{
    const auto& items = languages();
    const auto found = std::find_if(items.begin(), items.end(), [&](const Language& item) { return item.code == code; });
    return found == items.end() ? 0 : static_cast<int>(std::distance(items.begin(), found));
}
}
