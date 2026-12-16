// FILE: Interpreter.StdLib.World.cs
// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: World — namespace 'WORLD' (motore 3D)
 * 6 funzioni | 1 comando | 0 tipi | 0 costanti
 *
 * FUNZIONI (6): MOVING, LIGHTNOW, TIME, FLOORZ, CEILZ, HOLES
 * COMANDO (1): WORLD (LOAD | CLOSE | TICK | SECMOVE | HEIGHT | ANIM | SCROLL | LIGHTFX | LAMP | PORTALHOLE)
 * ==== GMB-STDLIB-AUDIT-END ==== */

namespace Basic;

public sealed partial class StdLib
{
    // ========================================================================
    // --- WORLD NAMESPACE (motore 3D) ---
    // ========================================================================

    /// <summary>
    /// Registra il dominio <c>WORLD</c>: un comando legacy (tutti i verbi, dispatcher nel parser)
    /// e le sei LETTURE qualificate. Non c'è logica qui: ogni lettura è un builtin che i
    /// backend inoltrano alla facciata <c>gmb_world_*</c> del runtime C (CommonLib.World3DNative
    /// per le gambe gestite, chiamata diretta per VM/C e C99Native) — una sola sorgente di stato.
    /// </summary>
    private void CreateWorldNamespace()
    {
        const string namespaceName = "WORLD";
        const SymbolFlags publicFlag = SymbolFlags.IsPublic | SymbolFlags.IsFunction;
        const SymbolFlags noFlags = SymbolFlags.None;

        // --- comando: WORLD LOAD|CLOSE|TICK|SECMOVE|HEIGHT|ANIM|SCROLL|LIGHTFX|LAMP|PORTALHOLE ---
        // I verbi sono sottomandi del dispatcher: il comando è UNO solo (nessuna parentesi, §1).
        RegisterCommand(TokenKind.World, "WORLD", namespaceName, Parser.DispatchWorldStatement);

        // Le 6 letture sono FFI in shared/include/world.inc (dylib `gmb_3d`,
        // istanza unica: comandi e FFI condividono lo stato). Richiedono IMPORT WORLD.
        // Il COMANDO resta builtin (dispatcher nel parser).
        RegisterBuiltinNamespace(namespaceName, [], new Dictionary<string, DataType>(StringComparer.OrdinalIgnoreCase));
    }
}
