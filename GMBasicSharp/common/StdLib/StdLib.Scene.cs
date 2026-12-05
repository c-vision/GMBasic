// FILE: Interpreter.StdLib.Scene.cs
// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: Scene — namespace 'SCENE' (motore 3D, renderer mesh)
 * 29 funzioni | 1 comando | 0 tipi | 0 costanti
 *
 * FUNZIONI (29): VERTS, TRIS, DRAWN, CULLED, PIXELS, HASH, PIXEL, PICK, X, Y, Z, EYE, YAW,
 *                PITCH, HIT, FLOORAT, CEILAT, ZONE, ZONETAG, SHOOT, SHOTKIND, SHOTOBJ,
 *                SHOTDIST, SHOTX, SHOTY, SHOTZ, USE, SEES, STATS
 * COMANDO (1): SCENE (RESET | CLEAR | VIEW | TEXTURE | OBJECT | VERTEX | QUAD | BOX | FACE |
 *                    OBJPOS | OBJSHOW | OBJLIGHT | CAMERA | PLAYER | MOVE | TURN | LIFT | ZONE |
 *                    LIGHT | LAMP | FOG | FAR | SKY | COLORMAP | THING | SMOOTH | ALPHA |
 *                    TWOSIDED | PICK | RENDER | PRESENT | SAVE)
 * ==== GMB-STDLIB-AUDIT-END ==== */

namespace Basic;

public sealed partial class StdLib
{
    // ========================================================================
    // --- SCENE NAMESPACE (motore 3D, renderer mesh — P3) ---
    // ========================================================================

    /// <summary>
    /// Registra il dominio <c>SCENE</c>: un comando legacy (tutti i verbi, dispatcher nel parser)
    /// e le sette LETTURE qualificate della scena mesh. Non c'è logica qui: ogni lettura è un
    /// builtin che i backend inoltrano alla facciata <c>gmb_scene_*</c> del runtime C
    /// (CommonLib.Scene3DNative per le gambe gestite, chiamata diretta per VM/C e C99Native) —
    /// una sola sorgente di stato, come per WORLD (§0bis).
    /// </summary>
    private void CreateSceneNamespace()
    {
        const string namespaceName = "SCENE";
        const SymbolFlags publicFlag = SymbolFlags.IsPublic | SymbolFlags.IsFunction;
        const SymbolFlags noFlags = SymbolFlags.None;

        // --- comando: SCENE RESET|VIEW|TEXTURE|OBJECT|VERTEX|QUAD|BOX|OBJPOS|CAMERA|RENDER|SAVE ---
        // I verbi sono sottomandi del dispatcher: il comando è UNO solo (nessuna parentesi, §1).
        RegisterCommand(TokenKind.Scene, "SCENE", namespaceName, Parser.DispatchSceneStatement);

        // Le 31 letture sono FFI in shared/include/scene.inc (dylib `gmb_3d`,
        // istanza unica: comandi e FFI condividono lo stato). Richiedono IMPORT SCENE.
        // Il COMANDO resta builtin (dispatcher nel parser).
        RegisterBuiltinNamespace(namespaceName, [], new Dictionary<string, DataType>(StringComparer.OrdinalIgnoreCase));
    }
}
