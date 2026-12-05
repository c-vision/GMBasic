// FILE: CommonLib.Numerics.NativeDoc
// Ponte C# → C della conversione documentale (`gmb_doc_c`), per il percorso COMANDI
// (`CONVERT … TO …`, `CONVBAT`, `WEB2MD`, `CONVERT EXTRACT/RENDER TO`).
//
// Le stesse funzioni sono esposte al BASIC come FFI (`shared/include/convert.inc` →
// `ofx_doc_*` in `libgmb_bsp`): qui si chiama la STESSA dylib, quindi una sola
// implementazione del motore documentale per tutte e 4 le gambe (§0bis). Le stringhe
// ritornate sono buffer per-thread della dylib: `Marshal.PtrToStringUTF8` le copia.
using System.Runtime.InteropServices;

namespace CommonLib;

public static class NativeDoc
{
    private const string Lib = "gmb_bsp";

    static NativeDoc()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(NativeDoc).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da un altro tipo di CommonLib */ }
    }

    private static string Take(IntPtr p)
        => p == IntPtr.Zero ? "" : (Marshal.PtrToStringUTF8(p) ?? "");

    [DllImport(Lib, EntryPoint = "ofx_doc_tomd", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CTomd([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "ofx_doc_tohtml", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CToHtml([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "ofx_doc_totext", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CToText([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "ofx_doc_batch", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CBatch(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string dir,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string fmt, long rec);

    [DllImport(Lib, EntryPoint = "ofx_doc_web", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CWeb([MarshalAs(UnmanagedType.LPUTF8Str)] string url);

    [DllImport(Lib, EntryPoint = "ofx_doc_formats", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CFormats();

    [DllImport(Lib, EntryPoint = "ofx_doc_extract", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CExtract([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "ofx_doc_extract_to", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CExtractTo(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string src,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string dest);

    [DllImport(Lib, EntryPoint = "ofx_doc_render_to", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRenderTo(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string src,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string dest);

    public static string ToMd(string path) => Take(CTomd(path ?? ""));
    public static string ToHtml(string path) => Take(CToHtml(path ?? ""));
    public static string ToText(string path) => Take(CToText(path ?? ""));
    public static string Batch(string dir, string fmt, bool recursive) => Take(CBatch(dir ?? "", fmt ?? "md", recursive ? 1 : 0));
    public static string Web(string url) => Take(CWeb(url ?? ""));
    public static string Formats() => Take(CFormats());
    public static string Extract(string path) => Take(CExtract(path ?? ""));
    public static int ExtractTo(string src, string dest) => CExtractTo(src ?? "", dest ?? "");
    public static int RenderTo(string src, string dest) => CRenderTo(src ?? "", dest ?? "");
}
