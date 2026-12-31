// FILE: CommonLib.ProgramBundleNative.cs
// Bridge P/Invoke al merge JSONC delle sezioni runtime di ProgramBundle
// (`gmb_settingsabi_build_runtime_settings`, lib `gmb_runtime_core`).
using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class ProgramBundleNative
{
    private const string Lib = "gmb_runtime_core";

    static ProgramBundleNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(ProgramBundleNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_build_runtime_settings", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr BuildRuntimeSettings(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? systemPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? appPath);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Free(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_read_string_array", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ReadStringArray([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? key, out IntPtr items, out int count);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_free_strings", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void FreeStrings(IntPtr items, int count);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_config_names", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int BundleConfigNames([MarshalAs(UnmanagedType.LPUTF8Str)] string? appPath,
        out IntPtr items, out int count);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_declared_names", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int BundleDeclaredNames([MarshalAs(UnmanagedType.LPUTF8Str)] string? appPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? key, out IntPtr items, out int count);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_copy_config", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CopyConfig([MarshalAs(UnmanagedType.LPUTF8Str)] string? appPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? sharedConfigDir,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? outputDir,
        out IntPtr written, out IntPtr missing);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_copy_declared", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CopyDeclared([MarshalAs(UnmanagedType.LPUTF8Str)] string? appPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? key,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? srcRoot,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? outputDir,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? kind,
        out IntPtr written, out IntPtr missing);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_copy_resources", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CopyResources([MarshalAs(UnmanagedType.LPUTF8Str)] string? sharedResourcesDir,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? outputDir, out IntPtr written);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_prepare_brains", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int PrepareBrains([MarshalAs(UnmanagedType.LPUTF8Str)] string? appPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? sharedConfigDir,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? outputDir,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? exePath,
        out IntPtr written, out IntPtr indexPath);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_ensure_fixtures", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int EnsureFixtures([MarshalAs(UnmanagedType.LPUTF8Str)] string? appPath);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_write_runtime_settings", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int WriteRuntimeSettings([MarshalAs(UnmanagedType.LPUTF8Str)] string? sharedConfigDir,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? appPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? outputDir);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_app_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_bundle_app_path([MarshalAs(UnmanagedType.LPUTF8Str)] string? basFile,
        byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_log_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_bundle_log_text(int kind, int count,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? a,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? b,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? c);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_is_manifest", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_bundle_is_manifest([MarshalAs(UnmanagedType.LPUTF8Str)] string? path);
    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_path_logs", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_bundle_path_logs(IntPtr lines);
    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_manifest_logs", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_bundle_manifest_logs(IntPtr lines);
    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_missing_config_logs", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_bundle_missing_config_logs(IntPtr names);
    [DllImport(Lib, EntryPoint = "gmb_settingsabi_bundle_declared_missing_logs", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_bundle_declared_missing_logs([MarshalAs(UnmanagedType.LPUTF8Str)] string? kind,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? srcRoot, IntPtr names);

    private static string TakeText(IntPtr p)
    {
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
    }

    internal static string PathLogs(IntPtr lines) => TakeText(p_bundle_path_logs(lines));
    internal static string ManifestLogs(IntPtr lines) => TakeText(p_bundle_manifest_logs(lines));
    internal static string MissingConfigLogs(IntPtr names) => TakeText(p_bundle_missing_config_logs(names));
    internal static string DeclaredMissingLogs(string kind, string srcRoot, IntPtr names)
        => TakeText(p_bundle_declared_missing_logs(kind, srcRoot, names));

    internal static string LogText(int kind, int count = 0, string? a = null, string? b = null, string? c = null)
    {
        var p = p_bundle_log_text(kind, count, a, b, c);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
    }

    internal static bool IsManifest(string? path) => p_bundle_is_manifest(path) != 0;

    internal static string BundleAppPath(string? basFile)
    {
        var buf = new byte[4096];
        if (p_bundle_app_path(basFile, buf, (nuint)buf.Length) == 0) return "";
        var len = Array.IndexOf(buf, (byte)0);
        if (len < 0) len = buf.Length;
        return System.Text.Encoding.UTF8.GetString(buf, 0, len);
    }
}
