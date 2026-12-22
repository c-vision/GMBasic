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

    [DllImport(Lib, EntryPoint = "gmb_bsp_rc_put_ttl", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_put_ttl([MarshalAs(UnmanagedType.LPUTF8Str)] string key, byte[] data, nuint len, int ttlMs);

    [DllImport(Lib, EntryPoint = "gmb_bsp_rc_get", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_get([MarshalAs(UnmanagedType.LPUTF8Str)] string key, int ttlMs,
        out IntPtr data, out nuint len);

    [DllImport(Lib, EntryPoint = "gmb_bsp_rc_invalidate", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_invalidate([MarshalAs(UnmanagedType.LPUTF8Str)] string prefix);

    [DllImport(Lib, EntryPoint = "gmb_bsp_rc_clear", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_clear();

    [DllImport(Lib, EntryPoint = "gmb_bsp_rc_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_free(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_bsp_rc_page_fresh", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_page_fresh([MarshalAs(UnmanagedType.LPUTF8Str)] string path, long sourceTicks,
        [In, MarshalAs(UnmanagedType.LPArray, SizeParamIndex = 3)] IntPtr[]? deps, int ndeps);

    [DllImport(Lib, EntryPoint = "gmb_bsp_rc_source_ticks_now", CallingConvention = CallingConvention.Cdecl)]
    private static extern long p_source_ticks_now([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        [In, MarshalAs(UnmanagedType.LPArray, SizeParamIndex = 2)] IntPtr[]? deps, int ndeps);

    internal static long SourceTicks(string path, string[]? deps)
    {
        if (deps is null || deps.Length == 0)
            return p_source_ticks_now(path, null, 0);
        var ptrs = new IntPtr[deps.Length];
        try
        {
            for (var i = 0; i < deps.Length; i++)
                if (!string.IsNullOrEmpty(deps[i]))
                    ptrs[i] = Marshal.StringToCoTaskMemUTF8(deps[i]);
            return p_source_ticks_now(path, ptrs, ptrs.Length);
        }
        finally
        {
            for (var i = 0; i < ptrs.Length; i++)
                if (ptrs[i] != IntPtr.Zero) Marshal.FreeCoTaskMem(ptrs[i]);
        }
    }

    internal static bool PageFresh(string path, long sourceTicks, string[]? deps)
    {
        if (deps is null || deps.Length == 0)
            return p_page_fresh(path, sourceTicks, null, 0) != 0;
        var ptrs = new IntPtr[deps.Length];
        try
        {
            for (var i = 0; i < deps.Length; i++)
                if (!string.IsNullOrEmpty(deps[i]))
                    ptrs[i] = Marshal.StringToCoTaskMemUTF8(deps[i]);
            return p_page_fresh(path, sourceTicks, ptrs, ptrs.Length) != 0;
        }
        finally
        {
            for (var i = 0; i < ptrs.Length; i++)
                if (ptrs[i] != IntPtr.Zero) Marshal.FreeCoTaskMem(ptrs[i]);
        }
    }

    internal static void RenderPut(string key, byte[] data, int ttlMs)
        => p_put_ttl(key, data, (nuint)data.Length, ttlMs);

    internal static byte[]? RenderGet(string key, int ttlMs)
    {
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

    [DllImport(Lib, EntryPoint = "gmb_bsp_engine_pages_set", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_engine_pages_set([MarshalAs(UnmanagedType.LPUTF8Str)] string? csv);

    [DllImport(Lib, EntryPoint = "gmb_bsp_engine_use_with_pref", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_engine_use_with_pref(int preferC,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? pageFilePath);

    internal static void SetEngineCPages(string? list) => p_engine_pages_set(list);
    internal static bool UseCEngine(string? pageFilePath, bool preferC)
        => p_engine_use_with_pref(preferC ? 1 : 0, pageFilePath) != 0;
}
