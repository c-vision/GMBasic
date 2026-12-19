// FILE: CommonLib.Http.HttpNative.cs
// Bridge P/Invoke al client HTTP del runtime C condiviso (`gmb_network_flat` →
// `gmb_net_http_request_url` in gmb_network.c). Qui solo marshalling dell'ABI piatta.

using System;
using System.Runtime.InteropServices;

namespace CommonLib.Http;

internal static class HttpNative
{
    private const string Lib = "gmb_network_flat";

    static HttpNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(HttpNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct Options
    {
        public IntPtr Method;
        public IntPtr Body;
        public ulong BodyLen;
        public IntPtr HeaderNames;
        public IntPtr HeaderValues;
        public int HeaderCount;
        public long TimeoutMs;
        public int UseCookies;
        public IntPtr Username;
        public IntPtr Password;
        public IntPtr BearerToken;
        public IntPtr ProxyUrl;
        public IntPtr ProxyUsername;
        public IntPtr ProxyPassword;
        public IntPtr ClientCertPath;
        public IntPtr ClientCertPassword;
        public int AllowRedirects;
        public int MaxRedirects;
        public int AllowInsecureSsl;
        public IntPtr BrowserPreset;
        public IntPtr PinnedCertSha256;
        public IntPtr CookieHeader;
    }

    [DllImport(Lib, EntryPoint = "gmb_ntf_request", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Request([MarshalAs(UnmanagedType.LPUTF8Str)] string url,
        ref Options options, out int status, out IntPtr body, out ulong bodyLen,
        out IntPtr error, out IntPtr headers, out IntPtr urlOut);

    [DllImport(Lib, EntryPoint = "gmb_ntf_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Free(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_ntf_parse_range", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ParseRange([MarshalAs(UnmanagedType.LPUTF8Str)] string? header,
        long total, out long start, out long end);

    [DllImport(Lib, EntryPoint = "gmb_ntf_pick_encoding", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr PickEncoding([MarshalAs(UnmanagedType.LPUTF8Str)] string? acceptEncoding);

    [DllImport(Lib, EntryPoint = "gmb_ntf_is_compressible", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int IsCompressible([MarshalAs(UnmanagedType.LPUTF8Str)] string? contentType);

    [DllImport(Lib, EntryPoint = "gmb_ntf_encode_body", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int EncodeBody([MarshalAs(UnmanagedType.LPUTF8Str)] string? algo,
        byte[] data, ulong len, out IntPtr outData, out ulong outLen);

    [DllImport(Lib, EntryPoint = "gmb_ntf_ip_allowed", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int IpAllowed([MarshalAs(UnmanagedType.LPUTF8Str)] string? ip,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? allowed,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? blocked);

    [DllImport(Lib, EntryPoint = "gmb_ntf_security_header", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SecurityHeader(int idx, out IntPtr name, out IntPtr value);

    [DllImport(Lib, EntryPoint = "gmb_ntf_preset_headers", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int PresetHeaders([MarshalAs(UnmanagedType.LPUTF8Str)] string? preset,
        [Out] IntPtr[] names, [Out] IntPtr[] values, int cap);

    [DllImport(Lib, EntryPoint = "gmb_ntf_upload_allowed_extension", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int UploadAllowedExtension(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? fileName, IntPtr allowed, int count);

    [DllImport(Lib, EntryPoint = "gmb_ntf_upload_detect_type", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr UploadDetectType([In] byte[]? data, ulong len);

    [DllImport(Lib, EntryPoint = "gmb_ntf_upload_safe_name", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr UploadSafeName([MarshalAs(UnmanagedType.LPUTF8Str)] string? input);
}
