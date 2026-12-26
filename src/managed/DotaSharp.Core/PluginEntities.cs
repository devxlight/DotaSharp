using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using DotaSharp.API;

namespace DotaSharp.Core;

// Keep in sync with entities.h. No pointers into engine storage.
[StructLayout(LayoutKind.Sequential)]
internal struct EntityToken
{
    internal ulong Session, Map, Revision, Issued;
    internal uint Handle;
}

[StructLayout(LayoutKind.Sequential)]
internal unsafe struct EntityRow
{
    internal EntityToken Token;
    internal fixed byte Name[256];
}

[StructLayout(LayoutKind.Sequential)]
internal unsafe struct WearableRow
{
    internal uint Handle, Owner, Definition, Style;
    internal fixed byte Name[256];
}

internal sealed unsafe class PluginEntities(Framework owner, nint address, nint readHealth, nint readWearables) : IEntities
{
    private const int Mask = 0x7fff, Batch = 64;
    private readonly object scope = new();

    // Holding a reference must not retain the plugin or its callbacks.
    private sealed class Held(object scope, EntityToken token) : EntityRef
    {
        internal readonly object Scope = scope;
        internal readonly EntityToken Token = token;
        internal bool Retired;
    }

    private int Query(int first, int count, EntityToken* expected, EntityRow* rows)
    {
        if (!owner.IsMainThread || first < 0 || first > Mask - count) return -1;
        var call = (delegate* unmanaged<int, int, EntityToken*, EntityRow*, int>)address;
        return call(first, count, expected, rows);
    }

    private static EntitySnapshot Copy(EntityRow* row)
    {
        var text = new ReadOnlySpan<byte>(row->Name, 256);
        int length = text.IndexOf((byte)0);
        return length <= 0 ? null : new EntitySnapshot((int)(row->Token.Handle & Mask),
                                                       Encoding.UTF8.GetString(text[..length]));
    }

    public bool TryCapture(int index, out EntityRef reference)
    {
        reference = null;
        EntityRow row = default;
        if (Query(index, 1, null, &row) != 1 || (row.Token.Handle & Mask) != index ||
            row.Token.Handle >= uint.MaxValue - 1 || row.Token.Session == 0 || row.Token.Map == 0 ||
            Copy(&row) == null) return false;
        reference = new Held(scope, row.Token);
        return true;
    }

    public bool TryRead(EntityRef reference, out EntitySnapshot snapshot)
    {
        snapshot = null;
        if (!owner.IsMainThread || reference is not Held held || held.Scope != scope || held.Retired)
            return false;
        var expected = held.Token;
        EntityRow row = default;
        if (Query((int)(expected.Handle & Mask), 1, &expected, &row) == 1 &&
            row.Token.Equals(held.Token)) snapshot = Copy(&row);
        held.Retired = snapshot == null;
        return !held.Retired;
    }

    public bool TryGetHealth(EntityRef reference, out int health)
    {
        health = default;
        if (!owner.IsMainThread || reference is not Held held || held.Scope != scope || held.Retired)
            return false;
        var call = (delegate* unmanaged<EntityToken*, int*, int>)readHealth;
        var token = held.Token;
        int value = default;
        int status = call(&token, &value);
        if (status < 0) held.Retired = true;
        if (status != 1) return false;
        health = value;
        return true;
    }

    public bool TryGetWearables(EntityRef hero, out IReadOnlyList<WearableSnapshot> items, out string error)
    {
        items = Array.Empty<WearableSnapshot>();
        error = "inactive, foreign or stale hero reference";
        if (hero is not Held held || !TryRead(held, out _)) return false;
        var call = (delegate* unmanaged<EntityToken*, WearableRow*, int, byte*, int, int>)readWearables;
        var token = held.Token;
        const int reasonBytes = 128;
        byte* reason = stackalloc byte[reasonBytes];
        var message = new Span<byte>(reason, reasonBytes);
        message.Clear();
        WearableRow* rows = stackalloc WearableRow[Batch];
        int count = call(&token, rows, Batch, reason, reasonBytes);
        error = "invalid wearable response";
        if (count < 0)
        {
            int length = message.IndexOf((byte)0);
            if (length > 0) error = Encoding.UTF8.GetString(message[..length]);
            return false;
        }
        if (count > Batch) return false;
        var snapshots = new List<WearableSnapshot>(count);
        var seen = new HashSet<uint>();
        for (int i = 0; i < count; ++i)
        {
            var row = rows + i;
            var text = new ReadOnlySpan<byte>(row->Name, 256);
            int length = text.IndexOf((byte)0);
            if (length <= 0 || row->Owner != held.Token.Handle || row->Style > byte.MaxValue ||
                row->Handle >= uint.MaxValue - 1 || (row->Handle & Mask) == Mask ||
                !seen.Add(row->Handle)) return false;
            snapshots.Add(new(row->Handle, Encoding.UTF8.GetString(text[..length]), row->Owner,
                              row->Definition, (byte)row->Style));
        }
        items = snapshots.AsReadOnly();
        error = null;
        return true;
    }

    public EntityPage Enumerate(int startIndex = 0, string designerClassName = null)
    {
        if (startIndex < 0 || startIndex >= Mask) return null;
        int count = Math.Min(Batch, Mask - startIndex);
        EntityRow* rows = stackalloc EntityRow[count];
        int used = Query(startIndex, count, null, rows);
        if (used < 0 || used > count) return null;
        var items = new List<EntitySnapshot>();
        int previous = startIndex - 1;
        for (int i = 0; i < used; ++i)
        {
            var snapshot = Copy(rows + i);
            if (snapshot == null || snapshot.Index <= previous || snapshot.Index >= startIndex + count)
                return null;
            previous = snapshot.Index;
            if (designerClassName == null || designerClassName == snapshot.DesignerClassName)
                items.Add(snapshot);
        }
        return new EntityPage(items.AsReadOnly(), startIndex + count < Mask ? startIndex + count : null);
    }
}
