// FILE: CommonLib.NativeCompress.cs
// Binding P/Invoke alla compressione del runtime C condiviso (`gmb_compress.c` /
// libgmb_compress): codec binari, base64 e archivi ZIP. Direzione unica C# → C.
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace CommonLib;

public static class NativeCompress
{
    private const string Lib = "gmb_compress";

    static NativeCompress()
    {
        try { NativeLibrary.SetDllImportResolver(typeof(NativeCompress).Assembly, Resolve); }
        catch { /* resolver già impostato (altra lib dell'assembly) */ }
    }

    // Module initializer: vince sui resolver per-lib dei static ctor. L'assembly CommonLib
    // contiene P/Invoke a più dylib (gmb_compress, gmb_gfx, gmb_tray, ...): il resolver deve
    // risolvere QUALSIASI nome, altrimenti la prima classe inizializzata "blocca" le altre.
    [System.Runtime.CompilerServices.ModuleInitializer]
    internal static void InitResolver()
    {
        try { NativeLibrary.SetDllImportResolver(typeof(NativeCompress).Assembly, Resolve); }
        catch { /* già installato */ }
    }

    private static IntPtr Resolve(string name, System.Reflection.Assembly asm, DllImportSearchPath? sp)
        => CommonLib.GmbBoot.ResolveDllImport(name);

    [DllImport(Lib, EntryPoint = "gmb_compress_b64", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CompressB64Native([MarshalAs(UnmanagedType.LPUTF8Str)] string algo,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string text);

    [DllImport(Lib, EntryPoint = "gmb_decompress_b64", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr DecompressB64Native([MarshalAs(UnmanagedType.LPUTF8Str)] string algo,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string b64);

    [DllImport(Lib, EntryPoint = "gmb_compress_algo_code", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CompressAlgoCodeNative([MarshalAs(UnmanagedType.LPUTF8Str)] string? algo,
        byte[] canonical, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_compress_named", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CompressNamedNative([MarshalAs(UnmanagedType.LPUTF8Str)] string algo,
        byte[] data, nuint len, out nuint outLen);

    [DllImport(Lib, EntryPoint = "gmb_decompress_named", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr DecompressNamedNative([MarshalAs(UnmanagedType.LPUTF8Str)] string algo,
        byte[] data, nuint len, out nuint outLen);

    [DllImport(Lib, EntryPoint = "gmb_compress_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void CompressFree(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_compress_supported_algorithms", CallingConvention = CallingConvention.Cdecl)]
    private static extern int SupportedAlgorithmsNative([Out] byte[] outBuf, nuint cap);

    internal static string SupportedAlgorithms()
    {
        var buf = new byte[128];
        if (SupportedAlgorithmsNative(buf, (nuint)buf.Length) != 0) return "";
        var n = Array.IndexOf(buf, (byte)0);
        if (n < 0) n = buf.Length;
        return System.Text.Encoding.ASCII.GetString(buf, 0, n);
    }

    [DllImport(Lib, EntryPoint = "gmb_compress_zip_create_status", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ZipCreateStatusNative([MarshalAs(UnmanagedType.LPUTF8Str)] string dest,
        IntPtr[] sources, int count);

    [DllImport(Lib, EntryPoint = "gmb_compress_zip_extract_status", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ZipExtractStatusNative([MarshalAs(UnmanagedType.LPUTF8Str)] string zip,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string destDir);

    [DllImport(Lib, EntryPoint = "gmb_compress_zip_list_joined_status", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr ZipListJoinedNative([MarshalAs(UnmanagedType.LPUTF8Str)] string archive,
        out int status);

    [DllImport(Lib, EntryPoint = "gmb_compress_zip_list_joined_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void ZipListJoinedFreeNative(IntPtr listing);

    [DllImport(Lib, EntryPoint = "gmb_compress_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind, [MarshalAs(UnmanagedType.LPUTF8Str)] string? arg);

    internal static string ErrorText(int kind, string? arg = null)
    {
        var p = p_error_text(kind, arg);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { CompressFree(p); }
    }

    /// <summary>True se la lib condivisa è caricabile (altrimenti il chiamante usa il fallback C#).</summary>
    public static bool Available { get; } = Probe();

    private static bool Probe()
    {
        try
        {
            var p = CompressB64Native("gzip", "probe");
            if (p != IntPtr.Zero) CompressFree(p);
            return true;
        }
        catch { return false; }
    }

    public static string CompressB64(string algo, string text)
    {
        var p = CompressB64Native(algo, text);
        if (p == IntPtr.Zero) return "";
        try { return Marshal.PtrToStringUTF8(p) ?? ""; }
        finally { CompressFree(p); }
    }

    public static string DecompressB64(string algo, string b64)
    {
        var p = DecompressB64Native(algo, b64);
        if (p == IntPtr.Zero) return "";
        try { return Marshal.PtrToStringUTF8(p) ?? ""; }
        finally { CompressFree(p); }
    }

    internal static string? ResolveAlgo(string? algorithm)
    {
        var buf = new byte[32];
        if (CompressAlgoCodeNative(algorithm ?? "", buf, (nuint)buf.Length) < 0) return null;
        var n = Array.IndexOf(buf, (byte)0);
        if (n < 0) n = buf.Length;
        return System.Text.Encoding.ASCII.GetString(buf, 0, n);
    }

    internal static byte[]? CompressNamed(string algo, byte[] data)
    {
        var input = data.Length == 0 ? new byte[1] : data;
        var p = CompressNamedNative(algo, input, (nuint)data.Length, out var len);
        if (p == IntPtr.Zero) return null;
        try
        {
            var result = new byte[checked((int)len)];
            if (result.Length > 0) Marshal.Copy(p, result, 0, result.Length);
            return result;
        }
        finally { CompressFree(p); }
    }

    internal static byte[]? DecompressNamed(string algo, byte[] data)
    {
        var input = data.Length == 0 ? new byte[1] : data;
        var p = DecompressNamedNative(algo, input, (nuint)data.Length, out var len);
        if (p == IntPtr.Zero) return null;
        try
        {
            var result = new byte[checked((int)len)];
            if (result.Length > 0) Marshal.Copy(p, result, 0, result.Length);
            return result;
        }
        finally { CompressFree(p); }
    }

    internal static int ZipCreateStatus(string dest, string[] sources)
    {
        var ptrs = new IntPtr[sources.Length];
        try
        {
            for (var i = 0; i < sources.Length; i++)
                ptrs[i] = Marshal.StringToCoTaskMemUTF8(sources[i] ?? "");
            return ZipCreateStatusNative(dest, ptrs, ptrs.Length);
        }
        finally
        {
            foreach (var p in ptrs) Marshal.FreeCoTaskMem(p);
        }
    }

    internal static int ZipExtractStatus(string zip, string destDir)
        => ZipExtractStatusNative(zip, destDir);

    internal static string? ZipListJoined(string zip, out int status)
    {
        var p = ZipListJoinedNative(zip, out status);
        if (p == IntPtr.Zero) return null;
        try { return Marshal.PtrToStringUTF8(p) ?? ""; }
        finally { ZipListJoinedFreeNative(p); }
    }
}
