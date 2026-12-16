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
}
