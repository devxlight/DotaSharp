#pragma once
#include <atomic>
#include <optional>

struct ClockDiagnostics
{
    using Count = unsigned long long;
    // These callbacks can enter before the main-thread check.
    std::atomic<Count> calls{0}, simulating{0}, wrongThread{0}, levelInit{0}, levelShutdown{0};

    // Only the main thread updates or prints the remaining fields.
    Count inactive = 0, ended = 0, notSimulating = 0, unreadable = 0, lateStart = 0;
    Count advanced = 0, unchangedOrNonConsecutive = 0, invalid = 0;
    std::optional<long long> lastTickStep;
    std::optional<double> lastResult;

    void Reset() noexcept
    {
        calls = 0;
        simulating = 0;
        wrongThread = 0;
        levelInit = 0;
        levelShutdown = 0;
        inactive = ended = notSimulating = unreadable = lateStart = 0;
        advanced = unchangedOrNonConsecutive = invalid = 0;
        lastTickStep.reset();
        lastResult.reset();
    }

    void Record(int previous, int current, double result) noexcept
    {
        if (previous >= 0) lastTickStep = static_cast<long long>(current) - previous;
        else lastTickStep.reset();
        lastResult = result;
        if (result > 0) ++advanced;
        else if (result == 0) ++unchangedOrNonConsecutive;
        else ++invalid;
    }
};
