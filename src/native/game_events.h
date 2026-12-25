#pragma once
#include <array>
#include <cstring>
#include <cstdint>

namespace game_events
{
struct Status
{
    const char *name;
    bool registered = false;
    unsigned long long received = 0, delivered = 0;
    const char *error = nullptr;
};

// The game owns events. No borrowed event or string survives the synchronous call.
template<class Listener, class Manager, class Event, class Key>
class Bridge final : public Listener
{
    Manager *manager = nullptr;
    bool (*onThread)() = nullptr;
    bool (*valid)(Event *) = nullptr;
    int (*deliver)(int, int, int, int, const char *) = nullptr;
    unsigned depth = 0;
    bool listening = false, attached = false, queued = false;

    bool Check()
    {
        if (manager && valid(nullptr)) return true;
        listening = false;
        fault = "manager validation failed";
        return false;
    }

public:
    std::array<Status, 3> status{};
    const char *fault = nullptr;
    bool Busy() const { return depth != 0; }

    void Initialize(Manager *source, bool (*check)(Event *),
                    int (*send)(int, int, int, int, const char *), bool (*mainThread)())
    {
        onThread = mainThread;
        manager = source;
        valid = check;
        deliver = send;
        status = {Status{"dota_game_state_change"}, Status{"entity_killed"},
                  Status{"dota_player_used_ability"}};
        fault = nullptr;
        queued = listening = attached = false;
    }

    void Activate()
    {
        if (!manager || Busy() || !Check()) return;
        listening = true;
        for (auto &s : status)
        {
            if (!manager->FindListener(this, s.name))
            {
                manager->AddListener(this, s.name, true);
                if (!manager->FindListener(this, s.name))
                {
                    s.registered = false;
                    s.error = "registration failed";
                    continue;
                }
            }
            attached = s.registered = true;
            if (s.error && !std::strcmp(s.error, "registration failed")) s.error = nullptr;
        }
    }

    void Refresh()
    {
        if (!listening || Busy() || !Check()) return;
        for (auto &s : status) s.registered = manager->FindListener(this, s.name);
    }

    bool Stop()
    {
        listening = false;
        if (Busy()) return false;
        if (!attached) return true;
        if (!Check()) return false;
        manager->RemoveListener(this);
        attached = false;
        for (auto &s : status)
        {
            s.registered = manager->FindListener(this, s.name);
            if (s.registered)
            {
                attached = true;
                s.error = "removal failed";
            }
        }
        return !attached;
    }

    template<class Queue>
    bool PrepareUnload(Queue enqueue)
    {
        if (!Busy()) { queued = false; return Stop(); }
        if (!queued)
        {
            queued = true;
            enqueue();
        }
        return false;
    }

    void FireGameEvent(Event *event) noexcept override
    {
        if (!onThread() || !event || !listening) return;
        ++depth;
        try
        {
            if (!valid(event)) fault = "event or manager validation failed";
            else Receive(event);
        }
        catch (...) { fault = "native event decode failed"; }
        --depth;
    }

private:
    void Receive(Event *event)
    {
        const char *name = event->GetName();
        if (!name) { fault = "missing event name"; return; }
        for (int kind = 0; kind < 3; ++kind)
        {
            auto &s = status[kind];
            if (std::strcmp(s.name, name)) continue;
            ++s.received;
            int fields = 0, victim = 0, attacker = 0;
            const char *ability = nullptr;
            if (kind == 1)
            {
                const Key killed("entindex_killed"), source("entindex_attacker");
                if (event->HasKey(killed)) { fields |= 1; victim = event->GetInt(killed, 0); }
                if (event->HasKey(source)) { fields |= 2; attacker = event->GetInt(source, 0); }
            }
            if (kind == 2)
            {
                const Key key("abilityname");
                if (event->HasKey(key)) ability = event->GetString(key, "");
            }
            const int rc = deliver(kind, fields, victim, attacker, ability);
            if (rc == 0 || rc == 5) ++s.delivered;
            if (rc) s.error = rc == 5 ? "managed handler threw" : "managed delivery failed";
            return;
        }
    }
};
}
