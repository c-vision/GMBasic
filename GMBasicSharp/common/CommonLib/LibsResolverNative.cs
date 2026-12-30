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

    [DllImport(Lib, EntryPoint = "gmb_libs_group_files", CallingConvention = CallingConvention.Cdecl)]
    private static extern int GroupFilesRaw(IntPtr names, IntPtr groups, int count,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? group, out IntPtr items, out int outCount);

    [DllImport(Lib, EntryPoint = "gmb_libs_free_strings", CallingConvention = CallingConvention.Cdecl)]
    private static extern void FreeStringsList(IntPtr items, int count);

    [DllImport(Lib, EntryPoint = "gmb_libs_groups_summary", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr GroupsSummaryRaw(IntPtr groups, long[] sizes, int count);

    [DllImport(Lib, EntryPoint = "gmb_libs_status_scan_filtered", CallingConvention = CallingConvention.Cdecl)]
    private static extern int StatusScanRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string rid,
        IntPtr names, IntPtr groups, IntPtr shas, int count,
        IntPtr wantedGroups, int wantedCount, int hasFilter,
        out IntPtr outNames, out IntPtr outStatuses, out int outCount);

    [DllImport(Lib, EntryPoint = "gmb_libs_free_ints", CallingConvention = CallingConvention.Cdecl)]
    private static extern void FreeInts(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_libs_distinct_names", CallingConvention = CallingConvention.Cdecl)]
    private static extern int DistinctNamesRaw(IntPtr names, int count, out IntPtr outItems, out int outCount);

    [DllImport(Lib, EntryPoint = "gmb_libs_partition_missing", CallingConvention = CallingConvention.Cdecl)]
    private static extern int PartitionMissingRaw(IntPtr names, IntPtr groups, int[] hasUrl, int count,
        out IntPtr outGroups, out IntPtr outDirect, out IntPtr outArchived, out IntPtr outOrdered,
        out int outGroupCount, out int outNameCount);

    [DllImport(Lib, EntryPoint = "gmb_libs_base_groups_for_manifest", CallingConvention = CallingConvention.Cdecl)]
    private static extern int BaseGroupsRaw(IntPtr groups, int count,
        out IntPtr outItems, out int outCount);

    [DllImport(Lib, EntryPoint = "gmb_libs_manifest_candidates", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ManifestCandidatesRaw(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? sharedConfigDir,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? appBase,
        out IntPtr items, out int count);

    [DllImport(Lib, EntryPoint = "gmb_libs_format_size", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr FormatSizeRaw(long bytes,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? decimalSep);

    [DllImport(Lib, EntryPoint = "gmb_libs_message_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr MessageTextRaw(int kind, int n, int n2,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? a,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? b,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? c,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? d);

    [DllImport(Lib, EntryPoint = "gmb_libs_missing_files", CallingConvention = CallingConvention.Cdecl)]
    private static extern int MissingFilesRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string rid,
        IntPtr names, IntPtr shas, int count, out IntPtr outItems, out int outCount);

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

    internal static string MessageText(int kind, int n = 0, int n2 = 0,
        string? a = null, string? b = null, string? c = null, string? d = null)
    {
        var p = MessageTextRaw(kind, n, n2, a, b, c, d);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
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

    private static IntPtr[] MarshalStrings(string?[] values, out IntPtr array)
    {
        var ptrs = new IntPtr[values.Length];
        array = IntPtr.Zero;
        if (values.Length == 0) return ptrs;
        array = Marshal.AllocHGlobal(IntPtr.Size * values.Length);
        for (var i = 0; i < values.Length; i++)
        {
            ptrs[i] = Marshal.StringToCoTaskMemUTF8(values[i] ?? string.Empty);
            Marshal.WriteIntPtr(array, i * IntPtr.Size, ptrs[i]);
        }
        return ptrs;
    }

    private static void FreeMarshalledStrings(IntPtr[] ptrs, IntPtr array)
    {
        for (var i = 0; i < ptrs.Length; i++)
            if (ptrs[i] != IntPtr.Zero) Marshal.FreeCoTaskMem(ptrs[i]);
        if (array != IntPtr.Zero) Marshal.FreeHGlobal(array);
    }

    internal static string[] GroupFiles(string[] names, string[] groups, string? group)
    {
        var namePtrs = MarshalStrings(names, out var nameArr);
        var groupPtrs = MarshalStrings(groups, out var groupArr);
        try
        {
            if (GroupFilesRaw(nameArr, groupArr, names.Length, group, out var items, out var count) == 0
                || items == IntPtr.Zero || count <= 0)
            {
                if (items != IntPtr.Zero) FreeStringsList(items, count > 0 ? count : 0);
                return [];
            }
            try
            {
                var result = new string[count];
                for (var i = 0; i < count; i++)
                {
                    var p = Marshal.ReadIntPtr(items, i * IntPtr.Size);
                    result[i] = p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
                }
                return result;
            }
            finally { FreeStringsList(items, count); }
        }
        finally
        {
            FreeMarshalledStrings(namePtrs, nameArr);
            FreeMarshalledStrings(groupPtrs, groupArr);
        }
    }

    internal static string GroupsSummary(string[] groups, long[] sizes)
    {
        var ptrs = MarshalStrings(groups, out var arr);
        try
        {
            var p = GroupsSummaryRaw(arr, sizes, groups.Length);
            if (p == IntPtr.Zero) return string.Empty;
            try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
            finally { Free(p); }
        }
        finally { FreeMarshalledStrings(ptrs, arr); }
    }

    private static string[] ReadStrings(IntPtr items, int count)
    {
        var result = new string[count];
        for (var i = 0; i < count; i++)
        {
            var p = Marshal.ReadIntPtr(items, i * IntPtr.Size);
            result[i] = p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
        }
        return result;
    }

    private static int[] ReadInts(IntPtr items, int count)
    {
        var result = new int[count];
        for (var i = 0; i < count; i++) result[i] = Marshal.ReadInt32(items, i * sizeof(int));
        return result;
    }

    internal static string FormatSize(long bytes, string? decimalSep)
    {
        var p = FormatSizeRaw(bytes, decimalSep);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
    }

    internal static string[] ManifestCandidates(string? sharedConfigDir, string? appBase)
    {
        if (ManifestCandidatesRaw(sharedConfigDir, appBase, out var items, out var count) == 0
            || items == IntPtr.Zero || count <= 0)
        {
            if (items != IntPtr.Zero) FreeStringsList(items, count > 0 ? count : 0);
            return [];
        }
        try { return ReadStrings(items, count); }
        finally { FreeStringsList(items, count); }
    }

    internal static string[] BaseGroups(string[] groups)
    {
        var ptrs = MarshalStrings(groups, out var arr);
        try
        {
            if (BaseGroupsRaw(arr, groups.Length, out var items, out var count) == 0
                || items == IntPtr.Zero || count <= 0)
            {
                if (items != IntPtr.Zero) FreeStringsList(items, count > 0 ? count : 0);
                return [];
            }
            try { return ReadStrings(items, count); }
            finally { FreeStringsList(items, count); }
        }
        finally { FreeMarshalledStrings(ptrs, arr); }
    }

    internal static string[] MissingFiles(string rid, string[] names, string?[] shas)
    {
        var namePtrs = MarshalStrings(names, out var nameArr);
        var shaPtrs = MarshalStrings(shas, out var shaArr);
        try
        {
            if (MissingFilesRaw(rid, nameArr, shaArr, names.Length, out var items, out var count) == 0
                || items == IntPtr.Zero || count <= 0)
            {
                if (items != IntPtr.Zero) FreeStringsList(items, count > 0 ? count : 0);
                return [];
            }
            try { return ReadStrings(items, count); }
            finally { FreeStringsList(items, count); }
        }
        finally
        {
            FreeMarshalledStrings(namePtrs, nameArr);
            FreeMarshalledStrings(shaPtrs, shaArr);
        }
    }

    internal static string[] DistinctNames(string[] names)
    {
        var ptrs = MarshalStrings(names, out var arr);
        try
        {
            if (DistinctNamesRaw(arr, names.Length, out var items, out var count) == 0
                || items == IntPtr.Zero || count <= 0)
            {
                if (items != IntPtr.Zero) FreeStringsList(items, count > 0 ? count : 0);
                return [];
            }
            try { return ReadStrings(items, count); }
            finally { FreeStringsList(items, count); }
        }
        finally { FreeMarshalledStrings(ptrs, arr); }
    }

    internal static (string[] Groups, int[] DirectCounts, int[] ArchivedCounts, string[] OrderedNames)
        PartitionMissing(string[] names, string[] groups, int[] hasUrl)
    {
        var namePtrs = MarshalStrings(names, out var nameArr);
        var groupPtrs = MarshalStrings(groups, out var groupArr);
        try
        {
            var groupCount = 0;
            var nameCount = 0;
            if (PartitionMissingRaw(nameArr, groupArr, hasUrl, names.Length,
                    out var outGroups, out var outDirect, out var outArchived, out var outOrdered,
                    out groupCount, out nameCount) == 0)
            {
                if (outGroups != IntPtr.Zero) FreeStringsList(outGroups, groupCount > 0 ? groupCount : 0);
                if (outDirect != IntPtr.Zero) FreeInts(outDirect);
                if (outArchived != IntPtr.Zero) FreeInts(outArchived);
                if (outOrdered != IntPtr.Zero) FreeStringsList(outOrdered, nameCount > 0 ? nameCount : 0);
                return ([], [], [], []);
            }
            try
            {
                var gs = outGroups == IntPtr.Zero || groupCount <= 0 ? [] : ReadStrings(outGroups, groupCount);
                var ordered = outOrdered == IntPtr.Zero || nameCount <= 0 ? [] : ReadStrings(outOrdered, nameCount);
                var dc = outDirect == IntPtr.Zero || groupCount <= 0 ? [] : ReadInts(outDirect, groupCount);
                var ac = outArchived == IntPtr.Zero || groupCount <= 0 ? [] : ReadInts(outArchived, groupCount);
                return (gs, dc, ac, ordered);
            }
            finally
            {
                if (outGroups != IntPtr.Zero) FreeStringsList(outGroups, groupCount > 0 ? groupCount : 0);
                if (outDirect != IntPtr.Zero) FreeInts(outDirect);
                if (outArchived != IntPtr.Zero) FreeInts(outArchived);
                if (outOrdered != IntPtr.Zero) FreeStringsList(outOrdered, nameCount > 0 ? nameCount : 0);
            }
        }
        finally
        {
            FreeMarshalledStrings(namePtrs, nameArr);
            FreeMarshalledStrings(groupPtrs, groupArr);
        }
    }

    internal static (string[] Names, int[] Statuses) ScanStatus(string rid, string[] names,
        string[] groups, string?[] shas, string[]? wantedGroups)
    {
        var namePtrs = MarshalStrings(names, out var nameArr);
        var groupPtrs = MarshalStrings(groups, out var groupArr);
        var shaPtrs = MarshalStrings(shas, out var shaArr);
        IntPtr[] wantPtrs = [];
        var wantArr = IntPtr.Zero;
        if (wantedGroups is not null) wantPtrs = MarshalStrings(wantedGroups, out wantArr);
        try
        {
            var hasFilter = wantedGroups is null ? 0 : 1;
            var wantedCount = wantedGroups?.Length ?? 0;
            if (StatusScanRaw(rid, nameArr, groupArr, shaArr, names.Length,
                    wantArr, wantedCount, hasFilter, out var outNames, out var outStatuses, out var outCount) == 0)
            {
                if (outNames != IntPtr.Zero) FreeStringsList(outNames, outCount > 0 ? outCount : 0);
                if (outStatuses != IntPtr.Zero) FreeInts(outStatuses);
                return ([], []);
            }
            try
            {
                var resultNames = new string[outCount];
                var resultStatuses = new int[outCount];
                for (var i = 0; i < outCount; i++)
                {
                    var p = Marshal.ReadIntPtr(outNames, i * IntPtr.Size);
                    resultNames[i] = p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
                    resultStatuses[i] = Marshal.ReadInt32(outStatuses, i * sizeof(int));
                }
                return (resultNames, resultStatuses);
            }
            finally
            {
                if (outNames != IntPtr.Zero) FreeStringsList(outNames, outCount);
                if (outStatuses != IntPtr.Zero) FreeInts(outStatuses);
            }
        }
        finally
        {
            FreeMarshalledStrings(namePtrs, nameArr);
            FreeMarshalledStrings(groupPtrs, groupArr);
            FreeMarshalledStrings(shaPtrs, shaArr);
            if (wantedGroups is not null) FreeMarshalledStrings(wantPtrs, wantArr);
        }
    }
}
