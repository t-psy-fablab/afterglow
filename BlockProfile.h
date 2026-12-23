#pragma once

#include <chrono>

namespace blockProfile
{
using Clock = std::chrono::steady_clock;

struct Times
{
    Clock::duration voices {};
    Clock::duration effects {};
};

inline thread_local Times* current = nullptr;
}
