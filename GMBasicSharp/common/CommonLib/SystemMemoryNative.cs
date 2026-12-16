// FILE: CommonLib.SystemMemoryNative.cs
// Bridge P/Invoke alle query di memoria del runtime C condiviso (`gmb_sysinfo.c`,
// esportato da `gmb_runtime_core`).

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class SystemMemoryNative
{
    private const string Lib = "gmb_runtime_core";

    static SystemMemoryNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(SystemMemoryNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_mem_available_bytes", CallingConvention = CallingConvention.Cdecl)]
    internal static extern ulong Available();

    [DllImport(Lib, EntryPoint = "gmb_mem_total_bytes", CallingConvention = CallingConvention.Cdecl)]
    internal static extern ulong Total();
}
