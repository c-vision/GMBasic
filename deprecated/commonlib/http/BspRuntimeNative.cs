// FILE: CommonLib.Http.BspRuntimeNative.cs
// Bridge P/Invoke alla cache di resa BSP del runtime C condiviso (`gmb_bsp_cache_abi.c`).
using System;
using System.Runtime.InteropServices;

namespace CommonLib.Http;

internal static class BspRuntimeNative
{
    private const string Lib = "gmb_runtime_core";

    static BspRuntimeNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(BspRuntimeNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_bsp_rc_put", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_put([MarshalAs(UnmanagedType.LPUTF8Str)] string key, byte[] data, nuint len);

    [DllImport(Lib, EntryPoint = "gmb_bsp_rc_get", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_get([MarshalAs(UnmanagedType.LPUTF8Str)] string key, int ttlMs,
        out IntPtr data, out nuint len);

    [DllImport(Lib, EntryPoint = "gmb_bsp_rc_invalidate", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_invalidate([MarshalAs(UnmanagedType.LPUTF8Str)] string prefix);

    [DllImport(Lib, EntryPoint = "gmb_bsp_rc_clear", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_clear();

    [DllImport(Lib, EntryPoint = "gmb_bsp_rc_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_free(IntPtr p);

    internal static void RenderPut(string key, byte[] data)
        => p_put(key, data, (nuint)data.Length);

    internal static byte[]? RenderGet(string key, int ttlMs)
    {
        if (ttlMs <= 0) return null;
        if (p_get(key, ttlMs, out var ptr, out var len) == 0 || ptr == IntPtr.Zero) return null;
        try
        {
            var n = checked((int)len);
            if (n <= 0) return Array.Empty<byte>();
            var result = new byte[n];
            Marshal.Copy(ptr, result, 0, n);
            return result;
        }
        finally { p_free(ptr); }
    }

    internal static void RenderInvalidate(string prefix) => p_invalidate(prefix);
    internal static void RenderClear() => p_clear();
}
