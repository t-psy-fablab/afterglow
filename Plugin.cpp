#include <juce_audio_processors/juce_audio_processors.h>
#include "Reverb.h"
#include <cstdint>
#include "Bank.h"
#include "RackDSP.h"
#include "ModulesDSP.h"
#include "WetControls.h"
#include "RackProposal.h"
#include "PresetLibrary.h"
#include "DemoPhrases.h"
#if AFTERGLOW_BLOCK_PROFILING
#include "BlockProfile.h"
#endif

namespace
{
constexpr float tau = 6.28318530718f;
struct Patch
{
    float sub, detune, attack, decay, sustain, release, cutoff;
};

constexpr std::array<Patch, 4> patches {{
    { 0.16f, 0.9f, 0.30f, 1.4f, 0.82f, 1.4f, 320 },
    { 0.00f, 3.2f, 1.25f, 2.4f, 0.91f, 2.7f, 880 },
    { 0.00f, 2.7f, 0.06f, 1.0f, 0.39f, 1.8f, 1450 },
    { 0.00f, 3.5f, 2.20f, 2.0f, 0.78f, 3.3f, 2150 }
}};

struct Resonances
{
    std::array<float, 3> ratio;
    std::array<float, 3> onset;
    std::array<float, 3> held;
    std::array<float, 3> seconds;
    float settle, driftRate, driftPitch, gainMotion, contour;
};

constexpr std::array<Resonances, 4> spectra {{
    { { 2, 3, 4 }, { .04f, .13f, 0 }, { .10f, .068f, .014f },
      { 1.35f, .62f, 1.8f }, .48f, 1.7f, .00065f, .095f, .11f },
    { { 2, 3.006f, 4.002f }, { .08f, .070f, .012f }, { .14f, .13f, .044f },
      { 1.4f, 2.6f, 3.9f }, .44f, 1.25f, .00165f, .17f, .12f },
    { { 2.007f, 2.975f, 4.164f }, { .31f, .21f, .15f }, { .081f, .064f, .012f },
      { .85f, .37f, .24f }, .075f, 2.2f, .00125f, .13f, .12f },
    { { 1.998f, 3.016f, 5.017f }, { .065f, .036f, .009f }, { .16f, .10f, .037f },
      { 2.2f, 3.6f, 5.1f }, .65f, 1.65f, .00215f, .21f, .17f }
}};

struct Articulation
{
    std::array<float, 2> ratios, levels, decay, sweep;
    float rise, filterOpening, variation, coupling;
};

// Each preset has its own pitch pair, decay balance and relationship to the held tone.
// Sweep is the initial relative pitch offset, which disappears with the transient.
constexpr std::array<Articulation, 100> attacks {{
    // Basses
    {{2.010f,4.040f},{.240f,.129f},{.105f,.056f},{.001f,-.004f},.007f,.67f,.14f,.014f}, // Grave Anchor
    {{2.024f,4.075f},{.237f,.128f},{.106f,.050f},{.008f,-.008f},.0075f,.66f,.32f,.022f}, // Jaw Cable
    {{1.006f,2.035f},{.072f,.033f},{.220f,.090f},{-.009f,.006f},.028f,.23f,.27f,.052f}, // Furnace Lung
    {{2.998f,5.070f},{.116f,.049f},{.089f,.036f},{.004f,-.013f},.010f,.41f,.28f,.012f}, // Trench Teeth
    {{1.997f,3.173f},{.194f,.120f},{.116f,.061f},{-.003f,.013f},.008f,.52f,.35f,.036f}, // Night Fret
    // Ambiant
    {{2.000f,3.040f},{.150f,.115f},{.700f,.320f},{-.001f,.002f},.085f,.27f,.13f,.010f}, // Cathedral Ash
    {{1.502f,2.508f},{.084f,.087f},{.930f,.490f},{-.014f,.012f},.142f,.17f,.36f,.049f}, // Snow Between Stars
    {{2.005f,4.021f},{.125f,.078f},{.810f,.370f},{.004f,-.006f},.120f,.29f,.23f,.019f}, // Drowned Engine
    {{2.012f,3.031f},{.147f,.112f},{.702f,.319f},{.004f,-.004f},.086f,.26f,.19f,.021f}, // Glass Horizon
    {{2.709f,5.204f},{.085f,.169f},{.560f,.670f},{-.022f,.017f},.111f,.49f,.43f,-.031f}, // Reliquary
    // Melody
    {{2.760f,5.110f},{.190f,.220f},{.135f,.072f},{-.002f,.003f},.006f,.51f,.15f,.006f}, // Porcelain Key
    {{1.996f,3.023f},{.175f,.087f},{.175f,.088f},{-.003f,.007f},.009f,.31f,.29f,.038f}, // Amber Signal
    {{1.999f,3.980f},{.117f,.093f},{.255f,.167f},{-.005f,.006f},.034f,.32f,.21f,.043f}, // Silk Circuit
    {{3.085f,6.225f},{.159f,.166f},{.103f,.044f},{.016f,-.018f},.005f,.61f,.41f,-.018f}, // Wire Petal
    {{2.952f,4.034f},{.152f,.111f},{.243f,.105f},{-.013f,.024f},.024f,.49f,.34f,.037f}, // Moonlit Felt
    // Strong
    {{2.062f,4.716f},{.126f,.070f},{.239f,.070f},{.025f,-.011f},.031f,.39f,.39f,.071f}, // Black Banner
    {{1.981f,3.927f},{.207f,.109f},{.177f,.071f},{-.013f,.015f},.014f,.46f,.34f,.053f}, // Siege Teeth
    {{2.971f,5.076f},{.221f,.169f},{.208f,.092f},{.004f,-.005f},.015f,.58f,.18f,.024f}, // Cobalt Blade
    {{3.012f,5.052f},{.212f,.171f},{.209f,.102f},{-.006f,.007f},.016f,.55f,.21f,.028f}, // Redline Pulse
    {{1.999f,3.018f},{.096f,.074f},{.394f,.240f},{.010f,-.008f},.075f,.22f,.33f,.081f}, // Iron Procession
    // Alien
    {{2.061f,4.799f},{.190f,.164f},{.460f,.234f},{-.058f,.044f},.025f,.51f,.69f,-.046f}, // Event Horizon
    {{2.308f,4.481f},{.196f,.165f},{.468f,.165f},{.034f,-.049f},.014f,.47f,.67f,.061f}, // Shrapnel Choir
    {{2.127f,4.672f},{.209f,.153f},{.524f,.173f},{-.047f,.057f},.020f,.43f,.75f,.036f}, // Parasite Radio
    {{2.260f,4.558f},{.182f,.176f},{.585f,.225f},{.037f,-.068f},.032f,.50f,.71f,-.041f}, // Bone Oracle
    {{2.191f,4.646f},{.203f,.177f},{.431f,.182f},{-.063f,.075f},.017f,.46f,.74f,.042f}, // Third Gravity
    {{1.028f,2.079f},{.104f,.072f},{.056f,.025f},{-.018f,.012f},.005f,.25f,.19f,.056f}, // Seismic Gate
    {{2.107f,3.389f},{.134f,.142f},{.129f,.050f},{.008f,-.023f},.011f,.34f,.44f,.062f}, // Obsidian Finger
    {{2.211f,4.412f},{.110f,.093f},{.885f,.546f},{-.021f,.011f},.172f,.24f,.34f,.031f}, // Boreal Lantern
    {{1.617f,3.227f},{.151f,.104f},{.755f,.386f},{.017f,-.016f},.094f,.36f,.31f,.037f}, // Velvet Ruins
    {{2.481f,5.708f},{.179f,.195f},{.165f,.081f},{-.014f,.020f},.005f,.6f,.37f,.018f}, // Frost Dulcimer
    {{2.918f,4.183f},{.105f,.131f},{.302f,.142f},{.006f,-.010f},.022f,.34f,.22f,.056f}, // Satin Line
    {{2.813f,5.129f},{.182f,.125f},{.284f,.105f},{-.022f,.017f},.039f,.46f,.37f,.077f}, // Breaker Brass
    {{1.984f,6.072f},{.151f,.200f},{.215f,.065f},{.014f,-.031f},.008f,.5f,.39f,.05f}, // Welded Octaves
    {{3.732f,6.632f},{.165f,.184f},{.291f,.198f},{-.085f,.065f},.036f,.53f,.78f,-.032f}, // Signal Larva
    {{1.756f,4.312f},{.123f,.113f},{.795f,.308f},{.048f,-.077f},.123f,.357f,.71f,.018f}, // Gravemoss

    {{1.5f,3.0f},{0.11f,0.07f},{0.084f,0.048f},{-0.006f,-0.009f},0.008f,0.28f,0.19f,0.024f}, // Cable Snap,
    {{2.1293f,4.1894f},{0.122f,0.086f},{0.131f,0.102f},{0.011f,0.013f},0.017f,0.345f,0.282f,0.032f}, // Concrete Servo,
    {{2.7586f,5.3788f},{0.134f,0.102f},{0.178f,0.156f},{-0.016f,0.017f},0.026f,0.41f,0.374f,0.04f}, // Molten Rubber,
    {{3.3879f,3.5752f},{0.146f,0.118f},{0.225f,0.21f},{0.021f,-0.021f},0.035f,0.475f,0.466f,0.048f}, // Octave Furnace,
    {{2.0562f,4.7646f},{0.158f,0.134f},{0.272f,0.264f},{-0.026f,0.025f},0.044f,0.54f,0.558f,0.056f}, // Fret Ash,
    {{2.6855f,5.954f},{0.17f,0.15f},{0.319f,0.318f},{0.031f,0.029f},0.053f,0.605f,0.65f,0.064f}, // Catacomb Pressure,
    {{3.3148f,4.1504f},{0.182f,0.07f},{0.366f,0.048f},{-0.036f,-0.033f},0.062f,0.67f,0.19f,0.072f}, // Grit Pedal,
    {{1.9831f,5.3398f},{0.11f,0.086f},{0.084f,0.102f},{0.041f,0.037f},0.071f,0.28f,0.282f,0.024f}, // Rivet Run,
    {{2.6124f,3.5362f},{0.122f,0.102f},{0.131f,0.156f},{-0.006f,0.041f},0.008f,0.345f,0.374f,0.032f}, // Heavy Silk,
    {{3.2417f,4.7256f},{0.134f,0.118f},{0.178f,0.21f},{0.011f,-0.009f},0.017f,0.41f,0.466f,0.04f}, // Low Voltage,
    {{1.91f,5.915f},{0.146f,0.134f},{0.225f,0.264f},{-0.016f,0.013f},0.026f,0.475f,0.558f,0.048f}, // Pressure Valve,
    {{2.5393f,4.1114f},{0.158f,0.15f},{0.272f,0.318f},{0.021f,0.017f},0.035f,0.54f,0.65f,0.056f}, // Bassglass,
    {{3.1686f,5.3008f},{0.17f,0.07f},{0.319f,0.048f},{-0.026f,-0.021f},0.044f,0.605f,0.19f,0.064f}, // Black Current,
    {{1.8369f,3.4972f},{0.182f,0.086f},{0.366f,0.102f},{0.031f,0.025f},0.053f,0.67f,0.282f,0.072f}, // Long Winter,
    {{2.4662f,4.6866f},{0.11f,0.102f},{0.084f,0.156f},{-0.036f,0.029f},0.062f,0.28f,0.374f,0.024f}, // Crushed Pearl,
    {{3.0955f,5.876f},{0.122f,0.118f},{0.131f,0.21f},{0.041f,-0.033f},0.071f,0.345f,0.466f,0.032f}, // Salt Cathedral,
    {{1.7638f,4.0724f},{0.134f,0.134f},{0.178f,0.264f},{-0.006f,0.037f},0.008f,0.41f,0.558f,0.04f}, // Murmuration,
    {{2.3931f,5.2618f},{0.146f,0.15f},{0.225f,0.318f},{0.011f,0.041f},0.017f,0.475f,0.65f,0.048f}, // Paper Aurora,
    {{3.0224f,3.4582f},{0.158f,0.07f},{0.272f,0.048f},{-0.016f,-0.009f},0.026f,0.54f,0.19f,0.056f}, // Tape Orchard,
    {{1.6907f,4.6476f},{0.17f,0.086f},{0.319f,0.102f},{0.021f,0.013f},0.035f,0.605f,0.282f,0.064f}, // Cavern Thread,
    {{2.32f,5.837f},{0.182f,0.102f},{0.366f,0.156f},{-0.026f,0.017f},0.044f,0.67f,0.374f,0.072f}, // After the Siren,
    {{2.9493f,4.0334f},{0.11f,0.118f},{0.084f,0.21f},{0.031f,-0.021f},0.053f,0.28f,0.466f,0.024f}, // North Window,
    {{1.6176f,5.2228f},{0.122f,0.134f},{0.131f,0.264f},{-0.036f,0.025f},0.062f,0.345f,0.558f,0.032f}, // The Slow Clock,
    {{2.2469f,3.4192f},{0.134f,0.15f},{0.178f,0.318f},{0.041f,0.029f},0.071f,0.41f,0.65f,0.04f}, // Inland Halo,
    {{2.8762f,4.6086f},{0.146f,0.07f},{0.225f,0.048f},{-0.006f,-0.033f},0.008f,0.475f,0.19f,0.048f}, // Carbon Rain,
    {{1.5445f,5.798f},{0.158f,0.086f},{0.272f,0.102f},{0.011f,0.037f},0.017f,0.54f,0.282f,0.056f}, // Cold Mercury,
    {{2.1738f,3.9944f},{0.17f,0.102f},{0.319f,0.156f},{-0.016f,0.041f},0.026f,0.605f,0.374f,0.064f}, // Winter Spinet,
    {{2.8031f,5.1838f},{0.182f,0.118f},{0.366f,0.21f},{0.021f,-0.009f},0.035f,0.67f,0.466f,0.072f}, // Dusk Clarion,
    {{3.4324f,3.3802f},{0.11f,0.134f},{0.084f,0.264f},{-0.026f,0.013f},0.044f,0.28f,0.558f,0.024f}, // Pearl Hammer,
    {{2.1007f,4.5696f},{0.122f,0.15f},{0.131f,0.318f},{0.031f,0.017f},0.053f,0.345f,0.65f,0.032f}, // Fallow Keys,
    {{2.73f,5.759f},{0.134f,0.07f},{0.178f,0.048f},{-0.036f,-0.021f},0.062f,0.41f,0.19f,0.04f}, // Lilac Circuit,
    {{3.3593f,3.9554f},{0.146f,0.086f},{0.225f,0.102f},{0.041f,0.025f},0.071f,0.475f,0.282f,0.048f}, // Silver Rosin,
    {{2.0276f,5.1448f},{0.158f,0.102f},{0.272f,0.156f},{-0.006f,0.029f},0.008f,0.54f,0.374f,0.056f}, // Bright Thread,
    {{2.6569f,3.3412f},{0.17f,0.118f},{0.319f,0.21f},{0.011f,-0.033f},0.017f,0.605f,0.466f,0.064f}, // Sunken Felt,
    {{3.2862f,4.5306f},{0.182f,0.134f},{0.366f,0.264f},{-0.016f,0.037f},0.026f,0.67f,0.558f,0.072f}, // Lacquered Bell,
    {{1.9545f,5.72f},{0.11f,0.15f},{0.084f,0.318f},{0.021f,0.041f},0.035f,0.28f,0.65f,0.024f}, // Moth Strings,
    {{2.5838f,3.9164f},{0.122f,0.07f},{0.131f,0.048f},{-0.026f,-0.009f},0.044f,0.345f,0.19f,0.032f}, // Soft Anthem,
    {{3.2131f,5.1058f},{0.134f,0.086f},{0.178f,0.102f},{0.031f,0.013f},0.053f,0.41f,0.282f,0.04f}, // Porch Light,
    {{1.8814f,3.3022f},{0.146f,0.102f},{0.225f,0.156f},{-0.036f,0.017f},0.062f,0.475f,0.374f,0.048f}, // Brass Petal,
    {{2.5107f,4.4916f},{0.158f,0.118f},{0.272f,0.21f},{0.041f,-0.021f},0.071f,0.54f,0.466f,0.056f}, // Rift Crown,
    {{3.14f,5.681f},{0.17f,0.134f},{0.319f,0.264f},{-0.006f,0.025f},0.008f,0.605f,0.558f,0.064f}, // Red Siren,
    {{1.8083f,3.8774f},{0.182f,0.15f},{0.366f,0.318f},{0.011f,0.029f},0.017f,0.67f,0.65f,0.072f}, // Crank Lead,
    {{2.4376f,5.0668f},{0.11f,0.07f},{0.084f,0.048f},{-0.016f,-0.033f},0.026f,0.28f,0.19f,0.024f}, // Steel Anthem,
    {{3.0669f,3.2632f},{0.122f,0.086f},{0.131f,0.102f},{0.021f,0.037f},0.035f,0.345f,0.282f,0.032f}, // Magma Pulse,
    {{1.7352f,4.4526f},{0.134f,0.102f},{0.178f,0.156f},{-0.026f,0.041f},0.044f,0.41f,0.374f,0.04f}, // Black Treble,
    {{2.3645f,5.642f},{0.146f,0.118f},{0.225f,0.21f},{0.031f,-0.009f},0.053f,0.475f,0.466f,0.048f}, // Lead Rivet,
    {{2.9938f,3.8384f},{0.158f,0.134f},{0.272f,0.264f},{-0.036f,0.013f},0.062f,0.54f,0.558f,0.056f}, // Violet Riot,
    {{1.6621f,5.0278f},{0.17f,0.15f},{0.319f,0.318f},{0.041f,0.017f},0.071f,0.605f,0.65f,0.064f}, // Pylon Organ,
    {{2.2914f,3.2242f},{0.182f,0.07f},{0.366f,0.048f},{-0.006f,-0.021f},0.008f,0.67f,0.19f,0.072f}, // Serrated Wing,
    {{2.9207f,4.4136f},{0.11f,0.086f},{0.084f,0.102f},{0.011f,0.025f},0.017f,0.28f,0.282f,0.024f}, // Oxide Call,
    {{1.589f,5.603f},{0.122f,0.102f},{0.131f,0.156f},{-0.016f,0.029f},0.026f,0.345f,0.374f,0.032f}, // Hammer Sky,
    {{2.2183f,3.7994f},{0.134f,0.118f},{0.178f,0.21f},{0.021f,-0.033f},0.035f,0.41f,0.466f,0.04f}, // Tectonic Arc,
    {{2.8476f,4.9888f},{0.146f,0.134f},{0.225f,0.264f},{-0.026f,0.037f},0.044f,0.475f,0.558f,0.048f}, // Pond of Teeth,
    {{1.5159f,3.1852f},{0.158f,0.15f},{0.272f,0.318f},{0.031f,0.041f},0.053f,0.54f,0.65f,0.056f}, // Brittle Satellites,
    {{2.1452f,4.3746f},{0.17f,0.07f},{0.319f,0.048f},{-0.036f,-0.009f},0.062f,0.605f,0.19f,0.064f}, // Mouth of Glass,
    {{2.7745f,5.564f},{0.182f,0.086f},{0.366f,0.102f},{0.041f,0.013f},0.071f,0.67f,0.282f,0.072f}, // Dead Frequency,
    {{3.4038f,3.7604f},{0.11f,0.102f},{0.084f,0.156f},{-0.006f,0.017f},0.008f,0.28f,0.374f,0.024f}, // Ember Larvae,
    {{2.0721f,4.9498f},{0.122f,0.118f},{0.131f,0.21f},{0.011f,-0.021f},0.017f,0.345f,0.466f,0.032f}, // Blue Distortion,
    {{2.7014f,3.1462f},{0.134f,0.134f},{0.178f,0.264f},{-0.016f,0.025f},0.026f,0.41f,0.558f,0.04f}, // Tuning Spiders,
    {{3.3307f,4.3356f},{0.146f,0.15f},{0.225f,0.318f},{0.021f,0.029f},0.035f,0.475f,0.65f,0.048f}, // Negative Tides,
    {{1.999f,5.525f},{0.158f,0.07f},{0.272f,0.048f},{-0.026f,-0.033f},0.044f,0.54f,0.19f,0.056f}, // Paper Instinct,
    {{2.6283f,3.7214f},{0.17f,0.086f},{0.319f,0.102f},{0.031f,0.037f},0.053f,0.605f,0.282f,0.064f}, // Grainless Storm,
    {{3.2576f,4.9108f},{0.182f,0.102f},{0.366f,0.156f},{-0.036f,0.041f},0.062f,0.67f,0.374f,0.072f}, // Clock of Bone,
    {{1.9259f,3.1072f},{0.11f,0.118f},{0.084f,0.21f},{0.041f,-0.009f},0.071f,0.28f,0.466f,0.024f}, // The Last Antenna,
    {{2.5552f,4.2966f},{0.122f,0.134f},{0.131f,0.264f},{-0.006f,0.013f},0.008f,0.345f,0.558f,0.032f}, // Phantom Winch
}};

constexpr std::array<Articulation, 4> legacyAttacks {{
    {{2.01f,4.04f},{.24f,.13f},{.105f,.055f},{0,0},.007f,.68f,.12f,0},
    {{2.00f,3.04f},{.15f,.115f},{.70f,.32f},{0,0},.085f,.27f,.12f,0},
    {{2.76f,5.11f},{.19f,.22f},{.135f,.072f},{0,0},.006f,.51f,.12f,0},
    {{1.996f,3.072f},{.12f,.096f},{.83f,.43f},{0,0},.103f,.24f,.14f,.015f}
}};

static_assert(attacks.size() == bank::sounds.size());

float randomBipolar(std::uint32_t& state)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return static_cast<float>(state >> 8) * (2.0f / 16777216.0f) - 1.0f;
}

struct Drift
{
    void reset(std::uint32_t& random, float speed)
    {
        from = 0.0f;
        to = randomBipolar(random);
        position = 0.0f;
        step = speed * (1.0f + 0.48f * randomBipolar(random));
    }

    float next(std::uint32_t& random, float speed, int mode)
    {
        if (mode == 0) return 0.0f;
        if (mode == 5) return to;
        if (position >= 1.0f)
        {
            position -= 1.0f;
            from = to;
            const float draw = randomBipolar(random);
            to = mode == 2 ? std::clamp(to * .83f + draw * .47f, -1.0f, 1.0f)
                           : mode == 4 && std::abs(draw) < .57f ? 0.0f : draw;
            step = speed * (1.0f + 0.48f * randomBipolar(random));
        }
        const float ramp = mode == 3 ? std::min(position * 5.2f, 1.0f) : position;
        float value = from + ramp * ramp * (3.0f - 2.0f * ramp) * (to - from);
        if (mode == 4)
            value = to * (1.0f - std::abs(2.0f * ramp - 1.0f))
                       * (1.0f - std::abs(2.0f * ramp - 1.0f));
        position += step;
        return value;
    }

    float from = 0, to = 0, position = 0, step = 0;
};

struct Values
{
    int shape = 1;
    int variant = 0;
    int oscillator = 0, exciter = 1, motion = 1;
    float attack = 1, release = 1, movement = 0.45f, tone = 1, drive = 0;
    std::array<float, modules::count> module {};
    float param(modules::Parameter id) const { return module[id]; }
    int choice(modules::Parameter id) const { return static_cast<int>(module[id]); }
    bool enabled(modules::Parameter id) const { return module[id] >= .5f; }
};

struct Sound final : juce::SynthesiserSound
{
    bool appliesToNote(int) override { return true; }
    bool appliesToChannel(int) override { return true; }
};

class Voice final : public juce::SynthesiserVoice
{
public:
    Voice(const Values& parameters, std::uint32_t seedIn) : settings(parameters), seed(seedIn) {}
    void resetSequence() { sequence = seed; }
    bool canPlaySound(juce::SynthesiserSound* s) override { return dynamic_cast<Sound*>(s) != nullptr; }

    void startNote(int note, float velocity, juce::SynthesiserSound*, int wheel) override
    {
        const auto shape = static_cast<size_t>(settings.shape);
        patch = patches[shape];
        spectrum = spectra[shape];
        oscillatorModel = settings.oscillator;
        exciterModel = settings.exciter;
        motionModel = settings.motion;
        const auto behavior = rack::exciters[static_cast<size_t>(exciterModel)];
        color = settings.variant > 0 ? bank::sounds[static_cast<size_t>(settings.variant - 1)].color
                                     : bank::Color {0, 0, 0, 0, 0, 1, 0, 0};
        articulation = settings.variant > 0 ? attacks[static_cast<size_t>(settings.variant - 1)]
                                            : legacyAttacks[shape];
        for (size_t i = 0; i < spectrum.ratio.size(); ++i)
            spectrum.ratio[i] += color.stretch * (0.27f + 0.30f * static_cast<float>(i));
        frequency = static_cast<float>(juce::MidiMessage::getMidiNoteInHertz(note));
        level = 0.135f * std::sqrt(velocity);
        const float rate = static_cast<float>(getSampleRate());
        const auto resetMix = [rate](auto& value, float initial)
        {
            value.reset(rate, .008);
            value.setCurrentAndTargetValue(initial);
        };
        resetMix(exciterMix, exciterTarget());
        resetMix(motionMix, settings.enabled(modules::motionEnabled) ? 1.0f : 0.0f);
        resetMix(envelopeMix, settings.enabled(modules::envelopeEnabled) ? 1.0f : 0.0f);
        resetMix(filterMix, settings.enabled(modules::filterEnabled) ? 1.0f : 0.0f);
        resetMix(drivePower, settings.enabled(modules::driveEnabled) ? 1.0f : 0.0f);
        gate.reset(rate, .008);
        gate.setCurrentAndTargetValue(0.0f);
        gate.setTargetValue(1.0f);
        driftSpeed = color.drift * spectrum.driftRate / rate;
        randomBipolar(sequence);
        random = sequence;
        commonDrift.reset(random, driftSpeed);
        sideDrift.reset(random, driftSpeed * 1.49f);
        colourDrift.reset(random, driftSpeed * 0.68f);
        filter = {};
        resonantFilter = {};
        subPhase = motionFade = strikeRise = motionLag = secondaryPhase = 0.0f;
        strikeFilter = {};
        const float defaultAttack = patch.attack * 1000.0f;
        const float gesture = std::clamp(settings.param(modules::attack) / defaultAttack, 0.25f, 2.0f);
        const float force = velocity * (0.84f + 0.16f * velocity);
        strikeRiseStep = 1.0f - std::exp(-1.0f / (rate * articulation.rise * gesture * behavior.riseScale));
        strikeReleaseStep = std::exp(-1.0f / (rate * 0.075f));
        strikeRelease = 1.0f;
        strikeFade = 1.0f;
        for (size_t i = 0; i < strikePhase.size(); ++i)
        {
            strikePhase[i] = (0.03f + 0.12f * articulation.variation) * randomBipolar(random);
            if (strikePhase[i] < 0.0f)
                strikePhase[i] += 1.0f;
            strikeRatio[i] = articulation.ratios[i]
                * (1.0f + 0.012f * articulation.variation * randomBipolar(random)
                   + color.stretch * (i == 0 ? 0.12f : 0.22f));
            strikeWeight[i] = behavior.level * articulation.levels[i] * (0.46f + 0.70f * force)
                              * (1.0f + color.articulation * (i == 0 ? 0.45f : 1.1f))
                              * (1.0f + 0.30f * articulation.variation * randomBipolar(random));
            const float length = articulation.decay[i] * behavior.decayScale * std::sqrt(gesture)
                                 * (1.0f + 0.26f * articulation.variation * randomBipolar(random));
            strikeDecay[i] = std::exp(-1.0f / (rate * length));
            strikeGlide[i] = articulation.sweep[i] * (0.64f + 0.36f * force);
        }
        settleStep = 1.0f - std::exp(-1.0f / (rate * spectrum.settle));
        contour = 1.0f;
        contourDecay = std::exp(-1.0f / (rate * (shape == 0 ? 1.9f : 2.8f)));
        for (size_t ch = 0; ch < phase.size(); ++ch)
        {
            const float p = ch == 0 ? 0.0f : shape == 0 ? 0.18f : 0.035f * randomBipolar(random);
            phase[ch][0] = p;
            for (size_t i = 0; i < spectrum.ratio.size(); ++i)
            {
                phase[ch][i + 1] = p * spectrum.ratio[i];
                modeDecay[i] = std::exp(-1.0f / (rate * spectrum.seconds[i]));
                modeEnvelope[i] = 1.0f;
            }
        }
        envelope.start(rate, settings.choice(modules::envelope), settings.param(modules::attack),
                       settings.param(modules::decay), settings.param(modules::sustain),
                       settings.param(modules::release), settings.param(modules::hold),
                       settings.param(modules::curve));
        pitchWheelMoved(wheel);
    }

    void stopNote(float, bool allowTail) override
    {
        if (allowTail)
        {
            envelope.noteOff();
            const auto currentGate = gate.getCurrentValue();
            gate.reset(getSampleRate(), .012);
            gate.setCurrentAndTargetValue(currentGate);
            gate.setTargetValue(0.0f);
            strikeRelease = strikeReleaseStep;
        }
        else
        {
            envelope.reset();
            clearCurrentNote();
        }
    }

    void pitchWheelMoved(int position) override
    {
        pitch = std::exp2(static_cast<float>(position - 8192) / 49152.0f);
    }

    void controllerMoved(int, int) override {}

    void renderNextBlock(juce::AudioBuffer<float>& out, int start, int count) override
    {
        const float rate = static_cast<float>(getSampleRate());
        const auto behavior = rack::exciters[static_cast<size_t>(exciterModel)];
        const float cutoff = std::min(settings.param(modules::cutoff), rate * .42f);
        const float filterStep = 1.0f - std::exp(-tau * cutoff / rate);
        const float g = std::tan(3.14159265f * cutoff / rate);
        const int filterType = settings.choice(modules::filter);
        const float resonance = settings.param(modules::resonance);
        const float damping = 1.414214f - 1.14f * resonance;
        const float driven = 1.0f + 2.0f * settings.drive;
        const int driveType = settings.choice(modules::drive);
        const float driveMix = settings.param(modules::driveMix);
        const float base = frequency * pitch / rate;
        const float detune = std::exp2((patch.detune + 7.0f * color.spread) / 1200.0f);
        const float movement = settings.movement;
        exciterMix.setTargetValue(exciterTarget());
        motionMix.setTargetValue(settings.enabled(modules::motionEnabled) ? 1.0f : 0.0f);
        envelopeMix.setTargetValue(settings.enabled(modules::envelopeEnabled) ? 1.0f : 0.0f);
        filterMix.setTargetValue(settings.enabled(modules::filterEnabled) ? 1.0f : 0.0f);
        drivePower.setTargetValue(settings.enabled(modules::driveEnabled) ? 1.0f : 0.0f);
        constexpr std::array<float, 3> colourSensitivity { .19f, -.34f, .42f };
        std::array<float, 3> bandLimit {};
        for (size_t mode = 0; mode < bandLimit.size(); ++mode)
            bandLimit[mode] = std::clamp((0.45f - base * spectrum.ratio[mode]) / 0.10f, 0.0f, 1.0f);
        std::array<float, 2> strikeLimit {};
        for (size_t mode = 0; mode < strikeLimit.size(); ++mode)
            strikeLimit[mode] = std::clamp((0.45f - base * strikeRatio[mode]
                                             * (1.0f + std::max(0.0f, strikeGlide[mode]))) / 0.12f, 0.0f, 1.0f);
        for (int i = start; i < start + count; ++i)
        {
            const float shapedEnvelope = envelope.next();
            const float keyGate = gate.getNextValue();
            const float envelopeBlend = envelopeMix.getNextValue();
            const float amplitude = blend(keyGate, shapedEnvelope, envelopeBlend) * level;
            if ((envelopeBlend == 1.0f || keyGate == 0.0f) && !envelope.isActive())
            {
                clearCurrentNote();
                break;
            }
            if (envelopeBlend == 0.0f && keyGate == 0.0f)
            {
                clearCurrentNote();
                break;
            }
            motionFade += settleStep * (1.0f - motionFade);
            const float depth = movement * motionFade * motionMix.getNextValue();
            const float excitationGain = exciterMix.getNextValue();
            const float filterBlend = filterMix.getNextValue();
            const float driveBlend = driveMix * drivePower.getNextValue();
            const float drift = commonDrift.next(random, driftSpeed, motionModel) * depth;
            const float spread = sideDrift.next(random, driftSpeed * 1.49f, motionModel) * depth;
            const float colour = colourDrift.next(random, driftSpeed * 0.68f, motionModel) * depth;
            const float shared = (patch.sub + color.body) * std::sin(tau * subPhase);
            strikeRise += strikeRiseStep * (1.0f - strikeRise);
            strikeFade *= strikeRelease;
            float excitation = 0.0f;
            for (size_t mode = 0; mode < strikePhase.size(); ++mode)
            {
                if (strikeWeight[mode] * strikeFade > 0.00005f)
                    excitation += strikeLimit[mode] * strikeWeight[mode] * std::sin(tau * strikePhase[mode]);
                strikeWeight[mode] *= strikeDecay[mode];
                const float harmonicStep = base * strikeRatio[mode] * (1.0f + strikeGlide[mode]);
                strikeGlide[mode] *= strikeDecay[mode] * strikeDecay[mode];
                advance(strikePhase[mode], harmonicStep);
            }
            float excitationShape = strikeRise;
            if (behavior.curve >= 2.0f) excitationShape *= strikeRise;
            if (behavior.curve >= 3.0f) excitationShape *= strikeRise;
            if (exciterModel == 7)
            {
                motionLag += 0.0007f * (strikeRise - motionLag);
                excitationShape *= 0.49f + 2.7f * std::max(0.0f, strikeRise - motionLag);
            }
            if (exciterModel == 8)
                excitation *= 0.67f + 0.33f * std::sin(tau * (strikePhase[0] - strikePhase[1]));
            excitation *= excitationShape * strikeFade;
            const float strikeCutoff = std::min(0.99f, filterStep * (1.0f + articulation.filterOpening));
            std::array<float, 3> weights {};
            for (size_t mode = 0; mode < weights.size(); ++mode)
            {
                modeEnvelope[mode] *= modeDecay[mode];
                const float held = spectrum.held[mode];
                weights[mode] = bandLimit[mode] * (held + modeEnvelope[mode] * (spectrum.onset[mode] - held))
                                * (1.0f + colourSensitivity[mode] * colour);
            }
            const float gain = amplitude * (1.0f - spectrum.contour * (1.0f - contour))
                               * (1.0f + spectrum.gainMotion * drift);
            const float resonantBody = articulation.coupling * strikeRise * strikeFade
                                       * std::max(std::abs(strikeWeight[0]), std::abs(strikeWeight[1])) * 4.0f;
            const float movingFilter = std::min(0.99f, filterStep * (1.0f + 0.22f * colour + resonantBody * excitationGain));
            for (size_t ch = 0; ch < phase.size(); ++ch)
            {
                const float side = ch == 0 ? 1.0f : -1.0f;
                const float step = base * (ch == 0 ? detune : 1.0f / detune)
                                   * (1.0f + (spectrum.driftPitch + 0.0007f * color.spread) * (drift + 0.77f * side * spread));
                auto& phases = phase[ch];
                const float xPhase = phases[0];
                const float aux = secondaryPhase + (ch == 0 ? 0.0f : .19f);
                const float second = wrapPhase(aux);
                const float tone = std::clamp((settings.tone - 0.3f) / 2.2f + colour * .43f
                                              + .17f * color.phaseMod, 0.0f, 1.0f);
                float raw;
                if (oscillatorModel == 0 && color.phaseMod > 0.0f)
                {
                    const float phaseOffset = color.phaseMod * std::clamp(1.0f - 6.0f * step, 0.0f, 1.0f)
                        * (1.0f + .54f * colour) * std::sin(tau * phases[2]);
                    raw = .72f * std::sin(tau * xPhase + phaseOffset) + shared;
                }
                else
                {
                    raw = rack::oscillator(oscillatorModel, xPhase, second, step, tone) + shared;
                }
                if (oscillatorModel == 0)
                {
                    if (color.saw > 0.0f)
                        raw += color.saw * rack::saw(xPhase, step);
                    if (color.pulse > 0.0f)
                        raw += color.pulse * rack::pulse(xPhase, step, .44f + .14f * colour);
                }
                advance(phases[0], step);
                for (size_t mode = 0; mode < weights.size(); ++mode)
                {
                    if (weights[mode] > 0.0f)
                        raw += weights[mode] * (oscillatorModel == 0 ? 1.0f : .47f) * std::sin(tau * phases[mode + 1]);
                    advance(phases[mode + 1], step * spectrum.ratio[mode]);
                }
                filter[ch] += movingFilter * (raw - filter[ch]);
                const float shaped = (filterType == 0 && resonance == 0.0f) ? filter[ch]
                    : resonantFilter[ch].process(raw, g, damping, filterType);
                const float filtered = blend(raw, shaped, filterBlend);
                strikeFilter[ch] += strikeCutoff * (excitation * (1.0f + behavior.body * 0.16f * raw) - strikeFilter[ch]);
                const float attackSignal = strikeFilter[ch] * (1.0f + side * 0.08f * spread);
                const float scaledAttack = attackSignal * excitationGain;
                const float clean = gain * filtered + level * scaledAttack;
                float colored = clean;
                if (driveBlend > 0.0f && settings.drive > 0.0f)
                {
                    if (driveType == 0)
                        colored = clean * driven / (1.0f + settings.drive * driven * std::abs(filtered + scaledAttack));
                    else
                    {
                        const float excite = clean / std::max(level, .025f) * (1.0f + 5.0f * settings.drive);
                        const float shaped = driveType == 1 ? std::sin(excite) : std::clamp(excite, -1.0f, 1.0f);
                        colored = clean + settings.drive * (level * shaped - clean);
                    }
                }
                out.addSample(static_cast<int>(ch), i, clean + driveBlend * (colored - clean));
            }
            advance(subPhase, base * 0.5f);
            const float ratio = oscillatorModel == 4 ? 2.713f : oscillatorModel == 6 ? 1.618f : 1.006f;
            advance(secondaryPhase, base * ratio * (1.0f + drift * .002f));
            contour *= contourDecay;
        }
    }

private:
    float exciterTarget() const
    {
        return settings.enabled(modules::exciterEnabled) ? 2.0f * settings.param(modules::exciterAmount) : 0.0f;
    }

    static float blend(float dry, float wet, float amount)
    {
        if (amount == 1.0f) return wet;
        if (amount == 0.0f) return dry;
        return dry + amount * (wet - dry);
    }

    static float blep(float phase, float step)
    {
        if (phase < step)
        {
            const float edge = phase / step;
            return 2.0f * edge - edge * edge - 1.0f;
        }
        if (phase > 1.0f - step)
        {
            const float edge = (phase - 1.0f) / step;
            return edge * edge + 2.0f * edge + 1.0f;
        }
        return 0.0f;
    }

    static float wrapPhase(float value)
    {
        if (value >= 0.0f && value < 2.0f)
            return value < 1.0f ? value : value - 1.0f;
        return value - std::floor(value);
    }

    static void advance(float& phaseValue, float step)
    {
        phaseValue = wrapPhase(phaseValue + step);
    }

    const Values& settings;
    const std::uint32_t seed;
    std::uint32_t sequence = 1, random = 1;
    Patch patch {};
    Resonances spectrum {};
    bank::Color color {};
    modules::Envelope envelope;
    juce::SmoothedValue<float> exciterMix, motionMix, envelopeMix, filterMix, drivePower, gate;
    std::array<modules::StateFilter, 2> resonantFilter;
    Drift commonDrift, sideDrift, colourDrift;
    std::array<std::array<float, 4>, 2> phase {};
    std::array<float, 3> modeEnvelope {}, modeDecay {};
    std::array<float, 2> filter {};
    float frequency = 0, level = 0, pitch = 1, subPhase = 0;
    float driftSpeed = 0, motionFade = 0, settleStep = 0, contour = 1, contourDecay = 1;
    Articulation articulation {};
    std::array<float, 2> strikePhase {}, strikeRatio {}, strikeWeight {}, strikeDecay {}, strikeGlide {}, strikeFilter {};
    float strikeRise = 0, strikeRiseStep = 0, strikeFade = 1, strikeRelease = 1, strikeReleaseStep = 1;
    float motionLag = 0, secondaryPhase = 0;
    int oscillatorModel = 0, exciterModel = 1, motionModel = 1;
};

constexpr std::array<const char*, 11> ids { "source", "attack", "release", "movement",
    "tone", "drive", "delay", "feedback", "echo", "space", "level" };
constexpr std::array<std::array<float, 10>, 4> presets {{
    { 0.72f, 0.85f, 0.16f, 0.76f, 0.13f, 190, 0.15f, 0.04f, 0.10f, 0.80f },
    { 1.26f, 1.10f, 0.67f, 0.72f, 0.05f, 320, 0.28f, 0.12f, 0.37f, 0.66f },
    { 0.79f, 0.87f, 0.34f, 0.95f, 0.08f, 275, 0.36f, 0.25f, 0.34f, 0.61f },
    { 1.16f, 1.31f, 0.78f, 0.83f, 0.02f, 420, 0.41f, 0.22f, 0.49f, 0.60f }
}};
constexpr std::array<const char*, 4> patchNames { "Basse", "Nappe", "Chime", "Halo" };

juce::String parameterId(size_t control, int channel)
{
    if (channel == 0)
        return ids[control];
    return juce::String(ids[control]) + "_" + juce::String(channel + 1);
}

juce::String variantId(int channel) { return "bank_" + juce::String(channel + 1); }
constexpr int outputCount = 16;
juce::String outputId(int part) { return "audio_output_" + juce::String(part + 1); }
juce::String outputNumber(int bus) { return juce::String(bus + 1).paddedLeft('0', 2); }
juce::Identifier userSoundId(int channel) { return juce::Identifier("userSound" + juce::String(channel + 1)); }

juce::String rackId(size_t control, int channel)
{
    constexpr std::array<const char*, 3> names { "oscillator_", "exciter_", "motion_" };
    return juce::String(names[control]) + juce::String(channel + 1);
}

int defaultVariant(int channel)
{
    constexpr std::array<int, 4> defaults { 1, 6, 11, 7 };
    return channel < 4 ? defaults[static_cast<size_t>(channel)] : 6;
}

juce::String moduleId(modules::Parameter id, int channel)
{
    return juce::String(modules::specs[id].id) + "_" + juce::String(channel + 1);
}

float moduleDefault(modules::Parameter id, int shape, float attack, float release, float brightness,
                    int variant = 0)
{
    if (id >= modules::exciterAmount)
        return modules::specs[id].initial;
    if (variant > 25)
    {
        const auto& setup = bank::modulePresets[static_cast<size_t>(variant - 26)];
        const std::array<float, modules::exciterAmount> values {
            static_cast<float>(setup.envelope), setup.attack, setup.decay, setup.sustain, setup.release,
            setup.hold, setup.curve, static_cast<float>(setup.filter), setup.cutoff, setup.resonance,
            static_cast<float>(setup.drive), setup.mix, static_cast<float>(setup.delay),
            static_cast<float>(setup.reverb), setup.pre, setup.hp, setup.lp, setup.mid, setup.cut,
            static_cast<float>(setup.master), setup.width
        };
        return values[id];
    }
    const auto& patch = patches[static_cast<size_t>(shape)];
    switch (id)
    {
        case modules::attack: return patch.attack * attack * 1000;
        case modules::decay: return patch.decay * 1000;
        case modules::sustain: return patch.sustain;
        case modules::release: return patch.release * release * 1000;
        case modules::cutoff: return patch.cutoff * brightness;
        default: return modules::specs[id].initial;
    }
}

class Part
{
public:
    Part(juce::AudioProcessorValueTreeState& state, int channel)
    {
        for (size_t i = 0; i < controls.size(); ++i)
            controls[i] = state.getRawParameterValue(parameterId(i, channel));
        variant = state.getRawParameterValue(variantId(channel));
        for (size_t i = 0; i < moduleValues.size(); ++i)
            moduleValues[i] = state.getRawParameterValue(moduleId(static_cast<modules::Parameter>(i), channel));
        for (size_t i = 0; i < routing.size(); ++i)
            routing[i] = state.getRawParameterValue(rackId(i, channel));
        for (int i = 0; i < 10; ++i)
            synth.addVoice(new Voice(values, 0x9e3779b9u * static_cast<std::uint32_t>(channel * 10 + i + 1)));
        synth.addSound(new Sound);
    }

    void auditionFrom(const Part& source)
    {
        controls = source.controls;
        variant = source.variant;
        routing = source.routing;
        moduleValues = source.moduleValues;
        synth.allNotesOff(0, false);
        tailSamples = quietSamples = 0;
        reverbWasRunning = false;
        position = 0;
        validDelaySamples = 0;
        resetDelayTime = true;
        reverb.clear();
        bloomEq.clear();
    }

    void prepare(double rate)
    {
        synth.setCurrentPlaybackSampleRate(rate);
        synth.allNotesOff(0, false);
        for (int i = 0; i < synth.getNumVoices(); ++i)
            static_cast<Voice*>(synth.getVoice(i))->resetSequence();
        reverb.prepare(rate, 2);
        reverb.setDampingForRate(rate);
        bloomEq.prepare(rate, bloomSettings());
        sampleRate = rate;
        position = 0;
        tailSamples = quietSamples = 0;
        reverbWasRunning = false;
        for (auto& channel : delay) channel.assign(static_cast<size_t>(rate * modules::maximumDelaySeconds) + 2, 0.0f);
        validDelaySamples = delay[0].size();
        resetDelayTime = true;
        const float delayStart = static_cast<float>(rate * controls[6]->load() / 1000.0);
        time.reset(rate, 0.10);
        width.reset(rate, .035);
        width.setCurrentAndTargetValue(moduleValues[modules::master]->load() > .5f
                                      ? 0.0f : moduleValues[modules::width]->load());
        time.setCurrentAndTargetValue(delayStart);
        for (size_t i = 0; i < mix.size(); ++i)
        {
            mix[i].reset(rate, 0.025);
            mix[i].setCurrentAndTargetValue(effectMixTarget(i));
        }
    }

    bool render(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, double bpm)
    {
        bool voicesActive = false;
        for (int i = 0; i < synth.getNumVoices(); ++i)
            voicesActive |= synth.getVoice(i)->isVoiceActive();
        const bool inputActive = voicesActive || !midi.isEmpty();
        if (inputActive)
        {
            tailSamples = static_cast<int>(sampleRate * 18.0);
            quietSamples = 0;
        }
        if (tailSamples <= 0)
            return false;
        tailSamples -= buffer.getNumSamples();
        juce::ScopedNoDenormals noDenormals;
        values = { static_cast<int>(controls[0]->load()), static_cast<int>(variant->load()),
            static_cast<int>(routing[0]->load()), static_cast<int>(routing[1]->load()),
            static_cast<int>(routing[2]->load()), controls[1]->load(),
            controls[2]->load(), controls[3]->load(), controls[4]->load(), controls[5]->load() };
        for (size_t i = 0; i < moduleValues.size(); ++i)
            values.module[i] = moduleValues[i]->load();
        buffer.clear();
#if AFTERGLOW_BLOCK_PROFILING
        const auto beforeVoices = blockProfile::Clock::now();
#endif
        synth.renderNextBlock(buffer, midi, 0, buffer.getNumSamples());
#if AFTERGLOW_BLOCK_PROFILING
        const auto afterVoices = blockProfile::Clock::now();
        if (blockProfile::current != nullptr)
            blockProfile::current->voices += afterVoices - beforeVoices;
#endif
        const int echoType = values.choice(modules::delay);
        const float timeMs = echoType == 2 ? std::min(150.0f, controls[6]->load()) : controls[6]->load();
        const auto delaySamples = static_cast<float>(values.enabled(modules::delaySync)
            ? sampleRate * 60.0 * modules::delayBeats[static_cast<size_t>(values.choice(modules::delayDivision))] / bpm
            : sampleRate * timeMs / 1000.0);
        if (resetDelayTime)
        {
            time.setCurrentAndTargetValue(delaySamples);
            resetDelayTime = false;
        }
        else time.setTargetValue(delaySamples);
        if (inputActive && values.enabled(modules::delayEnabled) && controls[7]->load() > .65f)
            tailSamples = static_cast<int>(sampleRate * 90.0);
        width.setTargetValue(values.choice(modules::master) == 1 ? 0.0f : values.param(modules::width));
        for (size_t i = 0; i < mix.size(); ++i)
            mix[i].setTargetValue(effectMixTarget(i));
        const int space = values.choice(modules::reverb);
        const bool runReverb = mix[2].isSmoothing() || mix[2].getCurrentValue() != 0.0f;
        if (runReverb)
        {
            reverb.setMode(space == 0 ? (values.shape == 0 ? 0 : 2) : space - 1);
            if (space > 0)
                bloomEq.setTargets(bloomSettings());
        }
        else if (reverbWasRunning)
        {
            reverb.clear();
            bloomEq.clear();
        }
        reverbWasRunning = runReverb;
        float tailPeak = 0.0f;
        auto* left = buffer.getWritePointer(0);
        auto* right = buffer.getWritePointer(1);
        const auto length = delay[0].size();
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const float samples = time.getNextValue();
            const auto offset = static_cast<size_t>(samples);
            const auto first = position >= offset ? position - offset : position + length - offset;
            const auto second = first == 0 ? length - 1 : first - 1;
            const float fraction = samples - static_cast<float>(offset);
            const auto readDelay = [&](size_t channel)
            {
                const float recent = validDelaySamples >= offset ? delay[channel][first] : 0.0f;
                const float older = validDelaySamples > offset ? delay[channel][second] : 0.0f;
                return recent + fraction * (older - recent);
            };
            const float dl = readDelay(0);
            const float dr = readDelay(1);
            const float feedback = mix[0].getNextValue();
            const float echo = mix[1].getNextValue();
            const float repeatL = echoType == 0 ? dr : dl;
            const float repeatR = echoType == 0 ? dl : dr;
            const float character = echoType == 2 ? .18f : 1.0f;
            const float regeneration = feedback <= .65f ? character * feedback
                : character * .65f + (feedback - .65f) * ((.985f - character * .65f) / .35f);
            const auto writeDelay = [feedback, regeneration](float input, float repeat)
            {
                const float sample = input + repeat * regeneration;
                return feedback > .65f ? std::clamp(sample, -2.0f, 2.0f) : sample;
            };
            delay[0][position] = writeDelay(left[i], repeatL);
            delay[1][position] = writeDelay(right[i], repeatR);
            if (++position == length) position = 0;
            if (validDelaySamples < length) ++validDelaySamples;
            const float l = left[i] + repeatL * echo;
            const float r = right[i] + repeatR * echo;
            std::array<float, 2> wet {};
            if (runReverb)
            {
                const auto feed = space > 0 ? bloomEq.preDelay(l, r) : std::array<float, 2> { l, r };
                wet = reverb.process(feed[0], feed[1]);
                if (space > 0)
                    wet = bloomEq.equalise(wet);
            }
            const float amount = mix[2].getNextValue();
            if (!inputActive)
            {
                const float dryPeak = std::max(std::abs(l), std::abs(r));
                const float repeatPeak = std::max(std::abs(repeatL), std::abs(repeatR));
                const float wetPeak = std::max(std::abs(wet[0]), std::abs(wet[1]));
                tailPeak = std::max({ tailPeak, dryPeak, repeatPeak, wetPeak });
            }
            const float gain = mix[3].getNextValue();
            const float withL = l + amount * wet[0], withR = r + amount * wet[1];
            const float middle = .5f * (withL + withR);
            const float side = .5f * width.getNextValue() * (withL - withR);
            left[i] = gain * (middle + side);
            right[i] = gain * (middle - side);
        }
        // The confirmation interval exceeds two maximum delay gaps.
        // Check before output gain so automation cannot wake a silently frozen tail.
        if (!inputActive)
        {
            constexpr float inaudiblePeak = 0.000005f; // About -106 dBFS.
            quietSamples = tailPeak < inaudiblePeak ? quietSamples + buffer.getNumSamples() : 0;
            const float quietWindow = std::max(static_cast<float>(sampleRate * 1.5),
                2.0f * std::max(time.getCurrentValue(), time.getTargetValue()));
            if (quietSamples >= static_cast<int>(quietWindow))
                tailSamples = 0;
        }
#if AFTERGLOW_BLOCK_PROFILING
        if (blockProfile::current != nullptr)
            blockProfile::current->effects += blockProfile::Clock::now() - afterVoices;
#endif
        return true;
    }

private:
    float effectMixTarget(size_t i) const
    {
        if ((i == 1 && moduleValues[modules::delayEnabled]->load() < .5f)
            || (i == 2 && moduleValues[modules::reverbEnabled]->load() < .5f))
            return 0.0f;
        return controls[i + 7]->load();
    }

    WetControls::Settings bloomSettings() const
    {
        const float lp = moduleValues[modules::lp]->load();
        return { moduleValues[modules::pre]->load(), moduleValues[modules::hp]->load(),
            lp > 18000.0f ? 0.0f : lp, moduleValues[modules::midHz]->load(),
            moduleValues[modules::midCut]->load() };
    }
    std::array<const std::atomic<float>*, 11> controls {};
    std::array<const std::atomic<float>*, modules::count> moduleValues {};
    const std::atomic<float>* variant = nullptr;
    std::array<const std::atomic<float>*, 3> routing {};
    Values values;
    juce::Synthesiser synth;
    Reverb reverb;
    WetControls bloomEq;
    std::array<std::vector<float>, 2> delay;
    std::array<juce::SmoothedValue<float>, 4> mix;
    juce::SmoothedValue<float> time, width;
    size_t position = 0, validDelaySamples = 0;
    int tailSamples = 0, quietSamples = 0;
    bool reverbWasRunning = false;
    bool resetDelayTime = true;
    double sampleRate = 44100;
};

class Processor final : public juce::AudioProcessor
{
public:
    Processor() : AudioProcessor(outputBuses()),
                  state(*this, nullptr, "Afterglow", parameters())
    {
        for (size_t i = 0; i < parts.size(); ++i)
            parts[i] = std::make_unique<Part>(state, static_cast<int>(i));
        audition = std::make_unique<Part>(state, 0);
        for (size_t i = 0; i < variants.size(); ++i)
        {
            variants[i] = state.getRawParameterValue(variantId(static_cast<int>(i)));
            sources[i] = state.getRawParameterValue(parameterId(0, static_cast<int>(i)));
            routes[i] = state.getRawParameterValue(outputId(static_cast<int>(i)));
        }
    }

    void prepareToPlay(double rate, int blockSize) override
    {
        for (auto& part : parts)
            part->prepare(rate);
        for (auto& midi : incoming)
            midi.ensureSize(8192);
        audition->prepare(rate);
        demoMidi.ensureSize(2048);
        demoRate = rate;
        hostTempo = 120.0;
        demoFrame = 0;
        activeDemo.store(false);
        demoRequest.store(-1);
        scratch.setSize(2, std::max(64, blockSize));
    }

    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layout) const override
    {
        return layout.inputBuses.isEmpty() && layout.outputBuses.size() == outputCount
            && std::all_of(layout.outputBuses.begin(), layout.outputBuses.end(), [](const auto& bus)
            {
                return bus.isDisabled() || bus == juce::AudioChannelSet::stereo();
            });
    }

    void processorLayoutsChanged() override
    {
        unsigned mask = 0;
        for (int bus = 0; bus < outputCount; ++bus)
            if (getChannelCountOfBus(false, bus) == 2)
                mask |= 1u << bus;
        enabledOutputMask.store(mask);
    }

    unsigned activeOutputs() const { return enabledOutputMask.load(); }

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals noDenormals;
        buffer.clear();
        const int capacity = scratch.getNumSamples();
        if (capacity <= 0 || buffer.getNumChannels() < 2)
            return;
        // JUCE packs enabled stereo buses in order, omitting disabled buses.
        std::array<int, outputCount> offsets;
        offsets.fill(-1);
        const unsigned enabled = activeOutputs();
        int nextOffset = 0;
        for (int bus = 0; bus < outputCount; ++bus)
            if ((enabled & (1u << bus)) != 0 && nextOffset + 1 < buffer.getNumChannels())
            {
                offsets[static_cast<size_t>(bus)] = nextOffset;
                nextOffset += 2;
            }
        std::array<int, outputCount> destinations {};
        for (size_t part = 0; part < routes.size(); ++part)
        {
            const auto route = static_cast<size_t>(std::clamp(static_cast<int>(routes[part]->load()), 0, outputCount - 1));
            const auto offset = offsets[route];
            destinations[part] = offset >= 0 ? offset : 0;
        }
        if (const auto* head = getPlayHead())
            if (const auto position = head->getPosition())
                if (const auto bpm = position->getBpm(); bpm && std::isfinite(*bpm) && *bpm > 0.0)
                    hostTempo = std::max(20.0, *bpm);
        const double bpm = hostTempo;
        const int request = demoRequest.exchange(-1);
        if (request >= 0)
        {
            const auto part = static_cast<size_t>(request % 16);
            auditionPart = part;
            audition->auditionFrom(*parts[part]);
            const auto selected = static_cast<int>(variants[part]->load());
            const int source = static_cast<int>(sources[part]->load());
            const int shape = selected > 0 ? bank::categoryOf(selected - 1) : source == 3 ? 1 : source;
            demoPhrase = &demoPhrases::phrases[static_cast<size_t>(shape)][static_cast<size_t>(request / 16)];
            demoFrame = 0;
            activeDemo.store(true);
        }
        else if (request == -2)
        {
            activeDemo.store(false);
            audition->auditionFrom(*parts[0]);
        }
        for (int start = 0; start < buffer.getNumSamples(); start += capacity)
        {
            const int count = std::min(capacity, buffer.getNumSamples() - start);
            for (auto& events : incoming)
                events.clear();
            for (auto it = midi.findNextSamplePosition(start); it != midi.end(); ++it)
            {
                const auto event = *it;
                if (event.samplePosition >= start + count)
                    break;
                const auto status = event.data[0];
                if (status >= 0x80 && status < 0xf0)
                    incoming[status & 0x0f].addEvent(event.data, event.numBytes, event.samplePosition - start);
            }

            std::array<float*, 2> outputs { scratch.getWritePointer(0), scratch.getWritePointer(1) };
            juce::AudioBuffer<float> layer(outputs.data(), 2, count);
            for (size_t index = 0; index < parts.size(); ++index)
                if (parts[index]->render(layer, incoming[index], bpm))
                    for (int channel = 0; channel < 2; ++channel)
                        buffer.addFrom(destinations[index] + channel, start, layer, channel, 0, count);

            if (activeDemo.load())
            {
                demoMidi.clear();
                for (int n = 0; n < demoPhrase->size; ++n)
                {
                    const auto& note = demoPhrase->notes[static_cast<size_t>(n)];
                    const int on = juce::roundToInt(note.start * demoPhrases::secondsPerStep * demoRate);
                    const int off = juce::roundToInt((note.start + note.length) * demoPhrases::secondsPerStep * demoRate);
                    if (on >= demoFrame && on < demoFrame + count)
                        demoMidi.addEvent(juce::MidiMessage::noteOn(1, note.pitch,
                            static_cast<juce::uint8>(note.velocity)), on - demoFrame);
                    if (off >= demoFrame && off < demoFrame + count)
                        demoMidi.addEvent(juce::MidiMessage::noteOff(1, note.pitch), off - demoFrame);
                }
                const int end = juce::roundToInt(demoPhrases::seconds * demoRate);
                if (audition->render(layer, demoMidi, bpm))
                {
                    const float fade = static_cast<float>(demoRate * 0.30);
                    const auto gain = [&](int frame)
                    {
                        return std::clamp(static_cast<float>(end - frame) / fade, 0.0f, 1.0f);
                    };
                    const float firstGain = gain(demoFrame);
                    const float lastGain = gain(demoFrame + count);
                    for (int channel = 0; channel < 2; ++channel)
                        buffer.addFromWithRamp(destinations[auditionPart] + channel, start, layer.getReadPointer(channel),
                                               count, firstGain, lastGain);
                }
                demoFrame += count;
                if (demoFrame >= end)
                    activeDemo.store(false);
            }
        }
    }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 18; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destination) override
    {
        if (auto xml = state.copyState().createXml())
        {
            const auto index = static_cast<size_t>(getTooltipLanguage());
            xml->setAttribute("tooltipLanguage", tooltipCatalog::languages()[index].code);
            copyXmlToBinary(*xml, destination);
        }
    }

    void setStateInformation(const void* bytes, int size) override
    {
        if (auto xml = getXmlFromBinary(bytes, size); xml && xml->hasTagName(state.state.getType()))
        {
            tooltipLanguage.store(tooltipCatalog::indexOf(xml->getStringAttribute("tooltipLanguage", "en")));
            const auto saved = juce::ValueTree::fromXml(*xml);
            auto merged = state.copyState();
            for (int channel = 0; channel < 16; ++channel)
            {
                const auto key = userSoundId(channel);
                merged.removeProperty(key, nullptr);
                if (saved.hasProperty(key))
                    merged.setProperty(key, saved.getProperty(key), nullptr);
            }
            const bool legacy = !saved.getChildWithProperty("id", parameterId(0, 1)).isValid();
            if (legacy)
            {
                // The original instrument played the same patch on every MIDI channel.
                for (int channel = 0; channel < 16; ++channel)
                    for (size_t i = 0; i < ids.size(); ++i)
                    {
                        const auto original = saved.getChildWithProperty("id", parameterId(i, 0));
                        if (original.isValid())
                            merged.getChildWithProperty("id", parameterId(i, channel))
                                .setProperty("value", original.getProperty("value"), nullptr);
                    }
            }
            else
            {
                for (const auto& parameter : saved)
                {
                    auto existing = merged.getChildWithProperty("id", parameter.getProperty("id"));
                    if (existing.isValid())
                        existing.setProperty("value", parameter.getProperty("value"), nullptr);
                }
            }
            for (int channel = 0; channel < 16; ++channel)
                if (!saved.getChildWithProperty("id", variantId(channel)).isValid())
                    merged.getChildWithProperty("id", variantId(channel)).setProperty("value", 0, nullptr);
            for (int channel = 0; channel < 16; ++channel)
            {
                const int variant = static_cast<int>(merged.getChildWithProperty("id", variantId(channel))
                    .getProperty("value"));
                const auto route = variant > 0 && variant <= static_cast<int>(rack::routes.size())
                    ? rack::routes[static_cast<size_t>(variant - 1)] : rack::Routing {0, 1, 1};
                const std::array<int, 3> indices { route.oscillator, route.exciter, route.motion };
                for (size_t i = 0; i < indices.size(); ++i)
                    if (!saved.getChildWithProperty("id", rackId(i, channel)).isValid())
                        merged.getChildWithProperty("id", rackId(i, channel)).setProperty("value", indices[i], nullptr);
            }
            for (int channel = 0; channel < 16; ++channel)
            {
                const auto output = outputId(channel);
                if (!saved.getChildWithProperty("id", output).isValid())
                    merged.getChildWithProperty("id", output).setProperty("value", 0, nullptr);
                auto oldValue = [&](size_t i) { return merged.getChildWithProperty("id", parameterId(i, channel))
                    .getProperty("value"); };
                const int shape = std::clamp(static_cast<int>(oldValue(0)), 0, 3);
                for (int i = 0; i < modules::count; ++i)
                {
                    const auto id = static_cast<modules::Parameter>(i);
                    const auto key = moduleId(id, channel);
                    if (!saved.getChildWithProperty("id", key).isValid())
                        merged.getChildWithProperty("id", key).setProperty("value",
                            moduleDefault(id, shape, oldValue(1), oldValue(2), oldValue(4)), nullptr);
                }
            }
            state.replaceState(merged);
        }
    }

    void requestDemo(int channel, int phrase) { demoRequest.store(channel + 16 * phrase); }
    void stopDemo() { demoRequest.store(-2); }
    bool isDemoPlaying() const { return activeDemo.load(); }

    void loadPreset(int channel, int item)
    {
        stopDemo();
        state.state.removeProperty(userSoundId(channel), nullptr);
        const int variant = item <= static_cast<int>(bank::sounds.size()) ? item : 0;
        const int shape = variant > 0 ? bank::sounds[static_cast<size_t>(variant - 1)].family
                                      : item - static_cast<int>(bank::sounds.size()) - 1;
        const auto& settings = variant > 0 ? bank::sounds[static_cast<size_t>(variant - 1)].controls
                                           : presets[static_cast<size_t>(shape)];
        for (size_t i = 0; i < ids.size(); ++i)
        {
            auto* p = state.getParameter(parameterId(i, channel));
            const float value = i == 0 ? static_cast<float>(shape) : settings[i - 1];
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(value));
            p->endChangeGesture();
        }
        auto* preset = state.getParameter(variantId(channel));
        preset->setValueNotifyingHost(preset->convertTo0to1(static_cast<float>(variant)));
        const auto route = variant > 0 ? rack::routes[static_cast<size_t>(variant - 1)] : rack::Routing {0, 1, 1};
        const std::array<int, 3> indices { route.oscillator, route.exciter, route.motion };
        for (size_t i = 0; i < indices.size(); ++i)
        {
            auto* p = state.getParameter(rackId(i, channel));
            p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(indices[i])));
        }
        for (int i = 0; i < modules::count; ++i)
        {
            const auto id = static_cast<modules::Parameter>(i);
            auto* p = state.getParameter(moduleId(id, channel));
            p->setValueNotifyingHost(p->convertTo0to1(moduleDefault(id, shape, settings[0], settings[1], settings[3], variant)));
        }
    }

    juce::String userSound(int channel) const { return state.state.getProperty(userSoundId(channel)).toString(); }
    void setUserSound(int channel, const juce::String& key)
    {
        state.state.setProperty(userSoundId(channel), key, nullptr);
    }

    juce::ValueTree captureSound(int channel)
    {
        juce::ValueTree sound("Sound");
        sound.setProperty("delayRange", 1, nullptr);
        visitSoundParameters(channel, [&](const juce::String& key, const juce::RangedAudioParameter& parameter)
        {
            sound.setProperty(juce::Identifier(key), parameter.getValue(), nullptr);
        });
        return sound;
    }

    void loadUserSound(int channel, const juce::ValueTree& sound)
    {
        stopDemo();
        visitSoundParameters(channel, [&](const juce::String& key, juce::RangedAudioParameter& parameter)
        {
            if (sound.hasProperty(juce::Identifier(key)))
            {
                float value = static_cast<float>(sound.getProperty(juce::Identifier(key)));
                if (!sound.hasProperty("delayRange") && (key == parameterId(7, 0) || key == parameterId(8, 0)))
                    value *= .65f;
                parameter.setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, value));
            }
        });
        for (int i = modules::exciterAmount; i < modules::count; ++i)
        {
            const auto param = static_cast<modules::Parameter>(i);
            if (!sound.hasProperty(juce::Identifier(moduleId(param, 0))))
            {
                auto* target = state.getParameter(moduleId(param, channel));
                target->setValueNotifyingHost(target->getDefaultValue());
            }
        }
        setUserSound(channel, sound.getProperty("key").toString());
    }

    void initialiseSound(int channel)
    {
        loadPreset(channel, static_cast<int>(bank::sounds.size()) + 3);
        const auto set = [&](const juce::String& key, float value)
        {
            auto* p = state.getParameter(key);
            p->setValueNotifyingHost(p->convertTo0to1(value));
        };
        set(rackId(0, channel), 0);
        set(rackId(1, channel), 0);
        set(moduleId(modules::attack, channel), 12);
        set(moduleId(modules::decay, channel), 380);
        set(moduleId(modules::sustain, channel), .75f);
        set(moduleId(modules::release, channel), 240);
        set(moduleId(modules::cutoff, channel), 10000);
        for (const auto i : {3, 5, 7, 8, 9})
            set(parameterId(static_cast<size_t>(i), channel), 0);
        setUserSound(channel, "init");
    }

    int getTooltipLanguage() const
    {
        const int preferred = preferredTooltipLanguage.load();
        return preferred >= 0 ? preferred : tooltipLanguage.load();
    }
    void setTooltipLanguage(int index)
    {
        preferredTooltipLanguage.store(std::clamp(index, 0, static_cast<int>(tooltipCatalog::languages().size()) - 1));
    }

    juce::AudioProcessorValueTreeState state;

private:
    static BusesProperties outputBuses()
    {
        BusesProperties buses;
        for (int bus = 0; bus < outputCount; ++bus)
            buses.addBus(false, bus == 0 ? juce::String("Stereo") : "Out " + outputNumber(bus),
                         juce::AudioChannelSet::stereo(), bus == 0);
        return buses;
    }

    template <typename Visit>
    void visitSoundParameters(int channel, Visit visit)
    {
        const auto use = [&](const juce::String& key, const juce::String& actual)
        {
            visit(key, *state.getParameter(actual));
        };
        for (size_t i = 0; i < ids.size(); ++i)
            use(parameterId(i, 0), parameterId(i, channel));
        use(variantId(0), variantId(channel));
        for (size_t i = 0; i < 3; ++i)
            use(rackId(i, 0), rackId(i, channel));
        for (int i = 0; i < modules::count; ++i)
        {
            const auto param = static_cast<modules::Parameter>(i);
            use(moduleId(param, 0), moduleId(param, channel));
        }
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout parameters()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout result;
        for (int channel = 0; channel < 16; ++channel)
        {
            const auto& sound = bank::sounds[static_cast<size_t>(defaultVariant(channel) - 1)];
            const int shape = sound.family;
            const auto prefix = "Channel " + juce::String(channel + 1) + " - ";
            result.add(std::make_unique<juce::AudioParameterChoice>(
                juce::ParameterID { parameterId(0, channel), 1 }, prefix + "Source",
                juce::StringArray { patchNames[0], patchNames[1], patchNames[2], patchNames[3] }, shape));
            const auto add = [&](size_t i, const char* name, float min, float max, const char* unit)
            {
                result.add(std::make_unique<juce::AudioParameterFloat>(
                    juce::ParameterID { parameterId(i, channel), 1 }, prefix + name,
                    juce::NormalisableRange<float>(min, max, 0.01f), sound.controls[i - 1],
                    juce::AudioParameterFloatAttributes().withLabel(unit)));
            };
            add(1, "Envelope - Attack", 0.25f, 2, "x");
            add(2, "Envelope - Release", 0.25f, 2, "x");
            add(3, "Modulation - Movement", 0, 1, "");
            add(4, "Filter - Brightness", 0.3f, 2.5f, "x");
            add(5, "Saturation - Drive", 0, 1, "");
            add(6, "Delay - Time", 45, 600, "ms");
            add(7, "Delay - Feedback", 0, 1.0f, "");
            add(8, "Delay - Level", 0, 1.0f, "");
            add(9, "Reverb - Level", 0, 0.8f, "");
            add(10, "Output - Level", 0, 1, "");
        }
        for (int channel = 0; channel < 16; ++channel)
            result.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { variantId(channel), 1 },
                "Channel " + juce::String(channel + 1) + " - Bank preset", 0,
                static_cast<int>(bank::sounds.size()), defaultVariant(channel),
                juce::AudioParameterIntAttributes().withAutomatable(false)));
        for (int channel = 0; channel < 16; ++channel)
        {
            const auto route = rack::routes[static_cast<size_t>(defaultVariant(channel) - 1)];
            const auto add = [&](size_t i, const char* name, const auto& names, int selected)
            {
                juce::StringArray choices;
                for (auto* text : names) choices.add(text);
                result.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { rackId(i, channel), 1 },
                    "Channel " + juce::String(channel + 1) + " - " + name, choices, selected));
            };
            add(0, "Oscillator", rack::oscillatorNames, route.oscillator);
            add(1, "Exciter", rack::exciterNames, route.exciter);
            add(2, "Motion", rack::motionNames, route.motion);
        }
        const auto addModules = [&](int first, int end)
        {
            for (int channel = 0; channel < 16; ++channel)
            {
                const auto& sound = bank::sounds[static_cast<size_t>(defaultVariant(channel) - 1)];
                for (int i = first; i < end; ++i)
                {
                    const auto id = static_cast<modules::Parameter>(i);
                    const auto& spec = modules::specs[id];
                    const juce::ParameterID parameter { moduleId(id, channel), 1 };
                    const auto name = "Channel " + juce::String(channel + 1) + " - " + spec.title;
                    if (id >= modules::exciterEnabled && id <= modules::delaySync)
                        result.add(std::make_unique<juce::AudioParameterBool>(parameter, name, spec.initial != 0));
                    else if (id == modules::delayDivision)
                    {
                        juce::StringArray labels;
                        for (const auto* label : modules::delayNames) labels.add(label);
                        result.add(std::make_unique<juce::AudioParameterChoice>(parameter, name, labels,
                            static_cast<int>(spec.initial)));
                    }
                    else
                        result.add(std::make_unique<juce::AudioParameterFloat>(parameter, name,
                            juce::NormalisableRange<float>(spec.min, spec.max, spec.step, spec.skew),
                            moduleDefault(id, sound.family, sound.controls[0], sound.controls[1], sound.controls[3])));
                }
            }
        };
        addModules(0, modules::exciterAmount);
        addModules(modules::exciterAmount, modules::count);
        juce::StringArray outputChoices;
        for (int bus = 0; bus < outputCount; ++bus)
            outputChoices.add(bus == 0 ? juce::String("Main 01") : "Out " + outputNumber(bus));
        for (int channel = 0; channel < outputCount; ++channel)
            result.add(std::make_unique<juce::AudioParameterChoice>(
                juce::ParameterID { outputId(channel), 1 },
                "Channel " + juce::String(channel + 1) + " - Audio Output", outputChoices, 0,
                juce::AudioParameterChoiceAttributes().withAutomatable(false)));
        return result;
    }

    std::array<std::unique_ptr<Part>, 16> parts;
    std::unique_ptr<Part> audition;
    std::array<const std::atomic<float>*, 16> variants {};
    std::array<const std::atomic<float>*, 16> sources {};
    std::array<const std::atomic<float>*, outputCount> routes {};
    std::atomic<unsigned> enabledOutputMask { 1 };
    std::atomic<int> demoRequest { -1 };
    std::atomic<int> tooltipLanguage { 0 };
    std::atomic<int> preferredTooltipLanguage { -1 };
    std::atomic<bool> activeDemo { false };
    juce::MidiBuffer demoMidi;
    const demoPhrases::Phrase* demoPhrase = nullptr;
    int demoFrame = 0;
    size_t auditionPart = 0;
    double demoRate = 44100;
    double hostTempo = 120.0;
    std::array<juce::MidiBuffer, 16> incoming;
    juce::AudioBuffer<float> scratch;
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor(Processor& owner) : AudioProcessorEditor(owner), processor(owner)
    {
        addAndMakeVisible(rackView);
        {
            juce::PropertiesFile preferences(languagePreferences());
            const auto code = preferences.getValue("tooltipLanguage");
            if (code.isNotEmpty())
                processor.setTooltipLanguage(tooltipCatalog::indexOf(code));
        }
        rackView.language.onChange = [this]
        {
            const int index = rackView.language.getSelectedId() - 1;
            if (!juce::isPositiveAndBelow(index, static_cast<int>(tooltipCatalog::languages().size())))
                return;
            processor.setTooltipLanguage(index);
            applyInterfaceLanguage();
            juce::PropertiesFile preferences(languagePreferences());
            preferences.setValue("tooltipLanguage", tooltipCatalog::languages()[static_cast<size_t>(index)].code);
            preferences.saveIfNeeded();
        };
        rackView.about.onClick = [this]
        {
            juce::AlertWindow::showAsync(
                juce::MessageBoxOptions()
                    .withTitle(tr("About") + " · Afterglow")
                    .withMessage(juce::String("Afterglow ") + JucePlugin_VersionString + "\nHome Made Audio\n\n"
                        + "Mathias Guerre · " + tr("Project direction and sound design") + "\n"
                        + "OpenAI Codex · " + tr("DSP and development assistance") + "\n"
                        + tr("Rack artwork") + " · OpenAI ImageGen\n\n"
                        + tr("Reverb inspiration") + " · Stereo Bloom Lab / DSM & Humboldt Simplifier DLX\n\n"
                        + "JUCE · GNU AGPL v3 " + tr("or commercial licence") + "\n"
                        + "Steinberg VST3 SDK · MIT")
                    .withButton(tr("Close")).withAssociatedComponent(this), std::function<void(int)> {});
        };
        channel.clear();
        demo.setComponentID("demo-button");
        category.clear();
        preset.clear();
        for (int i = 1; i <= 16; ++i)
            channel.addItem("MIDI Channel " + juce::String(i), i);
        category.setComponentID("preset-category");
        preset.setComponentID("preset-sound");
        for (size_t i = 0; i < bank::categories.size(); ++i)
            category.addItem(bank::categories[i], static_cast<int>(i + 1));
        category.addItem("Favorites", favoritesGroup);
        category.addItem("User Sounds", userGroup);
        category.setScrollWheelEnabled(true);
        preset.setScrollWheelEnabled(true);
        static_cast<rackPreview::PresetCombo&>(preset).openMenu = [this] { openSoundMenu(); };
        category.onChange = [this] { showCategory(lastLoadedItem); };
        channel.setSelectedId(1, juce::dontSendNotification);
        channel.onChange = [this] { bindChannel(); };
        preset.onChange = [this] { load(); };
        reload.onClick = [this] { load(); };
        rackView.demoStyle.onChange = [this] { processor.stopDemo(); };
        demo.onClick = [this]
        {
            if (processor.isDemoPlaying()) processor.stopDemo();
            else processor.requestDemo(channel.getSelectedId() - 1, std::max(0, rackView.demoStyle.getSelectedId() - 1));
        };
        bindChannel();
        startTimerHz(12);
        setSize(768, 800);
    }

    ~Editor() override { stopTimer(); }
    void resized() override { rackView.setBounds(getLocalBounds()); }

private:
    juce::String tr(const juce::String& key) const
    {
        return uiCatalog::text(processor.getTooltipLanguage(), key);
    }

    void applyInterfaceLanguage()
    {
        rackView.updateTooltipLanguage();
        const auto channelName = tr("MIDI Channel");
        const int selectedChannel = channel.getSelectedId();
        for (int i = 1; i <= 16; ++i)
            channel.changeItemText(i, channelName + " " + juce::String(i));
        channel.setSelectedId(selectedChannel, juce::dontSendNotification);
        category.setTitle(tr("Preset category"));
        preset.setTitle(tr("Sound"));
        preset.setTextWhenNothingSelected(tr("Select sound"));
        preset.setTextWhenNoChoicesAvailable(tr("Select sound"));
        demo.setButtonText(tr(processor.isDemoPlaying() ? "Stop" : "Demo"));
        updateOutputMenu();
    }

    void updateOutputMenu()
    {
        const auto mask = processor.activeOutputs();
        const int selected = rackView.audioOutput.getSelectedId();
        auto& menu = rackView.audioOutput;
        menu.clear(juce::dontSendNotification);
        menu.setTitle(tr("Audio Output"));
        menu.setTooltip(tr("Inactive outputs use the first active output."));
        for (int bus = 0; bus < outputCount; ++bus)
        {
            auto label = tr(bus == 0 ? "Main" : "Audio Output") + " " + outputNumber(bus);
            if ((mask & (1u << bus)) == 0)
                label += juce::String::charToString(0x21aa);
            menu.addItem(label, bus + 1);
        }
        menu.setSelectedId(std::max(1, selected), juce::dontSendNotification);
        shownOutputs = mask;
    }

    static juce::PropertiesFile::Options languagePreferences()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "Afterglow";
        options.filenameSuffix = ".settings";
        options.folderName = "Home Made Audio";
        options.osxLibrarySubFolder = "Application Support";
        options.millisecondsBeforeSaving = -1;
        return options;
    }

    void load()
    {
        if (const int item = preset.getSelectedId(); item > 0)
        {
            const auto part = channel.getSelectedId() - 1;
            if (item < firstUserItem)
                processor.loadPreset(part, item);
            else if (item == initItem)
                processor.initialiseSound(part);
            else if (auto sound = presetLibrary::find(library, soundKey(item)); sound.hasType("Sound"))
                processor.loadUserSound(part, sound);
            else
                return;
            lastLoadedItem = item;
            reload.setEnabled(true);
            demo.setEnabled(true);
        }
    }

    static constexpr int favoritesGroup = static_cast<int>(bank::categories.size()) + 1;
    static constexpr int userGroup = favoritesGroup + 1;
    static constexpr int firstUserItem = 1000;
    static constexpr int initItem = 9000;
    enum MenuAction { newSound = -1, saveAs = -2, updateSound = -3, renameSound = -4,
                      deleteSound = -5, removeColor = -6, allColors = -7,
                      setColor = -20, filterColor = -30, editLegend = -40 };

    juce::String soundKey(int item) const
    {
        if (item >= firstUserItem)
            return itemKeys[item - firstUserItem];
        return item > 0 ? "factory-" + juce::String(item) : juce::String {};
    }

    juce::String activeKey() const
    {
        const auto key = processor.userSound(channel.getSelectedId() - 1);
        return key.isEmpty() ? soundKey(lastLoadedItem) : key;
    }

    static juce::String factoryName(int item)
    {
        if (juce::isPositiveAndBelow(item - 1, static_cast<int>(bank::sounds.size())))
            return bank::sounds[static_cast<size_t>(item - 1)].name;
        return {};
    }

    static juce::String displayName(const juce::ValueTree& entry)
    {
        const auto key = entry.getProperty("key").toString();
        return entry.hasType("Sound") ? entry.getProperty("name").toString()
                                       : factoryName(key.fromFirstOccurrenceOf("factory-", false, false).getIntValue());
    }

    static std::unique_ptr<juce::Drawable> dot(int color)
    {
        if (!juce::isPositiveAndBelow(color, static_cast<int>(presetLibrary::colours.size()))) return {};
        auto shape = std::make_unique<juce::DrawablePath>();
        juce::Path path;
        path.addEllipse(2.0f, 2.0f, 12.0f, 12.0f);
        shape->setPath(path);
        shape->setFill(juce::Colour(presetLibrary::colours[static_cast<size_t>(color)]));
        return shape;
    }

    void openSoundMenu()
    {
        const auto selectedKey = activeKey();
        library = presetLibrary::read();
        const auto current = presetLibrary::find(library, selectedKey);
        showCategory(lastLoadedItem);
        juce::PopupMenu menu;
        menu.setLookAndFeel(&preset.getLookAndFeel());
        for (int i = 0; i < preset.getNumItems(); ++i)
        {
            const int item = preset.getItemId(i);
            auto entry = presetLibrary::find(library, soundKey(item));
            juce::PopupMenu::Item row(preset.getItemText(i));
            row.setID(item).setTicked(item == preset.getSelectedId())
               .setImage(dot(static_cast<int>(entry.getProperty("color", -1))));
            menu.addItem(std::move(row));
        }
        juce::PopupMenu favorites, filter, labels, manage;
        const bool canMark = selectedKey.isNotEmpty() && selectedKey != "init"
            && ((selectedKey.startsWith("factory-") && factoryName(lastLoadedItem).isNotEmpty())
                || current.hasType("Sound"));
        filter.addItem(allColors, tr("All colors"), true, favoriteFilter < 0);
        for (size_t i = 0; i < presetLibrary::colours.size(); ++i)
        {
            const int index = static_cast<int>(i);
            const auto label = legend(i);
            for (auto action : {setColor, filterColor, editLegend})
            {
                juce::PopupMenu::Item colorRow(label);
                colorRow.setID(action - index).setImage(dot(index));
                colorRow.setTicked(action == filterColor ? favoriteFilter == index
                    : action == setColor && static_cast<int>(current.getProperty("color", -1)) == index);
                (action == setColor ? favorites : action == filterColor ? filter : labels)
                    .addItem(std::move(colorRow));
            }
        }
        favorites.addItem(removeColor, tr("Remove Favorite"), current.hasProperty("color"));
        manage.addItem(newSound, tr("New Sound"));
        manage.addItem(saveAs, tr("Save As..."));
        manage.addItem(updateSound, tr("Update Saved Sound"), current.hasType("Sound"));
        manage.addItem(renameSound, tr("Rename..."), current.hasType("Sound"));
        manage.addItem(deleteSound, tr("Delete..."), current.hasType("Sound"));
        menu.addSeparator();
        menu.addSubMenu(tr("Favorite Color"), favorites, canMark);
        if (category.getSelectedId() == favoritesGroup) menu.addSubMenu(tr("Filter Favorites"), filter);
        menu.addSubMenu(tr("Edit Color Labels"), labels);
        menu.addSubMenu(tr("Manage Sounds"), manage);
        const auto safe = juce::Component::SafePointer<Editor>(this);
        const int part = channel.getSelectedId() - 1;
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&preset)
                               .withMinimumWidth(preset.getWidth()),
            [safe, selectedKey, part](int action)
            {
                if (safe == nullptr) return;
                safe->preset.hidePopup();
                if (action == 0 || safe->channel.getSelectedId() - 1 != part) return;
                if (action > 0)
                    safe->preset.setSelectedId(action, juce::sendNotificationSync);
                else
                    safe->handleSoundAction(action, selectedKey, part);
            });
    }

    void refreshLibrary()
    {
        library = presetLibrary::read();
        const auto key = processor.userSound(channel.getSelectedId() - 1);
        if (key.isNotEmpty()) lastLoadedItem = userItem(key);
        showCategory(lastLoadedItem);
    }

    juce::String legend(size_t index) const
    {
        return library.getProperty("label" + juce::String(index), tr(presetLibrary::names[index])).toString();
    }

    int userItem(const juce::String& key)
    {
        if (key == "init") return initItem;
        if (!itemKeys.contains(key)) itemKeys.add(key);
        return firstUserItem + itemKeys.indexOf(key);
    }

    bool saveLibrary(const juce::ValueTree& next)
    {
        if (!presetLibrary::write(next))
        {
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                "Afterglow", tr("Could not save your preset library."), "OK", this);
            return false;
        }
        library = next;
        return true;
    }

    void prompt(const juce::String& title, const juce::String& message, const juce::String& initial,
                bool textInput, std::function<void(Editor&, juce::String)> apply)
    {
        auto window = std::make_unique<juce::AlertWindow>(title, message, juce::MessageBoxIconType::NoIcon, this);
        if (textInput) window->addTextEditor("name", initial, tr("Name"));
        window->addButton(tr(textInput ? "Save" : "Delete"), 1, juce::KeyPress(juce::KeyPress::returnKey));
        window->addButton(tr("Cancel"), 0, juce::KeyPress(juce::KeyPress::escapeKey));
        const auto safe = juce::Component::SafePointer<Editor>(this);
        auto* dialog = window.release();
        dialog->enterModalState(true, juce::ModalCallbackFunction::create(
            [safe, dialog, textInput, apply = std::move(apply)](int result)
            {
                if (result != 1 || safe == nullptr) return;
                const auto value = textInput ? dialog->getTextEditorContents("name").trim().substring(0, 64)
                                             : juce::String {};
                if (!textInput || value.isNotEmpty()) apply(*safe, value);
            }), true);
    }

    void handleSoundAction(int action, const juce::String& key, int part)
    {
        const auto current = presetLibrary::find(library, key);
        if (action == newSound)
        {
            processor.initialiseSound(part);
            category.setSelectedId(userGroup, juce::dontSendNotification);
            refreshLibrary();
        }
        else if (action == saveAs || action == updateSound || action == renameSound || action == deleteSound)
        {
            auto patch = processor.captureSound(part);
            auto name = current.hasType("Sound") ? displayName(current)
                : key == "init" ? juce::String("Init Patch") : factoryName(lastLoadedItem);
            if (name.isEmpty()) name = tr("Sound in project");
            auto apply = [action, key, part, patch](Editor& editor, const juce::String& value) mutable
            {
                auto next = presetLibrary::read();
                auto saved = presetLibrary::find(next, key);
                if (action != saveAs && !saved.hasType("Sound")) return;
                if (action == deleteSound) next.removeChild(saved, nullptr);
                else if (action == renameSound) saved.setProperty("name", value, nullptr);
                else
                {
                    if (action == saveAs)
                    {
                        patch.setProperty("key", juce::Uuid().toString(), nullptr);
                        patch.setProperty("name", value, nullptr);
                    }
                    else
                    {
                        for (const auto* property : {"key", "name", "color"})
                            if (saved.hasProperty(property))
                                patch.setProperty(property, saved.getProperty(property), nullptr);
                        next.removeChild(saved, nullptr);
                    }
                    next.appendChild(patch, nullptr);
                }
                if (!editor.saveLibrary(next)) return;
                if (action == saveAs)
                {
                    editor.processor.setUserSound(part, patch.getProperty("key").toString());
                    if (editor.channel.getSelectedId() - 1 == part)
                        editor.category.setSelectedId(userGroup, juce::dontSendNotification);
                }
                editor.refreshLibrary();
            };
            if (action == updateSound) apply(*this, {});
            else prompt(tr(action == saveAs ? "Save As..." : action == renameSound ? "Rename..." : "Delete..."),
                        action == deleteSound ? name + "\n" + tr("Remove from your library?") : juce::String {},
                        name, action != deleteSound, std::move(apply));
        }
        else if (action == allColors || (action <= filterColor && action > editLegend))
        {
            favoriteFilter = action == allColors ? -1 : filterColor - action;
            showCategory(lastLoadedItem);
        }
        else if (action <= editLegend)
        {
            const auto index = static_cast<size_t>(editLegend - action);
            prompt(tr("Color Label"), {}, legend(index), true,
                [index](Editor& editor, const juce::String& value)
                {
                    auto next = presetLibrary::read();
                    next.setProperty("label" + juce::String(index), value, nullptr);
                    if (editor.saveLibrary(next)) editor.refreshLibrary();
                });
        }
        else
        {
            auto next = presetLibrary::read();
            auto entry = presetLibrary::find(next, key);
            if (!entry.isValid() && key.startsWith("factory-"))
            {
                entry = juce::ValueTree("FactoryFavorite");
                entry.setProperty("key", key, nullptr);
                next.appendChild(entry, nullptr);
            }
            if (!entry.isValid()) return;
            if (action == removeColor)
            {
                if (entry.hasType("FactoryFavorite")) next.removeChild(entry, nullptr);
                else entry.removeProperty("color", nullptr);
            }
            else entry.setProperty("color", setColor - action, nullptr);
            if (saveLibrary(next)) refreshLibrary();
        }
    }

    void showCategory(int selectedItem)
    {
        preset.clear(juce::dontSendNotification);
        const int group = category.getSelectedId() - 1;
        preset.setTextWhenNothingSelected(tr(group < 0 && selectedItem > static_cast<int>(bank::sounds.size())
                                               ? "Sound in project" : "Select sound"));
        if (group >= 0 && group < static_cast<int>(bank::categories.size()))
        {
            for (size_t i = 0; i < bank::sounds.size(); ++i)
                if (bank::categoryOf(static_cast<int>(i)) == group)
                    preset.addItem(bank::sounds[i].name, static_cast<int>(i + 1));
        }
        else if (group + 1 == favoritesGroup || group + 1 == userGroup)
        {
            const bool favorites = group + 1 == favoritesGroup;
            for (const auto entry : library)
            {
                if (favorites && (!entry.hasProperty("color")
                    || (favoriteFilter >= 0 && static_cast<int>(entry.getProperty("color")) != favoriteFilter))) continue;
                if (!favorites && !entry.hasType("Sound")) continue;
                const auto key = entry.getProperty("key").toString();
                const int item = entry.hasType("Sound") ? userItem(key)
                    : key.fromFirstOccurrenceOf("factory-", false, false).getIntValue();
                const auto name = displayName(entry);
                if (item > 0 && name.isNotEmpty()) preset.addItem(name, item);
            }
            if (!favorites && selectedItem == initItem) preset.addItem("Init Patch", initItem);
            if (!favorites && selectedItem >= firstUserItem && selectedItem != initItem
                && !presetLibrary::find(library, soundKey(selectedItem)).isValid())
                preset.addItem(tr("Sound in project"), selectedItem);
        }
        preset.setSelectedId(selectedItem, juce::dontSendNotification);
        reload.setEnabled(preset.getSelectedId() != 0);
    }

    void bindChannel()
    {
        lastLoadedItem = 0;
        const auto part = channel.getSelectedId() - 1;
        using namespace modules;
        const auto m = [part](Parameter id) { return moduleId(id, part); };
        const auto p = [part](size_t id) { return parameterId(id, part); };
        rackView.osc.bind(processor.state, rackId(0, part), {});
        rackView.exciter.bind(processor.state, rackId(1, part),
            std::vector<std::vector<juce::String>>(rack::exciters.size(), {m(exciterAmount)}), m(exciterEnabled));
        rackView.motion.bind(processor.state, rackId(2, part),
                             {{p(3)}, {p(3)}, {p(3)}, {p(3)}, {p(3)}, {p(3)}}, m(motionEnabled));
        rackView.envelope.bind(processor.state, m(envelope), {
            {m(attack), m(decay), m(sustain), m(release)},
            {m(attack), m(hold), m(decay), m(release)},
            {m(attack), m(curve), m(sustain), m(release)}
        }, m(envelopeEnabled));
        rackView.filter.bind(processor.state, m(filter), {
            {m(cutoff), m(resonance)}, {m(cutoff), m(resonance)}, {m(cutoff), m(resonance)}
        }, m(filterEnabled));
        rackView.drive.bind(processor.state, m(drive), {
            {p(5), m(driveMix)}, {p(5), m(driveMix)}, {p(5), m(driveMix)}
        }, m(driveEnabled));
        rackView.delay.bind(processor.state, m(delay), {
            {p(6), p(7), p(8)}, {p(6), p(7), p(8)}, {p(6), p(7), p(8)}
        }, m(delayEnabled));
        rackView.delay.bindTempo(m(delaySync), m(delayDivision));
        const std::vector<juce::String> bloom {p(9), m(pre), m(hp), m(lp), m(midHz), m(midCut)};
        rackView.reverb.bind(processor.state, m(reverb), {{p(9)}, bloom, bloom, bloom}, m(reverbEnabled));
        rackView.master.bind(processor.state, m(master), {{m(width), p(10)}, {p(10)}});
        outputAttachment.reset();
        auto* output = processor.state.getParameter(outputId(part));
        outputAttachment = std::make_unique<juce::ParameterAttachment>(*output, [this](float value)
        {
            rackView.audioOutput.setSelectedId(static_cast<int>(value) + 1, juce::dontSendNotification);
        });
        if (rackView.audioOutput.getNumItems() == 0)
            updateOutputMenu();
        outputAttachment->sendInitialUpdate();
        rackView.audioOutput.onChange = [this]
        {
            const int selected = rackView.audioOutput.getSelectedId();
            if (selected > 0) outputAttachment->setValueAsCompleteGesture(static_cast<float>(selected - 1));
        };
        timerCallback();
    }

    void timerCallback() override
    {
        const int languageId = processor.getTooltipLanguage() + 1;
        if (interfaceLanguage != languageId)
        {
            interfaceLanguage = languageId;
            rackView.language.setSelectedId(languageId, juce::dontSendNotification);
            applyInterfaceLanguage();
        }
        if (shownOutputs != processor.activeOutputs())
            updateOutputMenu();
        const auto part = channel.getSelectedId() - 1;
        const auto shape = processor.state.getRawParameterValue(parameterId(0, part))->load();
        const auto variant = static_cast<int>(processor.state.getRawParameterValue(variantId(part))->load());
        const auto key = processor.userSound(part);
        const int item = key.isNotEmpty() ? userItem(key)
            : variant > 0 ? variant : static_cast<int>(bank::sounds.size() + shape + 1);
        if (lastLoadedItem != item)
        {
            lastLoadedItem = item;
            const int group = key.isNotEmpty() ? userGroup
                : variant > 0 ? bank::categoryOf(variant - 1) + 1 : 0;
            if (category.getSelectedId() != favoritesGroup && category.getSelectedId() != group)
            {
                category.setSelectedId(group, juce::dontSendNotification);
                showCategory(item);
            }
            else
            {
                showCategory(item);
            }
        }
        const bool playing = processor.isDemoPlaying();
        if (demoPlaying != playing)
        {
            demoPlaying = playing;
            demo.setButtonText(tr(playing ? "Stop" : "Demo"));
        }
    }

    Processor& processor;
    rackPreview::Preview rackView;
    juce::ComboBox& channel = rackView.channel;
    juce::ComboBox& category = rackView.category;
    juce::ComboBox& preset = rackView.sound;
    juce::TextButton& reload = rackView.reload;
    juce::TextButton& demo = rackView.demo;
    int lastLoadedItem = 0;
    int interfaceLanguage = 0;
    bool demoPlaying = false;
    unsigned shownOutputs = 0;
    std::unique_ptr<juce::ParameterAttachment> outputAttachment;
    juce::ValueTree library = presetLibrary::read();
    juce::StringArray itemKeys;
    int favoriteFilter = -1;
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor; }
