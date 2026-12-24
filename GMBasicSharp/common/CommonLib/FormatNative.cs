// FILE: CommonLib.FormatNative.cs
// Bridge P/Invoke al kernel FORMAT del runtime C condiviso (`gmb_format.c`,
// esportato da `gmb_runtime_core`). Qui solo marshalling e free del buffer.

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class FormatNative
{
    private const string Lib = "gmb_runtime_core";

    internal const int KindNum = 0;
    internal const int KindStr = 1;
    internal const int KindDate = 2;
    internal const int KindBool = 3;

    static FormatNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(FormatNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_fmt_value_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr ValueAlloc(double value,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? format, int kind,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? valueStr);

    [DllImport(Lib, EntryPoint = "gmb_fmt_number_with_mask_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NumberWithMaskAlloc(double value,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? format);

    [DllImport(Lib, EntryPoint = "gmb_fmt_time_value_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr TimeValueAlloc(double totalDays,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? format);

    [DllImport(Lib, EntryPoint = "gmb_fmt_date_ymd_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr DateYmdAlloc(int year, int month, int day,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? format);

    [DllImport(Lib, EntryPoint = "gmb_fmt_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void Free(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_fmt_contains_datetime_tokens", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ContainsDateTimeTokensRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? format);

    [DllImport(Lib, EntryPoint = "gmb_fmt_has_numeric_tokens", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HasNumericTokensRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? format);

    [DllImport(Lib, EntryPoint = "gmb_fmt_is_boolean_format", CallingConvention = CallingConvention.Cdecl)]
    private static extern int IsBooleanFormatRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? format);

    [DllImport(Lib, EntryPoint = "gmb_fmt_next_datetime_token", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NextDateTimeTokenRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? format, int start);

    private static string Take(IntPtr p)
    {
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
    }

    internal static string Value(double value, string format, int kind, string? valueStr = null)
        => Take(ValueAlloc(value, format, kind, valueStr));

    internal static string NumberWithMask(double value, string format)
        => Take(NumberWithMaskAlloc(value, format));

    internal static string TimeValue(double totalDays, string format)
        => Take(TimeValueAlloc(totalDays, format));

    internal static string DateYmd(int year, int month, int day, string format)
        => Take(DateYmdAlloc(year, month, day, format));

    internal static bool ContainsDateTimeTokens(string format)
        => ContainsDateTimeTokensRaw(format) != 0;

    internal static bool HasNumericTokens(string format)
        => HasNumericTokensRaw(format) != 0;

    internal static bool IsBooleanFormat(string format)
        => IsBooleanFormatRaw(format) != 0;

    internal static string NextDateTimeToken(string format, int start)
        => Take(NextDateTimeTokenRaw(format, start));
}
