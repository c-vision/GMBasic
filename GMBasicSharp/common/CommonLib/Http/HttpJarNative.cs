// FILE: CommonLib.Http.HttpJarNative.cs
// Bridge P/Invoke al jar cookie del runtime C condiviso (`gmb_http_jar_abi.c`,
// esportato da gmb_runtime_core).
using System;
using System.Runtime.InteropServices;

namespace CommonLib.Http;

internal static class HttpJarNative
{
    private const string Lib = "gmb_runtime_core";

    static HttpJarNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(HttpJarNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_http_jar_abi_new", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr New();

    [DllImport(Lib, EntryPoint = "gmb_http_jar_abi_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Free(IntPtr jar);

    [DllImport(Lib, EntryPoint = "gmb_http_jar_abi_clear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Clear(IntPtr jar);

    [DllImport(Lib, EntryPoint = "gmb_http_jar_abi_header", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr Header(IntPtr jar);

    [DllImport(Lib, EntryPoint = "gmb_http_jar_abi_capture", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Capture(IntPtr jar, [MarshalAs(UnmanagedType.LPUTF8Str)] string? headersBlock);

    [DllImport(Lib, EntryPoint = "gmb_http_jar_abi_free_str", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void FreeStr(IntPtr s);
}
