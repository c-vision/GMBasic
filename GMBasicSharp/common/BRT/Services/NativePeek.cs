// FILE: Basic.Runtime.NativePeek.cs
// PEEK/POKE della memoria VIRTUALE del programma: ponte C# → C verso la libreria condivisa
// `gmb_peek`, che è la STESSA sorgente del runtime condiviso
// (native/gmb_runtime_c/src/gmb_peek.c). Nessuna copia della semantica in C# (§0bis):
//   - area di 64 KB (indirizzi 0..65535), azzerata all'avvio del processo;
//   - ogni byte vale 0..255 (gmb_poke maschera il valore);
//   - indirizzo fuori area = -1 (nessun accesso fuori dai limiti, nessun clamp silenzioso).
// La lib si risolve con il resolver dell'assembly BRT (CGfxNative → GmbBoot.ResolveDllImport),
// quindi non serve registrare un resolver qui.
using System.Runtime.InteropServices;

namespace Basic.Runtime;

public static class NativePeek
{
    private const string Lib = "gmb_peek";

    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int gmb_peek(uint addr);

    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int gmb_poke(uint addr, int value);

    /// <summary>Byte all'indirizzo; -1 se fuori dall'area (contratto di `gmb_peek`).</summary>
    public static int Peek(uint addr) => gmb_peek(addr);

    /// <summary>Scrive un byte (mascherato a 0..255); -1 se l'indirizzo è fuori dall'area.</summary>
    public static int Poke(uint addr, int value) => gmb_poke(addr, value);
}
