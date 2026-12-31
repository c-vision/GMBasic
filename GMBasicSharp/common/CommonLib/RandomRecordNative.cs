// FILE: CommonLib.RandomRecordNative.cs
// Bridge P/Invoke al codec RECORD del runtime C condiviso (`gmb_record.c`,
// esportato da `gmb_runtime_core`). Il layout canonico e l'encode/decode vivono in C.

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class RandomRecordNative
{
    private const string Lib = "gmb_runtime_core";

    static RandomRecordNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(RandomRecordNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct RecValue
    {
        public double D;
        public long I;
        public IntPtr S;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct RecOut
    {
        public int Kind;
        public double D;
        public long I;
        public IntPtr S;
    }

    [DllImport(Lib, EntryPoint = "gmb_record_size_tokens", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long RecordSize([MarshalAs(UnmanagedType.LPUTF8Str)] string? tokens);

    [DllImport(Lib, EntryPoint = "gmb_record_mark_len", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MarkLen(long recordLength);

    [DllImport(Lib, EntryPoint = "gmb_record_check_len", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CheckLen([MarshalAs(UnmanagedType.LPUTF8Str)] string? tokens, int recLen);

    [DllImport(Lib, EntryPoint = "gmb_record_seek_offset", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SeekOffset(long record, int recLen, out long offset);

    [DllImport(Lib, EntryPoint = "gmb_record_encode_tokens", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Encode([MarshalAs(UnmanagedType.LPUTF8Str)] string? tokens,
        [In] RecValue[]? values, int nvals, [Out] byte[] outBuf, int outLen);

    [DllImport(Lib, EntryPoint = "gmb_record_decode_tokens", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Decode([MarshalAs(UnmanagedType.LPUTF8Str)] string? tokens,
        [In] byte[] rec, int recLen, out IntPtr outVals, out int outCount);

    [DllImport(Lib, EntryPoint = "gmb_record_free_out", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void FreeOut(IntPtr vals, int count);

    [DllImport(Lib, EntryPoint = "gmb_record_parse_descriptor", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ParseDescriptor([MarshalAs(UnmanagedType.LPUTF8Str)] string? descriptor,
        out IntPtr names, out IntPtr tokens, out int count);

    [DllImport(Lib, EntryPoint = "gmb_record_free_descriptor", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void FreeDescriptor(IntPtr names, int count, IntPtr tokens);

    [DllImport(Lib, EntryPoint = "gmb_record_bool_to_double", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double BoolToDouble(int value);

    [DllImport(Lib, EntryPoint = "gmb_record_string_to_double", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double StringToDouble([MarshalAs(UnmanagedType.LPUTF8Str)] string? text);

    [DllImport(Lib, EntryPoint = "gmb_record_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind);
    [DllImport(Lib, EntryPoint = "gmb_record_free_str", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_error_free(IntPtr p);

    internal static string ErrorText(int kind)
    {
        var p = p_error_text(kind);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_error_free(p); }
    }
}
