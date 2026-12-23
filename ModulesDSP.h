#pragma once
#include <array>
#include <algorithm>
#include <cmath>

namespace modules
{
enum Parameter
{
    envelope, attack, decay, sustain, release, hold, curve,
    filter, cutoff, resonance, drive, driveMix, delay, reverb, pre,
    hp, lp, midHz, midCut, master, width,
    exciterAmount, exciterEnabled, motionEnabled, envelopeEnabled, filterEnabled,
    driveEnabled, delayEnabled, reverbEnabled, delaySync, delayDivision, count
};

struct Spec { const char* id; const char* title; float min, max, step, initial, skew; };
constexpr std::array<Spec, count> specs {{
    {"env_model", "Envelope Model", 0,2,1,0,1},
    {"env_attack", "Attack", 0,4000,1,40,.45f},
    {"env_decay", "Decay", 1,5000,1,430,.45f},
    {"env_sustain", "Sustain", 0,1,.01f,.78f,1},
    {"env_release", "Release", 1,7000,1,870,.45f},
    {"env_hold", "Hold", 0,2000,1,85,.5f},
    {"env_curve", "Swell Curve", 0,1,.01f,.58f,1},
    {"filter_model", "Filter Model", 0,2,1,0,1},
    {"filter_cutoff", "Filter Frequency", 20,20000,1,2400,.31f},
    {"filter_resonance", "Filter Resonance", 0,.94f,.01f,0,1},
    {"drive_model", "Drive Model", 0,2,1,0,1},
    {"drive_mix", "Drive Mix", 0,1,.01f,1,1},
    {"delay_model", "Delay Model", 0,2,1,0,1},
    {"reverb_model", "Reverb Model", 0,3,1,0,1},
    {"bloom_pre", "Bloom Pre-delay", 0,60,1,0,1},
    {"bloom_hp", "Bloom High-pass", 0,500,1,0,.5f},
    {"bloom_lp", "Bloom Low-pass", 2000,18001,1,18001,.7f},
    {"bloom_mid", "Bloom Mid Frequency", 350,3000,1,900,.55f},
    {"bloom_cut", "Bloom Mid Cut", -9,0,.1f,0,1},
    {"part_master", "Part Output Model", 0,1,1,0,1},
    {"part_width", "Part Width", 0,1,.01f,1,1},
    {"exciter_amount", "Exciter Amount", 0,1,.01f,.5f,1},
    {"exciter_enabled", "Exciter Enabled", 0,1,1,1,1},
    {"motion_enabled", "Motion Enabled", 0,1,1,1,1},
    {"envelope_enabled", "Envelope Enabled", 0,1,1,1,1},
    {"filter_enabled", "Filter Enabled", 0,1,1,1,1},
    {"drive_enabled", "Drive Enabled", 0,1,1,1,1},
    {"delay_enabled", "Delay Enabled", 0,1,1,1,1},
    {"reverb_enabled", "Reverb Enabled", 0,1,1,1,1},
    {"delay_sync", "Delay Tempo Sync", 0,1,1,0,1},
    {"delay_division", "Delay Division", 0,6,1,3,1}
}};
inline constexpr std::array<float, 7> delayBeats { .25f, 1.0f / 3.0f, .5f, .75f, 1.0f, 1.5f, 2.0f };
inline constexpr std::array<const char*, 7> delayNames { "1/16", "1/8 T", "1/8", "1/8.", "1/4", "1/4.", "1/2" };
inline constexpr double maximumDelaySeconds = 6.0;

class Envelope
{
public:
    void start(float rate, int type, float attackMs, float decayMs, float sustain,
               float releaseMs, float holdMs, float curve)
    {
        model = type;
        this->sustain = sustain;
        this->curve = curve;
        attack = samples(attackMs, rate);
        decay = samples(decayMs, rate);
        hold = samples(holdMs, rate);
        release = samples(releaseMs, rate);
        frame = 0;
        releaseFrame = 0;
        level = 0;
        releasing = false;
        active = true;
        if (model == 0)
        {
            adsr.setSampleRate(rate);
            adsr.reset();
            adsr.setParameters({ attackMs * .001f, decayMs * .001f, sustain, releaseMs * .001f });
            adsr.noteOn();
        }
    }

    void noteOff()
    {
        if (model == 0)
            adsr.noteOff();
        else if (!releasing)
        {
            releasing = true;
            releaseLevel = level;
        }
    }

    void reset() { adsr.reset(); active = false; }

    bool isActive() const { return model == 0 ? adsr.isActive() : active; }

    float next()
    {
        if (model == 0)
            return adsr.getNextSample();
        if (!active)
            return 0.0f;
        if (releasing)
        {
            level = releaseLevel * std::max(0.0f, 1.0f - static_cast<float>(++releaseFrame) / release);
            active = releaseFrame < release;
            return level;
        }
        if (model == 1)
        {
            if (frame < attack)
                level = static_cast<float>(frame) / attack;
            else if (frame < attack + hold)
                level = 1.0f;
            else
            {
                const float fall = std::max(0.0f, 1.0f - static_cast<float>(frame - attack - hold) / decay);
                level = fall * fall;
                active = fall > 0.0f;
            }
        }
        else
        {
            const float p = std::min(1.0f, static_cast<float>(frame) / attack);
            const float shaped = p * p * (3.0f - 2.0f * p);
            level = sustain * (p + curve * (shaped - p));
        }
        if (frame < attack + hold + decay + 1) ++frame;
        return level;
    }

private:
    static int samples(float ms, float rate) { return std::max(1, static_cast<int>(ms * rate * .001f)); }
    juce::ADSR adsr;
    int model = 0, frame = 0, releaseFrame = 0, attack = 1, decay = 1, release = 1, hold = 1;
    float sustain = 1, curve = 0, level = 0, releaseLevel = 0;
    bool releasing = false, active = false;
};

struct StateFilter
{
    float integrator1 = 0.0f, integrator2 = 0.0f;

    float process(float input, float g, float damping, int model)
    {
        const float k = 1.0f / (1.0f + g * (g + damping));
        const float a = g * k;
        const float v3 = input - integrator2;
        const float band = k * integrator1 + a * v3;
        const float low = integrator2 + a * integrator1 + g * a * v3;
        integrator1 = 2.0f * band - integrator1;
        integrator2 = 2.0f * low - integrator2;
        if (model == 1) return band * damping;
        if (model == 2) return input - damping * band - low;
        return low;
    }
};
}
