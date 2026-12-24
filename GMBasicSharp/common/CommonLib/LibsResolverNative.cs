// FILE: CommonLib.LibsResolverNative.cs
// Bridge P/Invoke a gmb_libs_* del runtime C condiviso (`gmb_libs_abi.c`):
// estrazione entry ZIP e alias del linker.
using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class LibsResolverNative
{
    private const string Lib = "gmb_runtime_core";

    static LibsResolverNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(LibsResolverNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_libs_extract_entry", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ExtractEntry([MarshalAs(UnmanagedType.LPUTF8Str)] string archive,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string name,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string extractRoot,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string dest);

    [DllImport(Lib, EntryPoint = "gmb_libs_ensure_alias", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int EnsureAlias([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "gmb_libs_legacy_dirs_joined", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr LegacyDirsJoinedRaw(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string rid,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? appBase);

    [DllImport(Lib, EntryPoint = "gmb_libs_import_legacy", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ImportLegacyRaw(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string rid,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string fileName,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string dest,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? appBase,
        [Out] byte[] outSrc, nuint srcCap,
        [Out] byte[] outTried, nuint triedCap);

    [DllImport(Lib, EntryPoint = "gmb_libs_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void Free(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_libs_cache_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CachePathRaw(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string rid,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string name,
        [Out] byte[] outBuf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_libs_file_status", CallingConvention = CallingConvention.Cdecl)]
    private static extern int FileStatusRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? sha256);

    [DllImport(Lib, EntryPoint = "gmb_libs_manifest_local_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ManifestLocalPathRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? sharedConfigDir,
        [Out] byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_libs_manifest_shipped_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ManifestShippedPathRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? appBase,
        [Out] byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_libs_manifest_cache_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ManifestCachePathRaw([Out] byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_libs_downloads_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int DownloadsDirRaw([Out] byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_libs_download_archive_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern int DownloadArchivePathRaw(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string group,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? archive,
        [Out] byte[] buf, nuint cap);

    private static string ReadPath(Func<byte[], nuint, int> call)
    {
        var buf = new byte[4096];
        return call(buf, (nuint)buf.Length) != 0 ? ReadZ(buf) : string.Empty;
    }

    private static string ReadZ(byte[] buf)
    {
        var len = Array.IndexOf(buf, (byte)0);
        if (len < 0) len = buf.Length;
        return System.Text.Encoding.UTF8.GetString(buf, 0, len);
    }

    internal static string[] LegacyDirs(string rid, string appBase)
    {
        var p = LegacyDirsJoinedRaw(rid, appBase);
        if (p == IntPtr.Zero) return [];
        try
        {
            var joined = Marshal.PtrToStringUTF8(p) ?? string.Empty;
            return StringUtilsNative.SplitTokens(joined, "\n");
        }
        finally { Free(p); }
    }

    internal static (int Status, string Source, string Tried) ImportLegacy(
        string rid, string fileName, string dest, string appBase)
    {
        var src = new byte[4096];
        var tried = new byte[16384];
        var rc = ImportLegacyRaw(rid, fileName, dest, appBase,
            src, (nuint)src.Length, tried, (nuint)tried.Length);
        return (rc, ReadZ(src), ReadZ(tried));
    }

    internal static string? CachePath(string rid, string name)
    {
        var buf = new byte[4096];
        return CachePathRaw(rid, name, buf, (nuint)buf.Length) != 0 ? ReadZ(buf) : null;
    }

    internal static int FileStatus(string path, string? sha256)
        => FileStatusRaw(path, sha256);

    internal static string ManifestLocalPath(string? sharedConfigDir)
        => ReadPath((b, c) => ManifestLocalPathRaw(sharedConfigDir, b, c));
    internal static string ManifestShippedPath(string? appBase)
        => ReadPath((b, c) => ManifestShippedPathRaw(appBase, b, c));
    internal static string ManifestCachePath()
        => ReadPath((b, c) => ManifestCachePathRaw(b, c));
    internal static string DownloadsDir()
        => ReadPath((b, c) => DownloadsDirRaw(b, c));
    internal static string DownloadArchivePath(string group, string? archive)
        => ReadPath((b, c) => DownloadArchivePathRaw(group, archive, b, c));
}
