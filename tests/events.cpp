#include "game_events.h"
#include <cassert>
#include <set>
#include <string>

struct Event
{
    const char *name;
    bool present = true;
    const char *GetName() { return name; }
    bool HasKey(const std::string &key) { return present && key != "entindex_attacker"; }
    int GetInt(const std::string &key, int) { assert(key == "entindex_killed"); return 0; }
    const char *GetString(const std::string &key, const char *) { assert(key == "abilityname"); return ""; }
};
struct Listener { virtual void FireGameEvent(Event *) = 0; };
struct Manager
{
    std::set<std::string> names;
    Listener *owner = nullptr;
    bool fail = false, stuck = false;
    int adds = 0, removes = 0;
    bool FindListener(Listener *l, const char *name) { return owner == l && names.contains(name); }
    int AddListener(Listener *l, const char *name, bool server)
    {
        assert(server && !FindListener(l, name));
        if (fail) return -1;
        owner = l;
        names.insert(name);
        return adds++;
    }
    void RemoveListener(Listener *l)
    {
        assert(owner == l);
        ++removes;
        if (!stuck) names.clear();
    }
};

using Bridge = game_events::Bridge<Listener, Manager, Event, std::string>;
static Bridge bridge;
static int calls, queued, result;
static bool valid = true, unload, mainThread = true;
static int Send(int kind, int fields, int victim, int, const char *ability)
{
    assert(bridge.Busy());
    if (kind == 1) assert(fields == 1 && victim == 0);
    if (kind == 2) assert(calls == 1 ? ability && !*ability : !ability);
    ++calls;
    if (unload)
        for (int i = 0; i < 2; ++i)
            assert(!bridge.PrepareUnload([] { ++queued; }));
    return result;
}

int main()
{
    Manager manager;
    auto load = [&] {
        bridge.Initialize(&manager, [](Event *) { return valid; }, Send, [] { return mainThread; });
        bridge.Activate();
    };
    manager.fail = true;
    load();
    assert(bridge.status[0].error && manager.names.empty());
    manager.fail = false;
    bridge.Activate();
    bridge.Activate();
    assert(manager.adds == 3 && manager.names.size() == 3);
    Event kill{"entity_killed"}, cast{"dota_player_used_ability"}, state{"dota_game_state_change"};
    mainThread = false;
    manager.owner->FireGameEvent(&kill);
    assert(!calls);
    mainThread = true;
    manager.owner->FireGameEvent(&kill);
    bridge.FireGameEvent(&cast);
    cast.present = false;
    bridge.FireGameEvent(&cast);
    assert(calls == 3 && bridge.status[2].delivered == 2);
    assert(bridge.Stop() && manager.names.empty());
    bridge.FireGameEvent(&kill);
    assert(calls == 3);
    bridge.Activate();
    manager.names.clear();
    bridge.Activate();
    assert(manager.adds == 9);
    valid = false;
    bridge.FireGameEvent(&kill);
    assert(calls == 3 && !bridge.Stop());
    valid = true;
    manager.stuck = true;
    assert(!bridge.Stop());
    manager.stuck = false;
    assert(bridge.Stop());
    load();
    result = 3;
    bridge.FireGameEvent(&state);
    assert(bridge.status[0].received == 1 && !bridge.status[0].delivered);
    result = 5;
    unload = true;
    bridge.FireGameEvent(&state);
    assert(queued == 1 && !manager.names.empty() && bridge.status[0].delivered == 1);
    assert(bridge.PrepareUnload([] { assert(false); }) && manager.names.empty());
    load();
    assert(!bridge.status[0].received && manager.names.size() == 3 && bridge.Stop());
}
