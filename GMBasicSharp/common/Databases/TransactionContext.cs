// FILE: Basic.Databases.TransactionContext.cs

// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

namespace Basic.Databases;

/// <summary>
/// Livelli di isolamento delle transazioni supportati dai motori di database (usati da
/// `BEGIN TRANSACTION ... LEVEL ...` e dal bridge verso il motore C).
/// </summary>
/// <remarks>I vecchi `TransactionContext`/`ITransactionalFileHandle` managed erano senza
/// riferimenti (le transazioni le gestisce il motore C con il proprio WAL): rimossi il
/// 2026-12-10. Resta solo l'enum, referenziato da IlRuntime per mappare il livello.</remarks>
public enum IsolationLevel
{
    /// <summary>Livello 1: previene le letture sporche. Default.</summary>
    ReadCommitted,

    /// <summary>Livello 2: previene le letture non ripetibili.</summary>
    RepeatableRead,

    /// <summary>Livello 3: previene le letture fantasma (più stringente).</summary>
    Serializable
}
