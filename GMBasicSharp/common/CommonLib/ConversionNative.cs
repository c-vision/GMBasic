// FILE: CommonLib.ConversionNative.cs
// Bridge P/Invoke alle conversioni VAL/CSTR/HEX/OCT/BIN e alla formattazione scalare
// PRINT/GFX del runtime C condiviso (`gmb_conv_abi.c`, esportato da `gmb_runtime_core`).

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class ConversionNative
{
    private const string Lib = "gmb_runtime_core";

    static ConversionNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(ConversionNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_conv_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void Free(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_conv_val", CallingConvention = CallingConvention.Cdecl)]
    private static extern double ValRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? s);

    [DllImport(Lib, EntryPoint = "gmb_conv_cstr_double", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CStrDoubleRaw(double v);

    [DllImport(Lib, EntryPoint = "gmb_conv_cstr_int", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CStrIntRaw(long v);

    [DllImport(Lib, EntryPoint = "gmb_conv_cstr_ulong", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CStrUlongRaw(ulong v);

    [DllImport(Lib, EntryPoint = "gmb_conv_cstr_err", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CStrErrRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? number,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? line, int hasLine,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? desc);

    [DllImport(Lib, EntryPoint = "gmb_conv_text_wrap", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr TextWrapRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? text,
        double value, int trailing);

    [DllImport(Lib, EntryPoint = "gmb_conv_hex", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr HexRaw(long v);

    [DllImport(Lib, EntryPoint = "gmb_conv_oct", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr OctRaw(long v);

    [DllImport(Lib, EntryPoint = "gmb_conv_bin", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr BinRaw(long v);

    [DllImport(Lib, EntryPoint = "gmb_conv_fmt_print", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr FmtPrintRaw(double v, int isSingle);

    [DllImport(Lib, EntryPoint = "gmb_conv_fmt_print_int", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr FmtPrintIntRaw(long v);

    [DllImport(Lib, EntryPoint = "gmb_conv_fmt_print_ulong", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr FmtPrintUlongRaw(ulong v);

    [DllImport(Lib, EntryPoint = "gmb_conv_fmt_gfx", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr FmtGfxRaw(double v, int isSingle);
    [DllImport(Lib, EntryPoint = "gmb_conv_bool_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr BoolTextRaw(int value);
    [DllImport(Lib, EntryPoint = "gmb_conv_delimiter", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr DelimiterRaw(int id);

    private static string Take(IntPtr p)
    {
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
    }

    internal static double Val(string? s) => ValRaw(s);
    internal static string CStrDouble(double v) => Take(CStrDoubleRaw(v));
    internal static string CStrInt(long v) => Take(CStrIntRaw(v));
    internal static string CStrUlong(ulong v) => Take(CStrUlongRaw(v));
    internal static string CStrErr(string number, string line, bool hasLine, string desc)
        => Take(CStrErrRaw(number, line, hasLine ? 1 : 0, desc));
    internal static string TextWrap(string? text, double value, bool trailing)
        => Take(TextWrapRaw(text, value, trailing ? 1 : 0));
    internal static string Hex(long v) => Take(HexRaw(v));
    internal static string Oct(long v) => Take(OctRaw(v));
    internal static string Bin(long v) => Take(BinRaw(v));
    internal static string FmtPrint(double v, bool isSingle) => Take(FmtPrintRaw(v, isSingle ? 1 : 0));
    internal static string FmtPrintInt(long v) => Take(FmtPrintIntRaw(v));
    internal static string FmtPrintUlong(ulong v) => Take(FmtPrintUlongRaw(v));
    internal static string FmtGfx(double v, bool isSingle) => Take(FmtGfxRaw(v, isSingle ? 1 : 0));
    internal static string BoolText(bool value)
        => Marshal.PtrToStringUTF8(BoolTextRaw(value ? 1 : 0)) ?? string.Empty;
    internal static string Delimiter(int id)
        => Marshal.PtrToStringUTF8(DelimiterRaw(id)) ?? string.Empty;
}
