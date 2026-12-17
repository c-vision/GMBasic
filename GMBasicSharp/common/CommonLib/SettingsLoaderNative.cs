// FILE: CommonLib.SettingsLoaderNative.cs
// Bridge P/Invoke a gmb_settingsabi_* del runtime C condiviso (`gmb_settings_abi.c`).
using System;
using System.Runtime.InteropServices;
using System.Text;

namespace CommonLib;

internal static class SettingsLoaderNative
{
    private const string Lib = "gmb_runtime_core";

    static SettingsLoaderNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(SettingsLoaderNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    private static string Utf8(byte[] buf)
    {
        var len = Array.IndexOf(buf, (byte)0);
        if (len < 0) len = buf.Length;
        return Encoding.UTF8.GetString(buf, 0, len);
    }

    private static string Read(Func<byte[], nuint, int> call)
    {
        var buf = new byte[4096];
        call(buf, (nuint)buf.Length);
        return Utf8(buf);
    }

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_project_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_project_dir([MarshalAs(UnmanagedType.LPUTF8Str)] string input, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_find_app", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_find_app([MarshalAs(UnmanagedType.LPUTF8Str)] string projectRoot, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_locate_system", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_locate_system([MarshalAs(UnmanagedType.LPUTF8Str)] string projectRoot,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? explicitPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? appBase, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_resolve_palette", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ResolvePalette([MarshalAs(UnmanagedType.LPUTF8Str)] string? name, int hasInline,
        byte[]? inlineRgb, int inlineCount, out IntPtr outRgb, out int outCount);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Free(IntPtr p);

    internal static string ProjectDir(string input) => Read((b, c) => { p_project_dir(input, b, c); return 0; });
    internal static string FindApp(string projectRoot) => Read((b, c) => { p_find_app(projectRoot, b, c); return 0; });
    internal static string LocateSystem(string projectRoot, string? explicitPath, string? appBase)
        => Read((b, c) => p_locate_system(projectRoot, explicitPath, appBase, b, c));
}
