// FILE: CommonLib.SystemMemory.cs
// Memoria di sistema DISPONIBILE/RECLAMABILE e TOTALE: delegata al runtime C condiviso
// (`gmb_mem_available_bytes` / `gmb_mem_total_bytes` in `gmb_sysinfo.c`).

using System;

namespace CommonLib;

public static class SystemMemory
{
    /// <summary>Byte di RAM disponibili O RECLAMABILI (senza ricorrere allo swap). 0 se non determinabile.</summary>
    public static ulong AvailableReclaimableBytes()
    {
        try { return SystemMemoryNative.Available(); }
        catch { return 0; }
    }

    /// <summary>Byte di RAM fisica totale. 0 se non determinabile.</summary>
    public static ulong TotalBytes()
    {
        try { return SystemMemoryNative.Total(); }
        catch { return 0; }
    }
}
