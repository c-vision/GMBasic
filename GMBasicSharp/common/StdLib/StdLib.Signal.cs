// FILE: Interpreter.StdLib.Signal.cs
// Namespace SIGNALS — segnali TRADING distinti da SIGNAL (elaborazione del segnale):
// bus eventi con filtro strutturato + EMIT locale, evento ON SIGNALS.
// Le funzioni di elaborazione del segnale (finestre, convoluzione/correlazione, filtri IIR,
// FIR, picchi, ricampionamento, savgol, welch) sono nel namespace FFI `SIGNAL`
// (`shared/libs/signal` + `shared/include/signal.inc`): stesso settore, due superfici diverse.

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: Signal — namespace 'SIGNALS'
 * 0 funzioni | 1 comandi | 0 tipi | 0 costanti
 *
 * FUNZIONI (0):
 * COMANDI (1):
 *   SIGNALS
    ==== GMB-STDLIB-AUDIT-END ==== */

using System.Collections.Immutable;

namespace Basic;

public sealed partial class StdLib
{
    private void CreateSignalNamespace()
    {
        const string namespaceName = "SIGNALS";

        // Comando registrato per NOME (SIGNALS non è una keyword del linguaggio, come CONTROL
        // e i controlli pixel). Il namespace è `SIGNALS` per non confondere il bus dei segnali
        // di TRADING con `SIGNAL`, che è l'elaborazione del segnale (FFI, signal.inc).
        RegisterCommandByName("SIGNALS", namespaceName, Parser.ParseSignalStatement);

        // Le funzioni di elaborazione (finestre, filtri, WELCH, SAVGOL, …) sono nel namespace
        // FFI `SIGNAL`: `shared/libs/signal` + `shared/include/signal.inc` (2026-11-23).
        RegisterBuiltinNamespace(namespaceName, [], ImmutableDictionary<string, DataType>.Empty);
    }
}
