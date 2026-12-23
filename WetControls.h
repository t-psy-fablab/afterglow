#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

class WetControls
{
public:
    struct Settings { float pre, hp, lp, midHz, midCut; };

    void prepare(double rate, Settings settings)
    {
        sampleRate = static_cast<float>(rate);
        smooth = 1.0f - std::exp(-1.0f / (sampleRate * 0.025f));
        position = 0;
        for (auto& channel : channels)
        {
            channel = {};
            channel.delay.resize(static_cast<size_t>(sampleRate * 0.060f) + 4);
        }
        last.pre = -1;
        setTargets(settings);
        current = target;
    }

    void clear()
    {
        for (auto& channel : channels)
        {
            std::fill(channel.delay.begin(), channel.delay.end(), 0.0f);
            channel.hp = channel.lp = channel.ic1 = channel.ic2 = 0.0f;
        }
        position = 0;
        current = target;
    }

    void setTargets(Settings next)
    {
        if (next.pre == last.pre && next.hp == last.hp && next.lp == last.lp
            && next.midHz == last.midHz && next.midCut == last.midCut)
            return;
        last = next;
        target.delay = next.pre * 0.001f * sampleRate;
        target.hp = onePole(std::max(40.0f, next.hp));
        target.lp = onePole(next.lp > 0.0f ? next.lp : 18000.0f);
        target.hpMix = next.hp > 0.0f ? 1.0f : 0.0f;
        target.lpMix = next.lp > 0.0f ? 1.0f : 0.0f;
        const float g = std::tan(3.14159265f * std::min(next.midHz / sampleRate, 0.45f));
        target.a1 = 1.0f / (1.0f + g * (g + damping));
        target.a2 = g * target.a1;
        target.a3 = g * target.a2;
        target.midMix = damping * (1.0f - std::pow(10.0f, next.midCut / 20.0f));
    }

    std::array<float, 2> preDelay(float left, float right)
    {
        approach(current.delay, target.delay);
        std::array<float, 2> input { left, right };
        const auto whole = static_cast<size_t>(current.delay);
        const float fraction = current.delay - static_cast<float>(whole);
        const auto length = channels[0].delay.size();
        const auto first = position >= whole ? position - whole : position + length - whole;
        const auto second = first == 0 ? length - 1 : first - 1;
        for (size_t i = 0; i < channels.size(); ++i)
        {
            auto& delay = channels[i].delay;
            delay[position] = input[i];
            input[i] = delay[first] + fraction * (delay[second] - delay[first]);
        }
        if (++position == length)
            position = 0;
        return input;
    }

    std::array<float, 2> equalise(std::array<float, 2> wet)
    {
        approach(current.hp, target.hp);
        approach(current.lp, target.lp);
        approach(current.hpMix, target.hpMix);
        approach(current.lpMix, target.lpMix);
        approach(current.a1, target.a1);
        approach(current.a2, target.a2);
        approach(current.a3, target.a3);
        approach(current.midMix, target.midMix);
        for (size_t i = 0; i < wet.size(); ++i)
        {
            auto& c = channels[i];
            float x = wet[i];
            c.hp += current.hp * (x - c.hp);
            x -= current.hpMix * c.hp;
            c.lp += current.lp * (x - c.lp);
            x += current.lpMix * (c.lp - x);
            const float v3 = x - c.ic2;
            const float band = current.a1 * c.ic1 + current.a2 * v3;
            const float low = c.ic2 + current.a2 * c.ic1 + current.a3 * v3;
            c.ic1 = 2.0f * band - c.ic1;
            c.ic2 = 2.0f * low - c.ic2;
            wet[i] = x - current.midMix * band;
        }
        return wet;
    }

private:
    struct Channel
    {
        std::vector<float> delay;
        float hp = 0, lp = 0, ic1 = 0, ic2 = 0;
    };

    struct Coefficients
    {
        float delay = 0, hp = 0, lp = 0, hpMix = 0, lpMix = 0;
        float a1 = 1, a2 = 0, a3 = 0, midMix = 0;
    };

    float onePole(float hz) const
    {
        // Choose the digital one-pole coefficient for a -3 dB cutoff.
        const float cosine = std::cos(6.2831853f * std::min(hz / sampleRate, 0.45f));
        const float distance = 1.0f - cosine;
        return std::sqrt(distance * (distance + 2.0f)) - distance;
    }

    void approach(float& value, float goal) const { value += smooth * (goal - value); }
    static constexpr float damping = 1.3f;
    std::array<Channel, 2> channels;
    Settings last { -1, -1, -1, -1, -1 };
    Coefficients current, target;
    size_t position = 0;
    float sampleRate = 44100, smooth = 0;
};
