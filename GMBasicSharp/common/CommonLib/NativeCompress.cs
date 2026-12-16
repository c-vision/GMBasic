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

    [DllImport(Lib, EntryPoint = "gmb_compress_algo", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CompressAlgoNative(int algo, byte[] data, nuint len, out nuint outLen);

    [DllImport(Lib, EntryPoint = "gmb_decompress_algo", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr DecompressAlgoNative(int algo, byte[] data, nuint len, out nuint outLen);

    [DllImport(Lib, EntryPoint = "gmb_compress_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void CompressFree(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_zip_create", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ZipCreateNative([MarshalAs(UnmanagedType.LPUTF8Str)] string dest,
        IntPtr[] sources, int count);

    [DllImport(Lib, EntryPoint = "gmb_unzip_files", CallingConvention = CallingConvention.Cdecl)]
    private static extern int UnzipFilesNative([MarshalAs(UnmanagedType.LPUTF8Str)] string zip,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string outDir);

    [DllImport(Lib, EntryPoint = "gmb_zip_list", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ZipListNative([MarshalAs(UnmanagedType.LPUTF8Str)] string archive,
        out IntPtr names, out int count);

    [DllImport(Lib, EntryPoint = "gmb_zip_list_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void ZipListFreeNative(IntPtr names, int count);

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

    internal static byte[]? CompressAlgo(int algo, byte[] data)
    {
        var input = data.Length == 0 ? new byte[1] : data;
        var p = CompressAlgoNative(algo, input, (nuint)data.Length, out var len);
        if (p == IntPtr.Zero) return null;
        try
        {
            var result = new byte[checked((int)len)];
            if (result.Length > 0) Marshal.Copy(p, result, 0, result.Length);
            return result;
        }
        finally { CompressFree(p); }
    }

    internal static byte[]? DecompressAlgo(int algo, byte[] data)
    {
        var input = data.Length == 0 ? new byte[1] : data;
        var p = DecompressAlgoNative(algo, input, (nuint)data.Length, out var len);
        if (p == IntPtr.Zero) return null;
        try
        {
            var result = new byte[checked((int)len)];
            if (result.Length > 0) Marshal.Copy(p, result, 0, result.Length);
            return result;
        }
        finally { CompressFree(p); }
    }

    internal static bool ZipCreate(string dest, string[] sources)
    {
        var ptrs = new IntPtr[sources.Length];
        try
        {
            for (var i = 0; i < sources.Length; i++)
                ptrs[i] = Marshal.StringToCoTaskMemUTF8(sources[i] ?? "");
            return ZipCreateNative(dest, ptrs, ptrs.Length) == 0;
        }
        finally
        {
            foreach (var p in ptrs) Marshal.FreeCoTaskMem(p);
        }
    }

    internal static bool ZipExtract(string zip, string destDir)
        => UnzipFilesNative(zip, destDir) == 0;

    internal static string[]? ZipList(string zip)
    {
        if (ZipListNative(zip, out var namesPtr, out var count) != 0) return null;
        try
        {
            var result = new string[count];
            for (var i = 0; i < count; i++)
            {
                var p = Marshal.ReadIntPtr(namesPtr, i * IntPtr.Size);
                result[i] = p == IntPtr.Zero ? "" : Marshal.PtrToStringUTF8(p) ?? "";
            }
            return result;
        }
        finally { ZipListFreeNative(namesPtr, count); }
    }
}
