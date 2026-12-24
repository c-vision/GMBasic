// FILE: CommonLib.Http.SessionStoreNative.cs
// Bridge P/Invoke allo store sessioni HTTP del runtime C condiviso (`gmb_http_session.c`,
// esportato da `gmb_runtime_core`).

using System;
using System.Runtime.InteropServices;

namespace CommonLib.Http;

internal static class SessionStoreNative
{
    private const string Lib = "gmb_runtime_core";

    static SessionStoreNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(SessionStoreNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_new_with_default", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr NewWithDefault(long timeoutMs, int hasTimeout);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Free(IntPtr store);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Count(IntPtr store);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_get", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Get(IntPtr store, [MarshalAs(UnmanagedType.LPUTF8Str)] string? sessionId);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Create(IntPtr store, [Out] byte[] idOut, [Out] byte[] cookieOut);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_get_or_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GetOrCreate(IntPtr store,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? cookieHeader,
        [Out] byte[] idOut, [Out] byte[] cookieOut, out int created);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_destroy", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Destroy(IntPtr store, [MarshalAs(UnmanagedType.LPUTF8Str)] string? sessionId);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_cleanup", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Cleanup(IntPtr store);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_cleanup_removed", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CleanupRemoved(IntPtr store, out IntPtr ids, out int count);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_cleanup_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void CleanupFree(IntPtr ids, int count);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_has", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Has(IntPtr store, [MarshalAs(UnmanagedType.LPUTF8Str)] string? sessionId);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_load", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Load(IntPtr store, [MarshalAs(UnmanagedType.LPUTF8Str)] string? sessionId,
        long lastAccessUnixMs);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_snapshot", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Snapshot(IntPtr store, out IntPtr ids, out IntPtr lastMs, out int count);

    [DllImport(Lib, EntryPoint = "gmb_http_session_store_snapshot_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void SnapshotFree(IntPtr ids, IntPtr lastMs, int count);

    [DllImport(Lib, EntryPoint = "gmb_http_session_filetime_to_unix_ms", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long FileTimeToUnixMs(long filetimeTicks);

    [DllImport(Lib, EntryPoint = "gmb_http_session_unix_ms_to_filetime", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long UnixMsToFileTime(long unixMs);
}
