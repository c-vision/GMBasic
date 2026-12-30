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

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_register_palette_status", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int RegisterPaletteStatus([MarshalAs(UnmanagedType.LPUTF8Str)] string? name,
        byte[]? rgb, int count, int hasData);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_custom_palette_warning", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_custom_palette_warning([MarshalAs(UnmanagedType.LPUTF8Str)] string? name,
        byte[]? rgb, int count, int hasData);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_palette_resolve_warning", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_palette_resolve_warning(int status,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? name);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Free(IntPtr p);
    [DllImport(Lib, EntryPoint = "gmb_settingsabi_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind);

    internal static string ErrorText(int kind) => Take(p_error_text(kind)) ?? string.Empty;

    private static string? Take(IntPtr p)
    {
        if (p == IntPtr.Zero) return null;
        try { return Marshal.PtrToStringUTF8(p); }
        finally { Free(p); }
    }

    internal static string? CustomPaletteWarning(string? name, byte[]? rgb, int count, int hasData)
        => Take(p_custom_palette_warning(name, rgb, count, hasData));

    internal static string? PaletteResolveWarning(int status, string? name)
        => Take(p_palette_resolve_warning(status, name));

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_system_read_warning", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_system_read_warning([MarshalAs(UnmanagedType.LPUTF8Str)] string? message);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_app_read_warning", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_app_read_warning([MarshalAs(UnmanagedType.LPUTF8Str)] string? message);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_palette_converter_warning", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_palette_converter_warning(int kind,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? name);

    internal static string? SystemReadWarning(string? message) => Take(p_system_read_warning(message));
    internal static string? AppReadWarning(string? message) => Take(p_app_read_warning(message));
    internal static string? PaletteConverterWarning(int kind, string? name)
        => Take(p_palette_converter_warning(kind, name));

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_flags_line", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_flags_line([MarshalAs(UnmanagedType.LPUTF8Str)] string? joined, int count);

    internal static string FlagsLine(string? joined, int count)
        => Take(p_flags_line(joined, count)) ?? string.Empty;

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_compiler_apply", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_compiler_apply(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? baseCc,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? baseCflags,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? baseLdflags,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? baseDefines,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? baseSearch,
        int hasOverride,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? overCc,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? overCflags,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? overLdflags,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? overDefines,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? overSearch,
        out IntPtr outCc, out IntPtr outCflags, out IntPtr outLdflags,
        out IntPtr outDefines, out IntPtr outSearch);

    internal static (string Cc, string[] CFlags, string[] LdFlags, string[] Defines, string[] SearchFolders)
        CompilerApply(string? baseCc, string? baseCflags, string? baseLdflags, string? baseDefines, string? baseSearch,
            int hasOverride, string? overCc, string? overCflags, string? overLdflags, string? overDefines,
            string? overSearch)
    {
        if (p_compiler_apply(baseCc, baseCflags, baseLdflags, baseDefines, baseSearch, hasOverride,
                overCc, overCflags, overLdflags, overDefines, overSearch,
                out var cc, out var cf, out var lf, out var df, out var sf) != 0)
            throw new InvalidOperationException(ErrorText(1));
        try
        {
            static string Take(IntPtr p) => p == IntPtr.Zero ? "" : Marshal.PtrToStringUTF8(p) ?? "";
            static string[] Split(string s) => s.Length == 0 ? [] : s.Split('\n');
            return (Take(cc), Split(Take(cf)), Split(Take(lf)), Split(Take(df)), Split(Take(sf)));
        }
        finally
        {
            if (cc != IntPtr.Zero) Free(cc);
            if (cf != IntPtr.Zero) Free(cf);
            if (lf != IntPtr.Zero) Free(lf);
            if (df != IntPtr.Zero) Free(df);
            if (sf != IntPtr.Zero) Free(sf);
        }
    }

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_distinct_list", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_distinct_list(IntPtr[] items, int count, out IntPtr outItems, out int outCount);

    [DllImport(Lib, EntryPoint = "gmb_settingsabi_free_strings", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_free_strings(IntPtr items, int count);

    internal static string[] DistinctList(IReadOnlyList<string>? values)
    {
        if (values is null || values.Count == 0) return [];
        var n = values.Count;
        var ptrs = new IntPtr[n];
        try
        {
            for (var i = 0; i < n; i++)
                ptrs[i] = Marshal.StringToCoTaskMemUTF8(values[i] ?? "");
            if (p_distinct_list(ptrs, n, out var outItems, out var outCount) == 0
                || outItems == IntPtr.Zero || outCount <= 0)
            {
                if (outItems != IntPtr.Zero || outCount > 0)
                    p_free_strings(outItems, outCount > 0 ? outCount : 0);
                return [];
            }
            try
            {
                var result = new string[outCount];
                for (var i = 0; i < outCount; i++)
                {
                    var p = Marshal.ReadIntPtr(outItems, i * IntPtr.Size);
                    result[i] = p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
                }
                return result;
            }
            finally { p_free_strings(outItems, outCount); }
        }
        finally
        {
            for (var i = 0; i < n; i++)
                if (ptrs[i] != IntPtr.Zero) Marshal.FreeCoTaskMem(ptrs[i]);
        }
    }

    internal static string ProjectDir(string input) => Read((b, c) => { p_project_dir(input, b, c); return 0; });
    internal static string FindApp(string projectRoot) => Read((b, c) => { p_find_app(projectRoot, b, c); return 0; });
    internal static string LocateSystem(string projectRoot, string? explicitPath, string? appBase)
        => Read((b, c) => p_locate_system(projectRoot, explicitPath, appBase, b, c));
}
