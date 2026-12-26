#pragma once

namespace entities { struct Token; struct Row; }
namespace schema_reader { struct WearableRow; }

namespace hosting
{
    using Log = void (*)(const char *) noexcept;
    using Dispatch = void (*)(const char *, int, int, const char **);
    using Console = const char *(*)(int, const char *, const char *, const char *, Dispatch) noexcept;
    using Query = int (*)(int, int, const entities::Token *, entities::Row *) noexcept;
    using Health = int (*)(const entities::Token *, int *) noexcept;
    using Wearables = int (*)(const entities::Token *, schema_reader::WearableRow *, int, char *, int) noexcept;
    void Start(Log log, const char *version, Console console = nullptr, Query query = nullptr,
               Health health = nullptr, Wearables wearables = nullptr) noexcept;
    int Ping(const char *text) noexcept;
    int Plugins(const char *text) noexcept;
    enum class Event : int { Tick, MapStart, MapEnd };
    int ServerEvent(Event kind, double delta = 0, const char *map = nullptr) noexcept;
    int GameNotification(int kind, int fields, int victim, int attacker, const char *ability,
                         const char *victimClass, const char *attackerClass) noexcept;
    bool Stop(Log log) noexcept;
    const char *Status() noexcept;
}
