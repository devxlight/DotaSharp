#pragma once

namespace hosting
{
    using Log = void (*)(const char *) noexcept;
    void Start(Log log, const char *version) noexcept;
    int Ping(const char *text) noexcept;
    int Plugins(const char *text) noexcept;
    bool Stop(Log log) noexcept;
    const char *Status() noexcept;
}
