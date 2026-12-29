// FILE: CommonLib.DateUtilsNative.cs
// Bridge P/Invoke ai kernel data/ora del runtime C condiviso (`gmb_datetime.c`,
// via ABI piatta `gmb_datetime_abi.c`, esportati da `gmb_runtime_core`).

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class DateUtilsNative
{
    private const string Lib = "gmb_runtime_core";

    static DateUtilsNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(DateUtilsNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void Free(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind, [MarshalAs(UnmanagedType.LPUTF8Str)] string? arg);

    internal static string ErrorText(int kind, string? arg = null)
    {
        var p = p_error_text(kind, arg);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
    }

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_datevalue", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int DateValue([MarshalAs(UnmanagedType.LPUTF8Str)] string? s, out double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_stod", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Stod([MarshalAs(UnmanagedType.LPUTF8Str)] string? s, out double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_dateserial", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int DateSerial(int y, int m, int d, out double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_timeserial", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TimeSerial(int h, int m, int s, out double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_dateadd", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int DateAdd([MarshalAs(UnmanagedType.LPUTF8Str)] string? interval,
        double oa, double amount, out double result);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_datediff", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int DateDiff([MarshalAs(UnmanagedType.LPUTF8Str)] string? interval,
        double oa1, double oa2, out double result);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_datediff_object", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int DateDiffObject([MarshalAs(UnmanagedType.LPUTF8Str)] string? interval,
        double oa1, double oa2, out long value, out int isTimespan);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_ctod", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double CtOD([MarshalAs(UnmanagedType.LPUTF8Str)] string? s);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_cdow", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CdowRaw(double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_cmonth", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CmonthRaw(double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_dtoc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr DtocRaw(double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_dtos", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr DtosRaw(double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_date_string", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr DateStringRaw();

    [DllImport(Lib, EntryPoint = "gmb_dt_abi_time_string", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr TimeStringRaw();

    [DllImport(Lib, EntryPoint = "gmb_dt_eomonth", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Eomonth(double oa, int months);

    [DllImport(Lib, EntryPoint = "gmb_dt_weekday", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long Weekday(double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_isoweek", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long IsoWeek(double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_daysinmonth", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long DaysInMonth(double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_isleapyear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long IsLeapYear(double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_firstdayofmonth", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double FirstDayOfMonth(double oa);

    [DllImport(Lib, EntryPoint = "gmb_dt_datefromunix", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double DateFromUnix(double unixSec);

    [DllImport(Lib, EntryPoint = "gmb_dt_unix", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Unix(double oa, int haveOa);

    [DllImport(Lib, EntryPoint = "gmb_dt_now", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Now();

    [DllImport(Lib, EntryPoint = "gmb_dt_today", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Today();

    [DllImport(Lib, EntryPoint = "gmb_dt_timeofday", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double TimeOfDay();

    [DllImport(Lib, EntryPoint = "gmb_dt_dayserial", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double DaySerial();

    [DllImport(Lib, EntryPoint = "gmb_dt_seconds", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long Seconds();

    private static string Take(IntPtr p)
    {
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
    }

    internal static string Cdow(double oa) => Take(CdowRaw(oa));
    internal static string Cmonth(double oa) => Take(CmonthRaw(oa));
    internal static string Dtoc(double oa) => Take(DtocRaw(oa));
    internal static string Dtos(double oa) => Take(DtosRaw(oa));
    internal static string DateString() => Take(DateStringRaw());
    internal static string TimeString() => Take(TimeStringRaw());
}
