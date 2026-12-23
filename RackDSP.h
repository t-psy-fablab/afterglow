#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace rack
{
constexpr float tau = 6.28318530718f;
constexpr std::array<const char*, 9> oscillatorNames {
    "Additive", "Twin Saw", "Hollow Pulse", "Phase Fold", "Bell PM",
    "Sub Octave", "Metal Ring", "Vowel Stack", "Fractured Phase"
};
constexpr std::array<const char*, 9> exciterNames {
    "Off", "String Pick", "Tine Strike", "Bow Swell", "Reed Speak",
    "Metal Impact", "Reverse Bloom", "Split Hammer", "Flex Hit"
};
constexpr std::array<const char*, 6> motionNames {
    "Still", "Smooth Drift", "Random Walk", "Slewed Steps", "Random Bursts", "Note Scatter"
};

struct Routing { int oscillator, exciter, motion; };
constexpr std::array<Routing, 100> routes {{
    {5,1,1}, {2,4,3}, {3,7,2}, {1,5,0}, {0,2,5},
    {7,3,2}, {0,6,1}, {6,8,4}, {1,0,5}, {4,2,3},
    {4,2,5}, {7,4,1}, {2,1,2}, {3,7,3}, {0,3,0},
    {1,1,1}, {8,5,3}, {6,8,2}, {2,4,0}, {7,7,4},
    {8,6,4}, {6,5,3}, {7,8,2}, {4,7,4}, {3,3,5},
    {5,7,0}, {0,1,2}, {1,6,2}, {7,3,1}, {4,2,5},
    {2,4,1}, {7,4,0}, {8,5,5}, {6,7,4}, {3,6,3},
    {2,1,5},
    {8,8,3},
    {3,4,2},
    {1,5,1},
    {0,2,5},
    {6,6,4},
    {2,4,0},
    {6,5,5},
    {7,3,1},
    {5,7,3},
    {4,4,2},
    {4,2,5},
    {8,0,4},
    {0,6,1},
    {4,2,5},
    {7,3,2},
    {6,8,4},
    {2,3,1},
    {1,0,2},
    {3,6,3},
    {8,6,4},
    {5,0,0},
    {2,7,3},
    {7,4,5},
    {4,5,4},
    {6,3,2},
    {0,1,5},
    {7,4,1},
    {4,7,0},
    {5,2,5},
    {2,4,2},
    {1,3,1},
    {6,1,0},
    {0,0,2},
    {4,5,5},
    {3,3,2},
    {8,4,1},
    {5,1,0},
    {7,2,3},
    {1,5,1},
    {8,4,3},
    {3,7,2},
    {7,3,1},
    {2,5,0},
    {6,8,4},
    {4,2,5},
    {8,1,2},
    {0,4,0},
    {1,7,3},
    {7,4,5},
    {3,5,4},
    {8,8,1},
    {6,8,4},
    {4,5,3},
    {7,4,2},
    {8,0,3},
    {3,7,4},
    {8,6,2},
    {2,8,3},
    {5,3,2},
    {7,7,5},
    {1,6,4},
    {0,5,3},
    {4,4,2},
    {6,1,5}
}};

inline float blep(float phase, float step)
{
    if (phase < step)
    {
        const float u = phase / step;
        return u * (2.0f - u) - 1.0f;
    }
    if (phase > 1.0f - step)
    {
        const float u = (phase - 1.0f) / step;
        return u * (u + 2.0f) + 1.0f;
    }
    return 0.0f;
}

inline float saw(float phase, float step)
{
    return 2.0f * phase - 1.0f - blep(phase, step);
}

inline float pulse(float phase, float step, float width)
{
    const float edge = phase >= width ? phase - width : phase + 1.0f - width;
    return (phase < width ? 1.0f : -1.0f) - (2.0f * width - 1.0f)
           + blep(phase, step) - blep(edge, step);
}

inline float harmonic(float phase, float step, float ratio)
{
    const float band = std::clamp((0.46f - step * ratio) * 11.0f, 0.0f, 1.0f);
    return band > 0.0f ? band * std::sin(tau * phase * ratio) : 0.0f;
}

inline float oscillator(int model, float phase, float secondary, float step, float tone)
{
    const float indexLimit = std::clamp((0.42f - step) * 4.0f, 0.0f, 1.0f);
    const float x = tau * phase;
    switch (model)
    {
        case 1:
            return .61f * saw(phase, step) + .27f * saw(secondary, step)
                + .10f * std::sin(x);
        case 2:
            return .56f * pulse(phase, step, .25f + .18f * tone)
                + .30f * std::sin(x) - .11f * harmonic(phase, step, 2.0f);
        case 3:
            return .68f * std::sin(x + indexLimit * (0.75f + .65f * tone) * std::sin(x))
                - .17f * harmonic(phase, step, 3.0f);
        case 4:
            return .67f * std::sin(x + indexLimit * (1.0f + .8f * tone) * std::sin(tau * secondary))
                + .12f * harmonic(phase, step, 2.0f);
        case 5:
            return .75f * std::sin(x) + .15f * harmonic(phase, step, 2.0f)
                + .06f * harmonic(phase, step, 3.0f);
        case 6:
            return .58f * std::sin(x) * std::sin(tau * secondary)
                + .36f * std::sin(x) + .14f * harmonic(phase, step, 3.0f);
        case 7:
            return .34f * std::sin(x) + .28f * harmonic(phase, step, 3.0f)
                + (.18f + .14f * tone) * harmonic(phase, step, 5.0f)
                + (.20f - .12f * tone) * harmonic(phase, step, 7.0f);
        case 8:
            return .63f * std::sin(x + indexLimit * (1.35f + .8f * tone) * std::sin(2.0f * x))
                + .25f * pulse(phase, step, .29f + .10f * tone);
        default: return .72f * std::sin(x);
    }
}

struct Exciter
{
    float riseScale, decayScale, level, curve, body;
};
constexpr std::array<Exciter, 9> exciters {{
    {1,1,0,1,0}, {.71f,.82f,1.05f,1,.30f}, {.49f,.65f,.91f,1,.13f},
    {2.7f,1.9f,.93f,2,.75f}, {1.31f,.99f,1.1f,1,.51f},
    {.38f,.76f,1.2f,1,.18f}, {4.1f,2.4f,1.15f,3,.54f},
    {.52f,1.08f,1.07f,1,.44f}, {1.10f,1.32f,1.08f,1,.64f}
}};
}
