// FILE: CommonLib.WebEncodingNative.cs
// Bridge P/Invoke agli encoder del runtime C condiviso (`gmb_encoding.c`, esportato da
// `gmb_runtime_core`): HTML, URL e JS string encode. Qui solo marshalling e free del buffer.

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class WebEncodingNative
{
    private const string Lib = "gmb_runtime_core";

    static WebEncodingNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(WebEncodingNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_html_encode", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr HtmlEncodeRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? input);

    [DllImport(Lib, EntryPoint = "gmb_url_encode", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr UrlEncodeRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? input);

    [DllImport(Lib, EntryPoint = "gmb_js_encode", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr JsEncodeRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string? input);

    [DllImport("libc", EntryPoint = "free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void LibcFree(IntPtr p);

    private static string Take(IntPtr p)
    {
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { LibcFree(p); }
    }

    internal static string HtmlEncode(string? input) => Take(HtmlEncodeRaw(input));
    internal static string UrlEncode(string? input) => Take(UrlEncodeRaw(input));
    internal static string JsEncode(string? input) => Take(JsEncodeRaw(input));
}
