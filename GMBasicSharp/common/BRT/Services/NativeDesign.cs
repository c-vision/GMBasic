// FILE: Basic.Runtime.NativeDesign.cs
// Ponte pubblico verso il motore `DESIGN` (libgmb_gfx, gmb_graphics_design.c). La logica è UNA,
// nel runtime condiviso: il managed chiama gmb_gfx_design e riporta l'errore del motore
// (righe di larghezza diversa, carattere non valido, dimensioni fuori limite) come eccezione
// BASIC catturabile. Qui c'è solo la facciata: il P/Invoke e il resolver stanno in CGfxNative.
namespace Basic.Runtime;

public static class NativeDesign
{
    /// <summary>
    /// Esegue DESIGN; <c>null</c> = fatto, altrimenti il motivo del rifiuto del motore.
    /// </summary>
    public static string? Run(int id, string rows)
    {
        CGfxNative.EnsureResolver();
        return CGfxNative.Design(id, rows);
    }
}
