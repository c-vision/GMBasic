// FILE: CommonLib.Http.HttpProtocolNative.cs
// Bridge P/Invoke al parser HTTP/1.1 e ai body parser del runtime C condiviso
// (`gmb_http_parse.c`, esportato da `gmb_runtime_core`). Qui solo marshalling.

using System;
using System.Runtime.InteropServices;

namespace CommonLib.Http;

internal static class HttpProtocolNative
{
    private const string Lib = "gmb_runtime_core";

    static HttpProtocolNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(HttpProtocolNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct ParsedRequest
    {
        public IntPtr Method;
        public IntPtr Path;
        public IntPtr QueryString;
        public IntPtr QueryKeys;
        public IntPtr QueryVals;
        public int QueryCount;
        public IntPtr HeaderNames;
        public IntPtr HeaderValues;
        public int HeaderCount;
        public IntPtr Body;
        public nuint BodyLen;
    }

    [DllImport(Lib, EntryPoint = "gmb_http_parser_new", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr ParserNew();

    [DllImport(Lib, EntryPoint = "gmb_http_parser_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ParserFree(IntPtr parser);

    [DllImport(Lib, EntryPoint = "gmb_http_parser_reset", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ParserReset(IntPtr parser);

    [DllImport(Lib, EntryPoint = "gmb_http_parser_state", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ParserState(IntPtr parser);

    [DllImport(Lib, EntryPoint = "gmb_http_parser_feed", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ParserFeed(IntPtr parser, byte[] data, nuint len, out nuint consumed);

    [DllImport(Lib, EntryPoint = "gmb_http_parser_take", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ParserTake(IntPtr parser, out ParsedRequest request);

    [DllImport(Lib, EntryPoint = "gmb_http_parsed_request_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ParsedRequestFree(ref ParsedRequest request);

    [DllImport(Lib, EntryPoint = "gmb_http_form_parse_body", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int FormParseBody([MarshalAs(UnmanagedType.LPUTF8Str)] string? body,
        out IntPtr keys, out IntPtr vals, out int count);

    [DllImport(Lib, EntryPoint = "gmb_http_form_parse", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int FormParse([MarshalAs(UnmanagedType.LPUTF8Str)] string? body,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? contentType,
        out IntPtr keys, out IntPtr vals, out int count);

    [DllImport(Lib, EntryPoint = "gmb_http_form_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void FormFree(IntPtr keys, IntPtr vals, int count);

    [DllImport(Lib, EntryPoint = "gmb_http_multipart_parse_bin", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MultipartParseBin(byte[] body, nuint bodyLen,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? contentType,
        out IntPtr fieldNames, out IntPtr fieldValues, out IntPtr fieldValueLens, out int fieldCount,
        out IntPtr fileNames, out IntPtr fileFileNames, out IntPtr fileTypes,
        out IntPtr fileData, out IntPtr fileDataLens, out int fileCount);

    [DllImport(Lib, EntryPoint = "gmb_http_multipart_free_bin", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void MultipartFreeBin(IntPtr fieldNames, IntPtr fieldValues, IntPtr fieldValueLens, int fieldCount,
        IntPtr fileNames, IntPtr fileFileNames, IntPtr fileTypes,
        IntPtr fileData, IntPtr fileDataLens, int fileCount);

    [DllImport(Lib, EntryPoint = "gmb_http_reason_phrase", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr ReasonPhrase(int status);

    [DllImport(Lib, EntryPoint = "gmb_http_is_framing_header", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int IsFramingHeader([MarshalAs(UnmanagedType.LPUTF8Str)] string? name);

    [DllImport(Lib, EntryPoint = "gmb_http_sink_try_begin", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SinkTryBegin(ref int began);

    [DllImport(Lib, EntryPoint = "gmb_http_sink_try_end", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SinkTryEnd(ref int ended);

    [DllImport(Lib, EntryPoint = "gmb_http_build_chunked_head", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr BuildChunkedHead(int status,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? contentType,
        IntPtr[] names, IntPtr[] values, int count, int keepAlive);

    [DllImport(Lib, EntryPoint = "gmb_http_format_chunk_prefix", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int FormatChunkPrefix(nuint count, [Out] byte[] outBuf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_http_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void WireFree(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_http_cert_resolve", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CertResolve([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        out int isPem, out IntPtr certPath, out IntPtr keyPath);

    [DllImport(Lib, EntryPoint = "gmb_http_etag_weak", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr EtagWeak(byte[] body, nuint len);

    [DllImport(Lib, EntryPoint = "gmb_http_etag_matches", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int EtagMatches([MarshalAs(UnmanagedType.LPUTF8Str)] string? ifNoneMatch,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? etag);

    [DllImport(Lib, EntryPoint = "gmb_http_accepts_gzip", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int AcceptsGzip([MarshalAs(UnmanagedType.LPUTF8Str)] string? acceptEncoding);

    [DllImport(Lib, EntryPoint = "gmb_http_gzip_fast", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr GzipFast(byte[] body, nuint len, out nuint outLen);

    [DllImport(Lib, EntryPoint = "gmb_http_headers_parse", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HeadersParse([MarshalAs(UnmanagedType.LPUTF8Str)] string? raw,
        out IntPtr names, out IntPtr values, out int count);

    [DllImport(Lib, EntryPoint = "gmb_http_headers_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void HeadersFree(IntPtr names, IntPtr values, int count);

    [DllImport(Lib, EntryPoint = "gmb_http_extract_set_cookies", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ExtractSetCookies([MarshalAs(UnmanagedType.LPUTF8Str)] string? raw,
        out IntPtr values, out int count);

    [DllImport(Lib, EntryPoint = "gmb_http_strings_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void StringsFree(IntPtr values, int count);

    [DllImport(Lib, EntryPoint = "gmb_http_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? a, [MarshalAs(UnmanagedType.LPUTF8Str)] string? b);

    internal static string ErrorText(int kind, string? a, string? b = null)
    {
        var p = p_error_text(kind, a, b);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { WireFree(p); }
    }

    [DllImport(Lib, EntryPoint = "gmb_http_abi_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_abi_error_text(int kind);
    [DllImport(Lib, EntryPoint = "gmb_http_abi_error_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_abi_error_free(IntPtr p);

    internal static string AbiErrorText(int kind)
    {
        var p = p_abi_error_text(kind);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_abi_error_free(p); }
    }
}
