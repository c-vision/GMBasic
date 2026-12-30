// FILE: CommonLib.Http.BspCompiler.cs
// Wrapper del compilatore completo di pagine BSP del runtime C condiviso
// (`gmb_bsp_compile_page` in `gmb_bsp_page.c`).

using System.Runtime.InteropServices;

namespace CommonLib.Http;

/// <summary>
/// Compila un file .bsp (BASIC Scripting Page) in sorgente BASIC eseguibile dalla P-Code VM / IL Backend.
/// Tutta la trasformazione (direttive, layout, sezioni, partial, anti-XSS, RENDERBODY) vive nel C.
/// </summary>
public static class BspCompiler
{
    /// <summary>Compila il sorgente .bsp in un programma BASIC.</summary>
    public static string Compile(string bspSource, string pagePath, bool emitPreamble = true)
    {
        var rc = BspNative.CompilePage(bspSource ?? "", pagePath ?? "", emitPreamble ? 1 : 0, out var ptr);
        if (rc != 0 || ptr == IntPtr.Zero)
            throw new InvalidOperationException(HttpProtocolNative.AbiErrorText(4));
        try { return Marshal.PtrToStringUTF8(ptr) ?? string.Empty; }
        finally { HttpProtocolNative.WireFree(ptr); }
    }
}
