// FILE: CommonLib.StringUtilsNative.cs
// Bridge P/Invoke ai kernel stringa del runtime C condiviso (`gmb_strings.c`,
// via ABI piatta `gmb_string_abi.c`, esportata da `gmb_runtime_core`).

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class StringUtilsNative
{
    private const string Lib = "gmb_runtime_core";

    static StringUtilsNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(StringUtilsNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_str_abi_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void Free(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_left", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr LeftRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? s, long n);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_right", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr RightRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? s, long n);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_mid", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr MidRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? s, long start, long len);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_instr", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long Instr([MarshalAs(UnmanagedType.LPUTF8Str)] string? s,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? sub, long start);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_chars", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long Chars([MarshalAs(UnmanagedType.LPUTF8Str)] string? s);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_bytes", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long Bytes([MarshalAs(UnmanagedType.LPUTF8Str)] string? s);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_repeat", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr RepeatRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? s, long count,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? sep);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_dup_first", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr DupFirstRaw(long n, [MarshalAs(UnmanagedType.LPUTF8Str)] string? s);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_dup_cp", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr DupCpRaw(long n, int cp);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_title", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr TitleRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? s);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_sentence", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr SentenceRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? s);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_pascal", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr PascalRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? s);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_camel", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CamelRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? s);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_wrap", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr WrapRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? text, long width, long alignment);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long Count([MarshalAs(UnmanagedType.LPUTF8Str)] string? s,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? value);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_padc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr PadcRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? s, long width,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? pad);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_endswith", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int EndsWith([MarshalAs(UnmanagedType.LPUTF8Str)] string? s,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? suffix);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_pad_or_truncate", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr PadOrTruncateRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? s, long length,
        out int status);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_str_basic", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr StrBasicRaw(double value, int isSingle);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_chr", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr ChrRaw(long code);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_tokens", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr TokensRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? s,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? delims, out int count);

    [DllImport(Lib, EntryPoint = "gmb_str_abi_free_tokens", CallingConvention = CallingConvention.Cdecl)]
    private static extern void FreeTokens(IntPtr items, int count);

    private static string Take(IntPtr p)
    {
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
    }

    internal static string Left(string? s, int n) => Take(LeftRaw(s, n));
    internal static string Right(string? s, int n) => Take(RightRaw(s, n));
    internal static string Mid(string? s, int start, int? len) => Take(MidRaw(s, start, len ?? int.MaxValue));
    internal static string Repeat(string? s, int count, string? sep) => Take(RepeatRaw(s, count, sep));
    internal static string DupFirst(int n, string? s) => Take(DupFirstRaw(n, s));
    internal static string DupCp(int n, int cp) => Take(DupCpRaw(n, cp));
    internal static string PadOrTruncate(string? s, int length, out int status)
    {
        var raw = PadOrTruncateRaw(s, length, out status);
        return Take(raw);
    }
    internal static string Title(string? s) => Take(TitleRaw(s));
    internal static string Sentence(string? s) => Take(SentenceRaw(s));
    internal static string Pascal(string? s) => Take(PascalRaw(s));
    internal static string Camel(string? s) => Take(CamelRaw(s));
    internal static string Wrap(string? text, int width, int alignment) => Take(WrapRaw(text, width, alignment));
    internal static string Padc(string? s, int width, string? pad) => Take(PadcRaw(s, width, pad));
    internal static string StrBasic(double value, bool isSingle) => Take(StrBasicRaw(value, isSingle ? 1 : 0));
    internal static string Chr(int code) => Take(ChrRaw(code));
    internal static string[] SplitTokens(string? s, string? delims)
    {
        var p = TokensRaw(s, delims, out var count);
        if (p == IntPtr.Zero || count <= 0)
        {
            if (p != IntPtr.Zero) FreeTokens(p, count > 0 ? count : 0);
            return [];
        }
        try
        {
            var result = new string[count];
            for (var i = 0; i < count; i++)
            {
                var item = Marshal.ReadIntPtr(p, i * IntPtr.Size);
                result[i] = item == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(item) ?? string.Empty;
            }
            return result;
        }
        finally { FreeTokens(p, count); }
    }
}
