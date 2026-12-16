// FILE: CommonLib.Http.BspNative.cs
// Bridge P/Invoke al compilatore BSP completo del runtime C condiviso (`gmb_bsp_page.c`,
// esportato da `gmb_runtime_core`).

using System;
using System.Runtime.InteropServices;

namespace CommonLib.Http;

internal static class BspNative
{
    private const string Lib = "gmb_runtime_core";

    static BspNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(BspNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_bsp_compile_page", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CompilePage([MarshalAs(UnmanagedType.LPUTF8Str)] string? src,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? pagePath, int emitPreamble, out IntPtr outBas);
}
