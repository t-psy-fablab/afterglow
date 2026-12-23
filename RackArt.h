#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "AfterglowRackArtData.h"

namespace rackArt
{
using Rect = juce::Rectangle<int>;
struct Sheet
{
    const void* data;
    int bytes;
    std::vector<Rect> windows;
};

inline const std::array<std::vector<juce::Image>, 9>& textures()
{
    using namespace AfterglowRackArtData;
    static const auto result = []
    {
        // The labels and outer frame belong to the concept sheets. Sample only the texture below the label.
        const std::array<Sheet, 9> sheets {{
            { Oscillator_png, Oscillator_pngSize, {
              {39,192,456,181},{542,192,451,181},{1043,192,452,181},
              {39,477,456,178},{542,477,451,178},{1043,477,452,178},
              {39,758,456,182},{542,758,451,182},{1043,758,452,182} } },
            { Exciter_png, Exciter_pngSize, {
              {35,211,460,164},{541,211,455,164},{1045,211,453,164},
              {35,489,460,169},{541,489,455,169},{1045,489,453,169},
              {35,772,460,169},{541,772,455,169},{1045,772,453,169} } },
            { Motion_png, Motion_pngSize, {
              {46,232,511,236},{604,232,507,236},{1161,232,511,236},
              {46,585,511,232},{604,585,507,232},{1161,585,511,232} } },
            { Envelope_png, Envelope_pngSize, {
              {54,329,639,237},{764,329,640,237},{1470,329,643,237} } },
            { Filter_png, Filter_pngSize, {
              {68,279,636,302},{772,279,634,302},{1472,279,635,302} } },
            { Drive_png, Drive_pngSize, {
              {56,270,627,236},{765,270,632,236},{1471,270,635,236} } },
            { Delay_png, Delay_pngSize, {
              {58,331,635,221},{765,331,637,221},{1478,331,632,221} } },
            { Reverb_png, Reverb_pngSize, {
              {57,238,791,196},{923,238,792,196},
              {57,579,791,213},{923,579,792,213} } },
            { MasterPart_png, MasterPart_pngSize, {
              {78,389,762,210},{928,389,768,210} } }
        }};
        std::array<std::vector<juce::Image>, 9> images;
        for (size_t group = 0; group < sheets.size(); ++group)
        {
            const auto& sheet = sheets[group];
            const auto source = juce::ImageFileFormat::loadFrom(sheet.data, static_cast<size_t>(sheet.bytes));
            const int targetWidth = group == 6 ? 900 : 540;
            for (const auto& area : sheet.windows)
            {
                if (!source.isValid() || !source.getBounds().contains(area))
                {
                    images[group].emplace_back();
                    continue;
                }
                const int targetHeight = juce::roundToInt(static_cast<float>(area.getHeight() * targetWidth)
                                                         / static_cast<float>(area.getWidth()));
                images[group].push_back(source.getClippedImage(area).rescaled(targetWidth, targetHeight,
                    juce::Graphics::highResamplingQuality));
            }
        }
        return images;
    }();
    return result;
}
}
