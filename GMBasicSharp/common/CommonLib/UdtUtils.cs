// FILE: CommonLib.UdtUtils.cs
// Utility UDT sul runtime C condiviso: il registro handle VARPTR/STRPTR e il calcolo
// dell'allineamento vivono in `gmb_udt_abi.c` (gmb_runtime_core). Qui resta solo la
// chiave d'identità del tipo/oggetto C# (identity hash dei riferimenti / hash per
// contenuto dei value type), che è adattamento host.

using System.Runtime.CompilerServices;

namespace CommonLib;

/// <summary>Utility per User-Defined Types (UDT).</summary>
public static class UdtUtils
{
    /// <summary>Token opaco di identità per VARPTR/STRPTR (mai 0, non dereferenziabile):
    /// value type per contenuto, riferimenti per identità dell'oggetto; spazio handle C.</summary>
    public static long VarPtr(object? value)
    {
        if (value == null) return 0;
        var t = value.GetType();
        long key = t.IsValueType ? HashCode.Combine(t, value) : RuntimeHelpers.GetHashCode(value);
        return UdtUtilsNative.VarPtr(key);
    }

    /// <summary>Calcola l'allineamento in byte per un tipo UDT (1, 2, 4 o 8).</summary>
    public static int UdtAligned(params int[] fieldSizes)
        => UdtUtilsNative.Aligned(fieldSizes, fieldSizes?.Length ?? 0);
}
