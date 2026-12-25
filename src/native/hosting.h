#pragma once

namespace hosting
{
    using Log = void (*)(const char *) noexcept;
    using Dispatch = void (*)(const char *, int, int, const char **);
    using Console = const char *(*)(int, const char *, const char *, const char *, Dispatch) noexcept;
    void Start(Log log, const char *version, Console console = nullptr) noexcept;
    int Ping(const char *text) noexcept;
    int Plugins(const char *text) noexcept;
    enum class Event : int { Tick, MapStart, MapEnd };
    int ServerEvent(Event kind, double delta = 0, const char *map = nullptr) noexcept;
    bool Stop(Log log) noexcept;
    const char *Status() noexcept;
}
