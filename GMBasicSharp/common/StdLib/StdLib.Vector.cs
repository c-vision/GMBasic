// FILE: Interpreter.StdLib.Vector.cs
// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: Vector — namespace 'VECTOR'
 * 13 funzioni | 9 comandi | 0 tipi | 0 costanti
 *
 * FUNZIONI (13):
 *   Angle2d
 *   CHEBYSHEV
 *   COSINE
 *   CREATE
 *   Dist2d
 *   Dist3d
 *   EUCLIDEA
 *   MANHATTAN
 *   MINKOWSKI
 *   POLAR_X
 *   POLAR_Y
 *   PRODUCT
 * COMANDI (9):
 *   ADD
 *   ADD WRAP
 *   BOUNCE2D
 *   DIV
 *   FILL RANDOM
 *   FUNCTION
 *   MUL
 *   SET
 *   WRAP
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
