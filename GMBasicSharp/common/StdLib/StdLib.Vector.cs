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
    private void CreateVectorNamespace()
    {
        const string namespaceName = "VECTOR";
        const SymbolFlags publicFlag = SymbolFlags.IsPublic | SymbolFlags.IsFunction;
        const SymbolFlags noFlags = SymbolFlags.None;
        const SymbolFlags optionalFlag = SymbolFlags.IsOptional;
        var xDataParam = new Parameter(-1, T(TokenKind.Identifier, "x_data"), new DoubleType(),
            SymbolFlags.IsArray, null, false);
        var yDataParam = new Parameter(-1, T(TokenKind.Identifier, "y_data"), new DoubleType(),
            SymbolFlags.IsArray, null, false);

        // --- Comandi (Sintassi Legacy) ---
        RegisterCommand(TokenKind.Vector, "VECTOR", namespaceName, Parser.DispatchVectorStatement);
        // Le funzioni VECTOR.* sono FFI in shared/include/vector.inc: qui resta solo
        // il COMANDO legacy VECTOR (FILL/ADD/WRAP sugli array), che non è algebra vettoriale.
    }
}
