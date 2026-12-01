// FILE: Interpreter.StdLib.Clock.cs
// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: Clock — namespace 'CLOCK' (tempo a passo fisso)
 * 0 funzioni | 1 comando | 0 tipi | 0 costanti
 *
 * FUNZIONI: nessuna — DT/ALPHA/FPS/SCALE sono FFI in shared/include/clock.inc
 * COMANDO (1): CLOCK (PAUSE | RESUME | SCALE | FPS)
 * ==== GMB-STDLIB-AUDIT-END ==== */

namespace Basic;

public sealed partial class StdLib
{
    // ========================================================================
    // --- CLOCK NAMESPACE (tempo a passo fisso) ---
    // ========================================================================

    /// <summary>
    /// Registra il COMANDO <c>CLOCK</c> (PAUSE/RESUME/SCALE/FPS). Le quattro letture
    /// (DT/ALPHA/FPS/SCALE) sono FFI in <c>shared/include/clock.inc</c> (ofx_clock_* in
    /// libgmb_bsp): lo stato vive solo nel runtime C (`gmb_clock_frame_*`).
    /// </summary>
    private void CreateClockNamespace()
    {
        const string namespaceName = "CLOCK";

        // --- comando: CLOCK PAUSE | RESUME | SCALE s | FPS f ---
        // UN comando solo, verbi a spazio (§1, nessuna parentesi). Il verbo FPS è una SOFT
        // keyword normalizzata nel parser: non entra nel lessico, così `fps` resta un nome
        // di variabile per i programmi esistenti.
        RegisterCommand(TokenKind.Clock, "CLOCK", namespaceName, Parser.DispatchClockStatement);

        var types = new Dictionary<string, DataType>(StringComparer.OrdinalIgnoreCase);

        // Nessuna procedura builtin: il namespace resta noto (IMPORT CLOCK) per il comando e
        // per la qualifica CLOCK.* delle funzioni FFI.
        RegisterBuiltinNamespace(namespaceName, Array.Empty<ProcedureDefinition>(), types);
    }
}
