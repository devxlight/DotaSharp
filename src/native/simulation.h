#pragma once
#include <cmath>
#include <limits>

// Accept only consecutive simulation ticks whose time and interval agree.
// Never convert a gap in observations into elapsed wall time.
struct SimulationClock
{
    int tick = -1;
    float time = 0;
    float interval = 0;

    double Observe(int next, float now, float step) noexcept
    {
        if (next < 0 || !std::isfinite(now) || !std::isfinite(step) ||
            step < 0.001f || step > 0.1f || now < 0 ||
            std::abs(double(next) * step - now) > step * 2 + now * 2e-6)
        {
            tick = -1;
            return -1;
        }
        if (next == tick && time == now && interval == step) return 0;
        bool consecutive = tick >= 0 && next > tick && next - tick == 1;
        bool agrees = interval == step && now > time &&
            std::abs(double(now) - time - step) <= step * 0.05 + now * std::numeric_limits<float>::epsilon();
        tick = next;
        time = now;
        interval = step;
        if (!consecutive) return 0;
        if (!agrees) return -1;
        return step > 0.1 ? 0.1 : step;
    }
};
