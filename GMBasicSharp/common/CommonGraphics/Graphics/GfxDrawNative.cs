// FILE: CommonGraphics/Graphics/GfxDrawNative.cs
//
// P/Invoke verso il turtle del runtime C condiviso (native/gmb_runtime_c/src/gmb_graphics_primitive.c,
// `gmb_gfx_draw`). In CommonGraphics c'era una SECONDA implementazione del turtle (quella a base di
// SDL_RenderDrawLine in DrawInternal), dove `S` era la grossezza della penna e `A` non esisteva:
// due semantiche dello stesso comando. Dal 2026-10 il motore grafico C è quello di DEFAULT per
// IL/PCode/VM-C (`CGfxGraphicsService.UseCGraphics`), quindi il managed CHIAMA e non ricopia (§0bis).
using System;
using System.Reflection;
using System.Runtime.InteropServices;

namespace CommonGraphics.Graphics;

internal static class GfxDrawNative
{
    private const string Lib = "gmb_gfx";
    private static bool _resolver;

    /// <summary>Resolver per-assembly (idempotente, una sola registrazione possibile): la dylib
    /// del motore C vive in libs-runtime, Resources o build native e <c>GmbBoot.ResolveDllImport</c>
    /// la trova per nome. Se l'assembly ne ha già uno, le DllImport per nome restano valide.</summary>
    private static void EnsureResolver()
    {
        if (_resolver) return;
        _resolver = true;
        try { NativeLibrary.SetDllImportResolver(typeof(GfxDrawNative).Assembly, Resolve); }
        catch (InvalidOperationException) { /* resolver per-assembly già presente */ }
    }

    private static IntPtr Resolve(string name, Assembly assembly, DllImportSearchPath? paths)
        => CommonLib.GmbBoot.ResolveDllImport(name);

    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern void gmb_gfx_draw([MarshalAs(UnmanagedType.LPStr)] string command);

    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int gmb_gfx_get_cursor_x();

    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int gmb_gfx_get_cursor_y();

    /// <summary>Esegue la stringa DRAW con il turtle condiviso e restituisce il punto d'arrivo
    /// (il cursore del runtime), così lo stato managed resta allineato a chi disegna davvero.</summary>
    internal static (int X, int Y) Draw(string command)
    {
        EnsureResolver();
        gmb_gfx_draw(command ?? string.Empty);
        return (gmb_gfx_get_cursor_x(), gmb_gfx_get_cursor_y());
    }

    /// <summary>Cursore del turtle condiviso: dopo una DRAW eseguita con il risolutore di
    /// `X&lt;var$&gt;` (che passa dal bridge BRT) lo stato managed va riallineato.</summary>
    internal static (int X, int Y) Cursor()
    {
        EnsureResolver();
        return (gmb_gfx_get_cursor_x(), gmb_gfx_get_cursor_y());
    }
}
