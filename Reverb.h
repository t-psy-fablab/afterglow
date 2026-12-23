#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

class Reverb
{
public:
    void prepare(double rate, int mode)
    {
        sampleRate = static_cast<float>(rate);
        smoothing = 1.0f - std::exp(-1.0f / (0.05f * sampleRate));
        for (size_t i = 0; i < lines.size(); ++i)
        {
            auto& line = lines[i];
            line = {};
            line.data.resize(static_cast<size_t>(sampleRate * 0.09f) + 8);
            line.phase = static_cast<float>(i) / 8.0f;
            line.step = (0.19f + 0.043f * static_cast<float>(i)) / sampleRate;
            line.randomState = 0x9e3779b9u * static_cast<std::uint32_t>(i + 1);
            line.chooseNextSegment(sampleRate);
        }
        constexpr std::array<float, 3> left { 3.3f, 6.7f, 10.1f };
        constexpr std::array<float, 3> right { 4.7f, 8.1f, 11.9f };
        for (size_t i = 0; i < 3; ++i)
        {
            diffusion[0][i].prepare(rate, left[i]);
            diffusion[1][i].prepare(rate, right[i]);
        }
        selected = -1;
        setMode(mode);
        active = target;
    }

    void clear()
    {
        for (auto& line : lines)
        {
            std::fill(line.data.begin(), line.data.end(), 0.0f);
            line.position = 0;
            line.filtered = 0.0f;
        }
        for (auto& channel : diffusion)
            for (auto& stage : channel)
            {
                std::fill(stage.delay.data.begin(), stage.delay.data.end(), 0.0f);
                stage.delay.position = 0;
            }
        active = target;
    }

    void setMode(int mode)
    {
        if (mode == selected)
            return;
        selected = mode;
        // Broadband decay estimates from the recorded salve tails.
        constexpr std::array<float, 3> decay { 1.24f, 2.45f, 7.8f };
        constexpr std::array<float, 3> highDecayRatio { 0.58f, 0.65f, 0.52f };
        constexpr std::array<float, 8> milliseconds { 17.3f, 23.9f, 29.7f, 34.1f,
                                                       39.7f, 47.3f, 53.9f, 61.1f };
        constexpr std::array<float, 3> size { 0.75f, 0.88f, 1.0f };
        constexpr std::array<float, 3> movementMs { 0.045f, 0.09f, 0.23f };
        constexpr std::array<float, 3> width { 0.8f, 0.92f, 1.0f };
        target.width = width[mode];
        target.drift = mode == 2 ? 1.0f : 0.0f;
        target.driftSamples = 0.00052f * sampleRate;
        target.depth = movementMs[mode] * 0.001f * sampleRate;
        for (size_t i = 0; i < lines.size(); ++i)
        {
            const float seconds = milliseconds[i] * size[mode] * 0.001f;
            target.delay[i] = seconds * sampleRate;
            target.low[i] = std::pow(0.001f, seconds / decay[mode]);
            target.high[i] = std::pow(0.001f, seconds / (decay[mode] * highDecayRatio[mode]));
        }
    }

    std::array<float, 2> process(float left, float right)
    {
        for (size_t i = 0; i < 2; ++i)
        {
            float& signal = i == 0 ? left : right;
            for (auto& stage : diffusion[i])
                signal = stage.process(signal);
        }

        approach(active.depth, target.depth);
        approach(active.width, target.width);
        approach(active.drift, target.drift);
        std::array<float, 8> feedback {};
        float wetLeft = 0.0f;
        float wetRight = 0.0f;
        constexpr std::array<float, 8> leftSigns  { 1, 1, -1, 1, -1, -1, 1, -1 };
        constexpr std::array<float, 8> rightSigns { 1, -1, 1, 1, 1, -1, -1, -1 };
        const float damping = dampingCoefficient;
        for (size_t i = 0; i < lines.size(); ++i)
        {
            auto& line = lines[i];
            approach(active.delay[i], target.delay[i], 0.15f);
            approach(active.low[i], target.low[i]);
            approach(active.high[i], target.high[i]);
            const float triangle = 1.0f - 4.0f * std::abs(line.phase - 0.5f);
            float offset = triangle * active.depth;
            if (active.drift > 0.00001f)
            {
                const float drift = line.nextDrift(sampleRate) * active.driftSamples;
                offset += active.drift * (drift - offset);
            }
            const float tap = line.read(active.delay[i] + offset);
            line.phase += line.step;
            if (line.phase >= 1.0f)
                line.phase -= 1.0f;
            line.filtered += damping * (tap - line.filtered);
            feedback[i] = active.high[i] * tap + (active.low[i] - active.high[i]) * line.filtered;
            wetLeft += leftSigns[i] * tap;
            wetRight += rightSigns[i] * tap;
        }
        for (size_t stride = 1; stride < feedback.size(); stride *= 2)
            for (size_t block = 0; block < feedback.size(); block += 2 * stride)
                for (size_t i = block; i < block + stride; ++i)
                {
                    const float first = feedback[i];
                    const float second = feedback[i + stride];
                    feedback[i] = first + second;
                    feedback[i + stride] = first - second;
                }

        for (size_t i = 0; i < lines.size(); ++i)
        {
            const float input = i % 2 == 0 ? left * leftSigns[i] : right * rightSigns[i];
            lines[i].push(0.35355339f * feedback[i] + 0.34f * input);
        }
        const float mid = 0.5f * (wetLeft + wetRight);
        const float side = 0.5f * active.width * (wetLeft - wetRight);
        return { 0.43f * (mid + side), 0.43f * (mid - side) };
    }

    void setDampingForRate(double rate)
    {
        dampingCoefficient = 1.0f - std::exp(-6.2831853f * 2400.0f / static_cast<float>(rate));
    }

private:
    struct Delay
    {
        std::vector<float> data;
        size_t position = 0;
        float filtered = 0.0f, phase = 0.0f, step = 0.0f;

        std::uint32_t randomState = 1u;
        float driftPhase = 0.0f, driftStep = 0.0f;
        float driftStart = 0.0f, driftEnd = 0.0f;

        float uniform()
        {
            randomState ^= randomState << 13;
            randomState ^= randomState >> 17;
            randomState ^= randomState << 5;
            return static_cast<float>(randomState >> 8) * (1.0f / 16777216.0f);
        }

        void chooseNextSegment(float rate)
        {
            driftStart = driftEnd;
            driftEnd = 2.0f * uniform() - 1.0f;
            driftStep = 1.0f / (rate * (0.34f + 1.18f * uniform()));
        }

        float nextDrift(float rate)
        {
            const float curve = driftPhase * driftPhase * (3.0f - 2.0f * driftPhase);
            const float value = driftStart + curve * (driftEnd - driftStart);
            driftPhase += driftStep;
            if (driftPhase >= 1.0f)
            {
                driftPhase -= 1.0f;
                chooseNextSegment(rate);
            }
            return value;
        }

        float read(float delay) const
        {
            const auto whole = static_cast<size_t>(delay);
            const float fraction = delay - static_cast<float>(whole);
            const size_t newer = position >= whole ? position - whole : position + data.size() - whole;
            const size_t older = newer == 0 ? data.size() - 1 : newer - 1;
            return data[newer] + fraction * (data[older] - data[newer]);
        }

        void push(float value)
        {
            data[position] = value;
            if (++position == data.size())
                position = 0;
        }
    };

    struct Allpass
    {
        Delay delay;
        void prepare(double rate, float ms)
        {
            delay = {};
            delay.data.resize(std::max<size_t>(1, static_cast<size_t>(rate * ms * 0.001)));
        }

        float process(float input)
        {
            const float previous = delay.data[delay.position];
            const float output = previous - 0.62f * input;
            delay.push(input + 0.62f * output);
            return output;
        }
    };

    void approach(float& value, float goal, float limit = 1.0f) const
    {
        value += std::clamp(smoothing * (goal - value), -limit, limit);
    }

    struct Settings
    {
        std::array<float, 8> delay {}, low {}, high {};
        float depth = 0.0f, width = 1.0f, drift = 0.0f, driftSamples = 0.0f;
    };

    std::array<Delay, 8> lines;
    std::array<std::array<Allpass, 3>, 2> diffusion;
    Settings active, target;
    float sampleRate = 44100.0f, smoothing = 0.0f, dampingCoefficient = 0.29f;
    int selected = -1;
};
