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

    [DllImport(Lib, EntryPoint = "gmb_color_palette_flatten_rows", CallingConvention = CallingConvention.Cdecl)]
    private static extern void FlattenRowsRaw([In] IntPtr[]? rows, [In] int[]? lens, int count,
        [Out] byte[] outFlat);

    [DllImport(Lib, EntryPoint = "gmb_color_palette_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind, [MarshalAs(UnmanagedType.LPUTF8Str)] string? name);
    [DllImport(Lib, EntryPoint = "gmb_color_palette_error_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_error_free(IntPtr p);

    internal static string ErrorText(int kind, string? name = null)
    {
        var p = p_error_text(kind, name);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_error_free(p); }
    }

    internal static byte[] FlattenRows(byte[][]? rows)
    {
        var count = rows?.Length ?? 0;
        var flat = new byte[count * 3];
        if (count == 0) return flat;
        var ptrs = new IntPtr[count];
        var lens = new int[count];
        var handles = new GCHandle[count];
        try
        {
            for (var i = 0; i < count; i++)
            {
                var c = rows![i];
                if (c is null || c.Length == 0) continue;
                handles[i] = GCHandle.Alloc(c, GCHandleType.Pinned);
                ptrs[i] = handles[i].AddrOfPinnedObject();
                lens[i] = c.Length;
            }
            FlattenRowsRaw(ptrs, lens, count, flat);
            return flat;
        }
        finally
        {
            for (var i = 0; i < count; i++)
                if (handles[i].IsAllocated) handles[i].Free();
        }
    }
}
