#pragma once

namespace hosting
{
    using Log = void (*)(const char *) noexcept;
    void Start(Log log) noexcept;
    void Stop(Log log) noexcept;
    const char *Status() noexcept;
}
