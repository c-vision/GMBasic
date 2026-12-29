// FILE: CommonLib.ArchiveNative.cs
// Bridge P/Invoke a download/estrazione archivi del runtime C condiviso
// (`gmb_archive.c` + `gmb_fetch.c`, esportati da `gmb_runtime_core`).

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class ArchiveNative
{
    private const string Lib = "gmb_runtime_core";

    static ArchiveNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(ArchiveNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate void ProgressFn(IntPtr user, long done, long total, double bytesPerSec, long etaSec);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate int CancelFn(IntPtr user);

    [DllImport(Lib, EntryPoint = "gmb_archive_download", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Download([MarshalAs(UnmanagedType.LPUTF8Str)] string url,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
        ProgressFn? progress, IntPtr progressUser,
        CancelFn? cancel, IntPtr cancelUser,
        [Out] byte[] error, nuint errorCap);

    [DllImport(Lib, EntryPoint = "gmb_archive_extract", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Extract([MarshalAs(UnmanagedType.LPUTF8Str)] string archivePath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string destDir);

    [DllImport(Lib, EntryPoint = "gmb_archive_verify_sha256", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int VerifySha256([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? expectedSha);

    [DllImport(Lib, EntryPoint = "gmb_archive_fetch", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Fetch([MarshalAs(UnmanagedType.LPUTF8Str)] string? url,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? destDir,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? expectedSha,
        ProgressFn? progress, IntPtr progressUser,
        CancelFn? cancel, IntPtr cancelUser,
        out long bytes, out IntPtr error);

    [DllImport(Lib, EntryPoint = "gmb_archive_free_str", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void FreeStr(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_archive_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind, [MarshalAs(UnmanagedType.LPUTF8Str)] string? arg);

    internal static string ErrorText(int kind, string? arg = null)
    {
        var p = p_error_text(kind, arg);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { FreeStr(p); }
    }
}
