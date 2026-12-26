using System;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using DotaSharp.API;
using DotaSharp.Core;

internal static unsafe partial class Program
{
    private static nint EntityBridge =>
        (nint)(delegate* unmanaged<int, int, EntityToken*, EntityRow*, int>)&QueryEntities;
    private static EntityToken occupant = new() { Session = 1, Map = 1, Handle = 0x8007, Revision = 1, Issued = 20 };
    private static bool removed, unavailable;
    private static int queryCalls, checkedReads;
    private static nint HealthBridge => (nint)(delegate* unmanaged<EntityToken*, int*, int>)&ReadHealth;
    private static int healthValue = 427, healthCalls;
    private static bool schemaUnavailable;
    private static nint WearableBridge =>
        (nint)(delegate* unmanaged<EntityToken*, WearableRow*, int, byte*, int, int>)&ReadWearables;
    private static int wearableCount = 1;
    private static bool wrongOwner;

    [UnmanagedCallersOnly]
    private static int ReadWearables(EntityToken* token, WearableRow* rows, int capacity, byte* reason, int bytes)
    {
        if (capacity != 64 || bytes != 128 || !occupant.Equals(*token)) return -1;
        if (schemaUnavailable)
        {
            "schema missing\0"u8.CopyTo(new Span<byte>(reason, bytes));
            return -1;
        }
        rows[0] = new WearableRow { Handle = 0x8008, Owner = token->Handle + (wrongOwner ? 0x8000u : 0u),
                                    Definition = 4133, Style = 255 };
        "dota_item_wearable\0"u8.CopyTo(new Span<byte>(rows->Name, 256));
        rows[1] = rows[0];
        return wearableCount;
    }

    [UnmanagedCallersOnly]
    private static int ReadHealth(EntityToken* token, int* value)
    {
        ++healthCalls;
        *value = healthValue;
        if (removed || !occupant.Equals(*token)) return -1;
        return schemaUnavailable ? 0 : 1;
    }

    [UnmanagedCallersOnly]
    private static int QueryEntities(int first, int count, EntityToken* expected, EntityRow* rows)
    {
        ++queryCalls;
        if (expected != null) ++checkedReads;
        if (unavailable || first < 0 || count is < 1 or > 64 || first + count > 32767) return -1;
        int used = 0;
        for (int i = first; i < first + count; ++i)
        {
            if (i != 0 && i != 32766 && (i != 7 || removed)) continue;
            // Return the current occupant even for a stale request to exercise the managed guard.
            var row = rows + used++;
            row->Token = occupant;
            if (i != 7) row->Token.Handle = (uint)i;
            var name = new Span<byte>(row->Name, 256);
            if (i == 7) "npc_dota_creep_lane\0"u8.CopyTo(name);
            else "other\0"u8.CopyTo(name);
        }
        return used;
    }

    private static EntityRef TestEntities(IFramework services)
    {
        var entities = services.Entities;
        EntityRef Capture()
        {
            Check(entities.TryCapture(7, out var reference));
            return reference;
        }
        var page = entities.Enumerate();
        Check(page.NextIndex == 64 && page.Items.Select(x => x.Index).SequenceEqual(new[] { 0, 7 }));
        Check(entities.Enumerate(64).Items.Count == 0 && entities.Enumerate(64).NextIndex == 128);
        Check(entities.Enumerate(32766) is { NextIndex: null, Items.Count: 1 });
        Check(entities.Enumerate(0, "npc_dota_creep_lane").Items.Single().Index == 7);
        Check(entities.Enumerate(0, "NPC_DOTA_CREEP_LANE").Items.Count == 0);
        Check(!entities.TryCapture(8, out _));
        var held = Capture();
        int calls = queryCalls;
        Check(!entities.TryCapture(-1, out _) && entities.Enumerate(32767) == null);
        Task.Run(() => Check(!entities.TryRead(held, out _) && !entities.TryCapture(7, out _) &&
                             entities.Enumerate() == null)).GetAwaiter().GetResult();
        var other = ((Framework)services).CreateScope();
        int before = healthCalls;
        Task.Run(() => Check(!entities.TryGetHealth(held, out _))).GetAwaiter().GetResult();
        Check(!other.Entities.TryGetHealth(held, out _) && healthCalls == before);
        Check(!other.Entities.TryRead(held, out _) && queryCalls == calls);
        Check(other.Entities.TryCapture(7, out var foreign));
        other.Close();
        Check(!other.Entities.TryRead(foreign, out _) && !entities.TryRead(foreign, out _));
        int checks = checkedReads;
        Check(entities.TryRead(held, out var copy) && copy == page.Items[1]);
        Check(entities.TryRead(held, out _) && checkedReads == checks + 2);
        Check(entities.TryGetHealth(held, out int hp) && hp == 427);
        Check(entities.TryGetWearables(held, out var parts, out var error) && error == null &&
              parts.Single() == new WearableSnapshot(0x8008, "dota_item_wearable", occupant.Handle, 4133, 255));
        Check(!other.Entities.TryGetWearables(held, out _, out _));
        Task.Run(() => Check(!entities.TryGetWearables(held, out _, out _))).GetAwaiter().GetResult();
        foreach (int count in new[] { -1, 2, 65 })
        {
            wearableCount = count;
            Check(!entities.TryGetWearables(held, out var bad, out _) && bad.Count == 0);
        }
        wearableCount = 0;
        Check(entities.TryGetWearables(held, out var empty, out _) && empty.Count == 0);
        wearableCount = 1;
        wrongOwner = true;
        Check(!entities.TryGetWearables(held, out _, out _));
        wrongOwner = false;
        schemaUnavailable = true;
        Check(!entities.TryGetWearables(held, out _, out error) && error == "schema missing");
        Check(!entities.TryGetHealth(held, out hp) && hp == 0 && entities.TryRead(held, out _));
        Check(entities.Enumerate().Items.Count == 2);
        schemaUnavailable = false;
        healthValue = 0;
        Check(entities.TryGetHealth(held, out hp) && hp == 0);
        healthValue = 427;
        var stale = Capture();
        occupant.Handle += 0x8000;
        Check(!entities.TryGetWearables(stale, out _, out _));
        Check(!entities.TryGetHealth(stale, out _));
        occupant.Handle -= 0x8000;
        Check(!entities.TryGetHealth(stale, out _));
        removed = true;
        Check(!entities.TryRead(held, out _) && !entities.TryCapture(7, out _));
        removed = false;
        Check(!entities.TryRead(held, out _) && copy.DesignerClassName == "npc_dota_creep_lane");
        held = Capture();
        occupant.Handle += 0x8000;
        Check(!entities.TryRead(held, out _));
        occupant.Handle -= 0x8000;
        Check(!entities.TryRead(held, out _));
        held = Capture();
        ++occupant.Revision; // Identical raw handle after observed wrap.
        Check(!entities.TryRead(held, out _));
        held = Capture();
        ++occupant.Map;
        StartMap();
        Check(!entities.TryGetHealth(held, out _));
        Check(!entities.TryRead(held, out _));
        held = Capture();
        ++occupant.Session;
        Check(!entities.TryRead(held, out _));
        unavailable = true;
        Check(!entities.TryCapture(7, out _) && entities.Enumerate() == null);
        unavailable = false;
        return Capture();
    }

    private static void TestEntityCommands()
    {
        void Run(string command, string arg, string expected)
        {
            Lines.Clear();
            fixed (byte* key = System.Text.Encoding.UTF8.GetBytes(command + "\0"),
                         value = System.Text.Encoding.UTF8.GetBytes(arg + "\0"))
            {
                byte** args = stackalloc byte*[2] { key, value };
                notify(key, -1, arg.Length == 0 ? 1 : 2, args);
            }
            Check(Lines.Any(line => line.Contains(expected)));
        }
        Run("ds_entity_list", "npc_dota_creep_lane", "listed=1 next=64");
        Run("ds_entity_list", "32766", "listed=1 next=end");
        Run("ds_wearables", "-1", "Usage: ds_wearables <heroIndex>");
        Run("ds_wearables", "7", "wearables index=7 count=1");
        Run("ds_wearables", "7", "class=dota_item_wearable owner=0x00008007 match=1 def=4133 style=255");
        schemaUnavailable = true;
        Run("ds_wearables", "7", "wearables unavailable index=7 reason=schema missing");
        schemaUnavailable = false;
        Run("ds_entity_hold", "7", "held index=7");
        Run("ds_entity_health", "", "health=427");
        Run("ds_entity_check", "", "valid index=7");
        occupant.Handle += 0x8000;
        Run("ds_entity_health", "", "health unavailable");
        Run("ds_entity_check", "", "held reference invalid");
        Run("ds_entity_hold", "7", "held index=7");
        Command("reload TestPlugin", "context collected", "Loaded TestPlugin");
        Run("ds_entity_check", "", "no held reference");
    }
}
