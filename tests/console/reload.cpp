#include "console.h"
#include "clock_diagnostics.h"
#include "simulation.h"
#include "game_frame.h"
#include <type_traits>

namespace
{
constexpr std::uintptr_t image = 0x7FF88ED10000;
constexpr auto entry = image + 0x23D0330;
static_assert(game_frame::Slot == 20);
constexpr game_frame::Build engine{0x6B25CA1E, 0x972000}, server{0x6B2C2738, 0x6CFC000};
static_assert(!game_frame::Mismatch(engine, server, image, entry));
static_assert(game_frame::Mismatch({0x6B25CA1F, engine.size}, server, image, entry) != nullptr);
static_assert(game_frame::Mismatch({engine.stamp, 0x973000}, server, image, entry) != nullptr);
static_assert(game_frame::Mismatch(engine, {0x6B2C2739, server.size}, image, entry) != nullptr);
static_assert(game_frame::Mismatch(engine, {server.stamp, 0x6CFD000}, image, entry) != nullptr);
static_assert(game_frame::Mismatch(engine, server, image, image + 0x23D0240) != nullptr);
static_assert(game_frame::Mismatch(engine, server, image, 0) != nullptr);

// Model KHook's persistent slot and per-load callback as separate lifetimes.
struct TestHook
{
    int *&callback;
    bool valid;
    TestHook(int *&slot, int &calls, bool registered) : callback(slot), valid(registered)
    {
        assert(!callback);
        if (valid) callback = &calls;
    }
    ~TestHook() { callback = nullptr; }
    bool RegisteredAt(std::uintptr_t) const { return valid; }
};

void TestFrameReload()
{
    constexpr std::uintptr_t table = image + 0x49BE910, trampoline = 0x12340000;
    std::uintptr_t target = trampoline, original = entry;
    std::uintptr_t afterAdd = trampoline, afterOriginal = entry;
    int *callback = nullptr;
    int calls[4]{}, installs = 0, cycle = 0;
    bool valid = true;
    game_frame::Registration<TestHook> frame;
    auto attach = [&](std::uintptr_t vtable, game_frame::Build build) {
        return frame.Attach(engine, build, image, vtable,
            [&](std::uintptr_t) { return target; },
            [&](std::uintptr_t) { return original; },
            [&](auto &hook) {
                ++installs;
                hook.emplace(callback, calls[cycle], valid);
                target = afterAdd;
                original = afterOriginal;
            });
    };
    auto tick = [&] { if (callback) ++*callback; };

    // Even an apparently correct original cannot authorize an unknown patch.
    assert(attach(table, server) && !installs);
    target = entry;
    for (cycle = 0; cycle < 3; ++cycle)
    {
        assert(!attach(table, server));
        assert(frame.Registered() && frame.Matches(table, target, entry));
        assert(attach(table, server) && installs == cycle + 1);
        tick();
        frame.Detach();
        assert(!frame.Registered() && !callback && target == trampoline);
        tick();
        assert(calls[cycle] == 1);
    }
    assert(attach(table + 8, server));
    assert(attach(table, {server.stamp + 1, server.size}));
    target = trampoline + 8;
    assert(attach(table, server));
    target = trampoline;
    original = image + 0x23D0240;
    assert(attach(table, server) && installs == 3);

    // Roll back registration failures and changes during Add.
    original = entry;
    valid = false;
    assert(attach(table, server) && !frame.Registered());
    valid = true;
    afterAdd = trampoline + 8;
    assert(attach(table, server) && !callback);
    assert(attach(table, server) && installs == 5);
    target = afterAdd = trampoline;
    afterOriginal = 0;
    assert(attach(table, server) && !callback);
    original = afterOriginal = entry;
    assert(!attach(table, server));
    tick();
    frame.Detach();
    assert(!callback && calls[3] == 1);
}

void TestGlobals()
{
    std::uintptr_t pointer = 0;
    std::optional<std::uintptr_t> address;
    bool slotReadable = false;
    int slotReads = 0, sampleReads = 0;
    game_frame::GlobalsSample sample;
    auto read = [&](std::uintptr_t source, auto &out) {
        if constexpr (std::is_same_v<decltype(out), std::uintptr_t &>)
        {
            ++slotReads;
            assert(source == image + 0x597A6C0);
            out = pointer;
            return slotReadable;
        }
        else
        {
            ++sampleReads;
            assert(source == pointer);
            if (source != 0x10000 && source != 0x20000) return false;
            const int tick = source == 0x10000 ? 10 : 11;
            const float interval = 0.05f, time = tick * interval;
            std::byte bytes[0x58]{};
            std::memcpy(bytes + 0x30, &time, sizeof(time));
            std::memcpy(bytes + 0x44, &tick, sizeof(tick));
            std::memcpy(bytes + 0x54, &interval, sizeof(interval));
            std::memcpy(&out, bytes, sizeof(bytes));
            return true;
        }
    };
    assert(!game_frame::ReadGlobals(0, read, address, sample) && slotReads == 0);
    auto capture = [&] { return game_frame::ReadGlobals(image, read, address, sample); };
    assert(!capture() && !address);
    slotReadable = true;
    assert(!capture() && address == 0);
    pointer = image + 0x597A2E0;
    assert(!capture() && address == pointer && sampleReads == 0);
    pointer = 0x10000;
    assert(capture() && address == pointer && sample.tickcount == 10);
    SimulationClock clock;
    assert(clock.Observe(sample.tickcount, sample.curtime, sample.interval) == 0);
    pointer = 0x20000;
    assert(capture() && address == pointer && sample.tickcount == 11);
    assert(clock.Observe(sample.tickcount, sample.curtime, sample.interval) == 0.05f);
    pointer = 0x30000;
    assert(!capture() && address == pointer);
    slotReadable = false;
    assert(!capture() && !address && sampleReads == 3);
}
}

static int rejections;
static void LogLine(const char *line) noexcept
{
    assert(strstr(line, "Command ds_") && strstr(line, " argc=1: rejected: "));
    ++rejections;
}
static int builtinCalls, managedCalls;
static void BuiltinCommand(const CCommandContext &, const CCommand &) { ++builtinCalls; }
static void Dispatch(const char *, int slot, int, const char **)
{
    assert(slot == -1);
    ++managedCalls;
}

int main()
{
    TestFrameReload();
    TestGlobals();
    ClockDiagnostics stats;
    assert(!stats.lastResult && !stats.lastTickStep);
    stats.Record(-1, 10, 0);
    assert(!stats.lastTickStep && stats.lastResult == 0);
    stats.Record(10, 11, 0.05);
    assert(stats.lastTickStep == 1 && stats.lastResult == 0.05);
    stats.Record(11, 11, 0);
    assert(stats.lastTickStep == 0);
    stats.Record(11, 500, 0);
    assert(stats.lastTickStep == 489);
    stats.Record(500, 501, -1);
    assert(stats.advanced == 1 && stats.unchangedOrNonConsecutive == 3 && stats.invalid == 1);
    assert(stats.lastTickStep == 1 && stats.lastResult == -1);
    stats.Reset();
    assert(!stats.lastTickStep && !stats.lastResult);
    assert(!stats.advanced && !stats.unchangedOrNonConsecutive && !stats.invalid);

    SimulationClock clock;
    assert(clock.Observe(10, 0.5f, 0.05f) == 0);
    assert(clock.Observe(11, 0.55f, 0.05f) == 0.05f);
    assert(clock.Observe(11, 0.55f, 0.05f) == 0);
    assert(clock.Observe(500, 25, 0.05f) == 0);
    assert(clock.Observe(501, 25, 0.05f) < 0);
    assert(clock.Observe(1, 0.05f, 0.05f) == 0);
    assert(clock.Observe(2, 0.1f, 0.05f) == 0.05f);
    assert(clock.Observe(3, NAN, 0.05f) < 0);
    assert(clock.Observe(4, 0.2f, 0) < 0);
    assert(clock.Observe(5, 23, 0.05f) < 0);

    using namespace plugin_console;
    ICvar registry, other;
    char error[128];
    Builtin commands[] = {
        {"ds_dotnet", "", BuiltinCommand}, {"ds_ping", "", BuiltinCommand},
        {"ds_plugins", "", BuiltinCommand}, {"ds_version", "", BuiltinCommand},
        {"ds_clock", "", BuiltinCommand}
    };
    constexpr int builtinCount = sizeof(commands) / sizeof(commands[0]);
    const wchar_t *args[] = {L"-dedicated", L"folder -dedicated", L"-dedicatedX", L"-DEDICATED"};
    assert(DetectMode(3, args) == ServerMode::Listen);
    assert(DetectMode(4, args) == ServerMode::Dedicated);
    auto attach = [&](ServerMode server = ServerMode::Listen) {
        return Attach(&registry, server, commands, builtinCount, error, sizeof(error));
    };
    auto add = [](int kind, const char *name) {
        auto result = Call(kind, name, "", "1", Dispatch);
        assert(result);
        return *result == 0;
    };

    // A foreign name halfway through startup must roll back earlier callbacks.
    registry.variables["ds_plugins"] = Ref{100};
    assert(!attach());
    assert(!registry.commands["ds_dotnet"].callback && !registry.commands["ds_ping"].callback);
    registry.variables.erase("ds_plugins");
    registry.commands["foreign"] = Ref{101};
    registry.variables["foreign_var"] = Ref{102};
    for (int cycle = 1; cycle <= 3; ++cycle)
    {
        assert(attach());
        assert(!attach());
        for (auto &cmd : commands)
            registry.commands.at(cmd.name).callback({}, {cmd.name});
        assert(builtinCalls == builtinCount * cycle);
        assert(!add(0, "foreign") && !add(4, "foreign_var"));
        assert(!add(0, "ds_version"));
        assert(add(4, "ds_greeting") && add(0, "ds_hello"));
        registry.commands.at("ds_hello").callback({}, {"ds_hello"});
        assert(managedCalls == cycle);
        assert(add(5, "ds_greeting"));
        assert(!add(2, "ds_greeting"));
        DetachAll();
        for (auto &[name, ref] : registry.commands) assert(!ref.callback && !ref.registration);
        assert(!registry.variables.at("ds_greeting").registration);
    }
    assert(!rejections);
    for (auto server : {ServerMode::Listen, ServerMode::Dedicated})
    {
        assert(attach(server));
        assert(add(0, "ds_hello"));
        for (int slot : {-2, -1, 0, 1})
        for (int target : {-2, CT_NO_TARGET, 0, 1})
        {
            bool allowed = (slot == -1 && target == CT_NO_TARGET) ||
                (target == 0 && slot == (server == ServerMode::Dedicated ? -1 : 0));
            builtinCalls = managedCalls = rejections = 0;
            CCommandContext context{slot, target};
            for (auto &cmd : commands)
                registry.commands.at(cmd.name).callback(context, {cmd.name});
            registry.commands.at("ds_hello").callback(context, {"ds_hello"});
            assert(builtinCalls == (allowed ? builtinCount : 0));
            assert(managedCalls == (allowed ? 1 : 0));
            assert(rejections == (allowed ? 0 : builtinCount + 1));
        }
        DetachAll();
    }
    assert(!Attach(&other, ServerMode::Listen, commands, builtinCount, error, sizeof(error)));
    registry.commands["ds_hello"].callback = BuiltinCommand;
    registry.variables["ds_greeting"].index = 103;
    assert(attach());
    assert(!add(0, "ds_hello") && !add(4, "ds_greeting"));
    DetachAll();
    assert(registry.commands["ds_hello"].callback == BuiltinCommand);
}
