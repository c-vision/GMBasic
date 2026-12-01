// FILE: Interpreter.StdLib.Speed.cs
// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: Speed — namespace 'SPEED'
 * 2 funzioni | 0 comandi | 0 tipi | 0 costanti
 *
 * Le altre funzioni del namespace (INFO, SETDURABILITY, FLUSHDURABILITY,
 * BEGINGROUPCOMMIT, ENDGROUPCOMMIT, VALIDATE, EOF) sono FFI in
 * `shared/include/speed.inc` → `ofx_speed_*` in libgmb_db, sullo stesso motore
 * dei comandi.
 *
 * FUNZIONI (2):
 *   SELECTED
 *   SETMANY
    ==== GMB-STDLIB-AUDIT-END ==== */


using System.Collections.Immutable;

namespace Basic;

public sealed partial class StdLib
{
    // ========================================================================
    // --- SPEED NAMESPACE ---
    // ========================================================================

    /// <summary>
    /// Registra le sole funzioni SPEED che restano builtin.
    /// </summary>
    private void CreateSpeedNamespace()
    {
        const string namespaceName = "SPEED";
        const SymbolFlags publicFuncFlag =
            SymbolFlags.IsPublic | SymbolFlags.IsFunction;

        // I comandi SPEED sono SOLO legacy (sintassi spazio: SPEED OPEN, SPEED SET ORDER).
        // Le funzioni del MOTORE sono FFI in shared/include/speed.inc. Restano qui:
        //  - SELECTED: token condiviso `Selected` di DBF/ISAM (numero d'area), non è una
        //    funzione del motore SPEED;
        //  - SETMANY: riceve una LIST OF <UDT> (tipo del chiamante), che il ponte FFI
        //    (tipi scalari/stringa) non sa trasportare.
        const SymbolFlags optionalFlag = SymbolFlags.IsOptional;

        var procedures = new ProcedureDefinition[]
        {
            // SELECTED: numero d'area (1-based), 0 se nessuna area. Come DBF/ISAM accetta
            // l'alias opzionale (SPEED.SELECTED() / SPEED.SELECTED(area)).
            new NativeProcedureDefinition(-1, publicFuncFlag, T(TokenKind.Selected, "SELECTED"), [], new LongType(),
                TokenKind.Selected),
            new NativeProcedureDefinition(-1, publicFuncFlag, T(TokenKind.Selected, "SELECTED"),
                [new Parameter(-1, T(TokenKind.Identifier, "area"), new InferredType(), optionalFlag, null, false)],
                new LongType(), TokenKind.Selected),

            new NativeProcedureDefinition(-1, publicFuncFlag, T(TokenKind.SpeedSetMany, "SETMANY"),
                [new Parameter(-1, T(TokenKind.Identifier, "records"), new InferredType(), SymbolFlags.None, null, false)],
                new LongType(), TokenKind.SpeedSetMany),
            new NativeProcedureDefinition(-1, publicFuncFlag, T(TokenKind.SpeedSetMany, "SETMANY"),
                [
                    new Parameter(-1, T(TokenKind.Identifier, "area"), new StringType(), SymbolFlags.None, null, false),
                    new Parameter(-1, T(TokenKind.Identifier, "records"), new InferredType(), SymbolFlags.None, null, false)
                ],
                new LongType(), TokenKind.SpeedSetMany),
        };

        RegisterBuiltinNamespace(namespaceName, procedures, ImmutableDictionary<string, DataType>.Empty);
    }
}
