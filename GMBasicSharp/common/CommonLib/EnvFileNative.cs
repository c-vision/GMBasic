// FILE: CommonLib.EnvFileNative.cs
// Bridge P/Invoke a gmb_envfile_* del runtime C condiviso (`gmb_envfile_abi.c`).
// Parsing dotenv e aggiornamento del file vivono in C; qui resta solo il mapping
// verso Environment (stato host del processo C#).

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class EnvFileNative
{
    private const string Lib = "gmb_runtime_core";

    [StructLayout(LayoutKind.Sequential)]
    internal struct CPair
    {
        public IntPtr key;
        public IntPtr value;
    }

    static EnvFileNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(EnvFileNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_envfile_parse_file", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ParseFile([MarshalAs(UnmanagedType.LPUTF8Str)] string path, out IntPtr pairs, out int count);

    [DllImport(Lib, EntryPoint = "gmb_envfile_free_pairs", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void FreePairs(IntPtr pairs, int count);

    [DllImport(Lib, EntryPoint = "gmb_envfile_key_status", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int KeyStatus([MarshalAs(UnmanagedType.LPUTF8Str)] string? key);

    [DllImport(Lib, EntryPoint = "gmb_envfile_set_value", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SetValue([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string key, [MarshalAs(UnmanagedType.LPUTF8Str)] string value);

    internal static List<(string Key, string Value)> Parse(string path)
    {
        var result = new List<(string, string)>();
        if (ParseFile(path, out var ptr, out var count) != 0 || ptr == IntPtr.Zero) return result;
        try
        {
            var size = Marshal.SizeOf<CPair>();
            for (var i = 0; i < count; i++)
            {
                var pair = Marshal.PtrToStructure<CPair>(ptr + i * size);
                var key = Marshal.PtrToStringUTF8(pair.key) ?? string.Empty;
                var value = Marshal.PtrToStringUTF8(pair.value) ?? string.Empty;
                result.Add((key, value));
            }
        }
        finally { FreePairs(ptr, count); }
        return result;
    }
}
