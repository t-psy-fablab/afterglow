#pragma once

#include <array>

namespace demoPhrases
{
inline constexpr std::array<const char*, 4> names { "Arpeggio", "Chords", "Pulse", "Melody" };
struct Note { int start, length, pitch, velocity; };
struct Phrase { std::array<Note, 96> notes {}; int size = 0; };
inline constexpr float secondsPerStep = 60.0f / 96.0f / 4.0f;
inline constexpr float seconds = 19.0f;

constexpr Phrase make(int category, int style)
{
    Phrase phrase;
    constexpr int bases[] { 36, 48, 60, 53, 55 };
    constexpr int major[][4] { {0,4,7,12}, {7,11,14,19}, {9,12,16,21}, {5,9,12,17} };
    constexpr int minor[][4] { {0,3,7,12}, {8,12,15,20}, {3,7,10,15}, {10,14,17,22} };
    constexpr int progression[] { 0,1,2,3,1,0 };
    const auto& harmony = (category == 1 || category == 2) ? major : minor;
    const int base = bases[category];
    const bool bass = category == 0;
    const bool pad = category == 1;
    for (int bar = 0; bar < 6; ++bar)
    {
        const auto& chord = harmony[progression[bar]];
        const int time = 16 * bar;
        const auto note = [&](int start, int length, int degree, int velocity)
        {
            int pitch = base + chord[degree];
            if (bass && pitch > 47) pitch -= 12;
            phrase.notes[static_cast<size_t>(phrase.size++)] = {time + start, length, pitch, velocity};
        };
        if (style == 1 || bar == 5)
        {
            note(0, pad ? 16 : 12, 0, 83);
            if (!bass)
            {
                note(0, 14, 1, 68);
                note(0, 14, 2, 73);
            }
            if (style == 1 && bar != 5)
                note(12, 3, bass ? 2 : 3, 70);
        }
        else if (style == 0)
        {
            constexpr int pattern[] { 0, 1, 2, 3, 2, 1, 0, 2 };
            const int stride = pad ? 4 : 2;
            for (int step = 0; step < 16; step += stride)
                note(step, pad ? (step == 12 ? 4 : 7) : stride, pattern[step / stride], step % 4 == 0 ? 83 : 67);
        }
        else if (style == 2)
        {
            note(0, pad ? 4 : 3, 0, 96);
            note(4, 2, 0, 73);
            note(7, 1, 2, 80);
            note(8, pad ? 6 : 3, 0, 92);
            note(12, 2, 1, 74);
            note(14, 2, 2, 83);
        }
        else
        {
            note(0, 5, bar % 2 == 0 ? 2 : 1, 84);
            note(6, 2, 1, 74);
            note(8, 4, bar % 2 == 0 ? 3 : 2, 88);
            note(13, 3, 0, 76);
        }
    }
    return phrase;
}

inline constexpr auto phrases = []
{
    std::array<std::array<Phrase, names.size()>, 5> result {};
    for (int category = 0; category < 5; ++category)
        for (int style = 0; style < static_cast<int>(names.size()); ++style)
            result[category][style] = make(category, style);
    return result;
}();
}
