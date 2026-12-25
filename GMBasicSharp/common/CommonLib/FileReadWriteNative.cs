// FILE: CommonLib.FileReadWriteNative.cs
// Bridge P/Invoke agli helper INI/JSONC del runtime C condiviso (`gmb_file.c`,
// esportati da `gmb_runtime_core`): ReadValue, ReadSection, ReadSectionObject,
// WriteValue, WriteSection. Qui solo marshalling e free dei buffer C.

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class FileReadWriteNative
{
    private const string Lib = "gmb_runtime_core";

    static FileReadWriteNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(FileReadWriteNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_ini_abi_read_value_status", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr ReadValue([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? section,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? key,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? defaultValue, out int status);

    [DllImport(Lib, EntryPoint = "gmb_ini_abi_read_section_status", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr ReadSection([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? section, out int count, out int status);

    [DllImport(Lib, EntryPoint = "gmb_ini_write_value", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void WriteValue([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? section,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? key,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? value);

    [DllImport(Lib, EntryPoint = "gmb_ini_abi_section_object_json_status", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SectionObjectJson([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? section, out IntPtr json, out int status);

    [DllImport(Lib, EntryPoint = "gmb_ini_abi_write_section", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int WriteSection([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? section, IntPtr keys, IntPtr values, int count);

    [StructLayout(LayoutKind.Sequential)]
    internal struct IniEntry
    {
        public int Kind;
        public long I;
        public double D;
        public IntPtr Key;
        public IntPtr S;
    }

    [DllImport(Lib, EntryPoint = "gmb_ini_abi_section_object_entries", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SectionObjectEntries([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? section,
        out IntPtr entries, out int count, out int status);

    [DllImport(Lib, EntryPoint = "gmb_ini_abi_free_entries", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void FreeEntries(IntPtr entries, int count);

    [DllImport(Lib, EntryPoint = "gmb_ini_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Free(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_ini_free_section", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void FreeSection(IntPtr lines, int count);

    [DllImport(Lib, EntryPoint = "gmb_ini_split_csv_line", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr SplitCsvLine([MarshalAs(UnmanagedType.LPUTF8Str)] string? line, out int count);

    [DllImport(Lib, EntryPoint = "gmb_ini_free_fields", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void FreeFields(IntPtr fields, int count);

    [DllImport(Lib, EntryPoint = "gmb_file_bom_kind", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_bom_kind(byte[]? data, nuint len, out nuint bomLen);

    [DllImport(Lib, EntryPoint = "gmb_file_split_lines_bytes", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_split_lines_bytes(byte[]? data, nuint len, int stripBom,
        out IntPtr items, out int count);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_free_list", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_free_list(IntPtr items, int count);

    internal static int BomKind(byte[] data, out int bomLen)
    {
        var rc = p_bom_kind(data, (nuint)data.Length, out var n);
        bomLen = checked((int)n);
        return rc;
    }

    internal static string[] SplitLinesBytes(byte[] data, int stripBom = 0)
    {
        var rc = p_split_lines_bytes(data, (nuint)data.Length, stripBom, out var items, out var count);
        if (rc == 0 || items == IntPtr.Zero || count <= 0)
        {
            if (items != IntPtr.Zero) p_free_list(items, count > 0 ? count : 0);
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
        finally { p_free_list(items, count); }
    }
}
