// FILE: CommonLib.Screens.PaletteNative.cs
// Bridge P/Invoke al registro palette del runtime C condiviso (`gmb_palette.c`,
// esportato da `gmb_runtime_core`).

using System;
using System.Runtime.InteropServices;

namespace CommonLib.Screens;

internal static class PaletteNative
{
    private const string Lib = "gmb_runtime_core";

    static PaletteNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(PaletteNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_color_palette_name_status", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int NameStatus([MarshalAs(UnmanagedType.LPUTF8Str)] string? name);

    [DllImport(Lib, EntryPoint = "gmb_color_palette_register", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Register([MarshalAs(UnmanagedType.LPUTF8Str)] string name,
        byte[] rgb, int count);

    [DllImport(Lib, EntryPoint = "gmb_color_palette_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Count([MarshalAs(UnmanagedType.LPUTF8Str)] string name);

    [DllImport(Lib, EntryPoint = "gmb_color_palette_get", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Get([MarshalAs(UnmanagedType.LPUTF8Str)] string name,
        [Out] byte[] outRgb, int capColors);
}
