// FILE: Interpreter.StdLib.Vector.cs
// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: Vector — comando 'VECTOR' (registrato nel namespace GRAPHICS)
 * 0 funzioni | 1 comandi | 0 tipi | 0 costanti
 *
 * COMANDI (1):
 *   VECTOR (ADD, SUB, MUL, DIV, SET, WRAP, ADD WRAP, FILL RANDOM, BOUNCE2D)
 * NOTA: le funzioni di algebra vettoriale non sono più builtin: vivono nel
 * namespace FFI `VECTOR` (shared/include/vector.inc, dylib `gmbmath`) e
 * richiedono `IMPORT VECTOR`. Anche il comando richiede `IMPORT VECTOR`.
    ==== GMB-STDLIB-AUDIT-END ==== */


using System.Collections.Immutable;

namespace Basic;

public sealed partial class StdLib
{
    // ========================================================================
    // --- VECTOR NAMESPACES ---
    // ========================================================================
    
    /// <summary>
    /// Crea e registra tutte le definizioni per il namespace 'VECTOR'.
    /// Contiene comandi e funzioni per i vettori.
    /// </summary>
    // Il comando legacy VECTOR (FILL/ADD/WRAP sugli array grafici) NON e il
    // namespace VECTOR: le funzioni VECTOR.* sono FFI in shared/include/vector.inc
    // e richiedono IMPORT VECTOR. Il comando e associato a GRAPHICS per non rendere
    // VECTOR un namespace builtin/default.
    private void CreateVectorCommand()
    {
        RegisterCommand(TokenKind.Vector, "VECTOR", "GRAPHICS", Parser.DispatchVectorStatement);
    }
}
