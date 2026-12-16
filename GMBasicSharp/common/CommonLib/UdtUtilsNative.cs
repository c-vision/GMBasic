// FILE: CommonLib.UdtUtilsNative.cs
// Bridge P/Invoke a UdtUtils del runtime C condiviso (`gmb_udt_abi.c` in
// `gmb_runtime_core`): registro handle VARPTR e allineamento UDT.

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class UdtUtilsNative
{
    private const string Lib = "gmb_runtime_core";

    static UdtUtilsNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(UdtUtilsNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_udt_varptr", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long VarPtr(long key);

    [DllImport(Lib, EntryPoint = "gmb_udt_aligned", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Aligned([In] int[]? sizes, int count);
}
