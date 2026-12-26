#nullable enable
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;

namespace DotaSharp.API;

/// <summary>Short-lived identity owned by the issuing plugin. Use IEntities.TryRead to check it.</summary>
public abstract class EntityRef
{
    internal EntityRef() { }
}

/// <summary>Copied observations. NextIndex is null at the end, even if the last page is empty.</summary>
public sealed record EntityPage(IReadOnlyList<EntitySnapshot> Items, int? NextIndex);

/// <summary>Main-thread only. Failed or expired references cannot be renewed.</summary>
public interface IEntities
{
    bool TryCapture(int index, [NotNullWhen(true)] out EntityRef? reference);
    bool TryRead(EntityRef reference, [NotNullWhen(true)] out EntitySnapshot? snapshot);

    /// <summary>Reads signed CBaseEntity.m_iHealth. Only use health when the result is true.</summary>
    bool TryGetHealth(EntityRef reference, out int health);

    /// <summary>Scans up to 64 indices. Null means unavailable. The optional name is an exact match.</summary>
    EntityPage? Enumerate(int startIndex = 0, string? designerClassName = null);
}
