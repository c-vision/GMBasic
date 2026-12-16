// FILE: Interpreter.IlBackendCodegen.Partial.IlProgramCompiler.Scene.cs
// Comandi del dominio SCENE (motore 3D, renderer mesh) sulla gamba IL: ogni verbo è UNA chiamata a
// un metodo di IlRuntime, che inoltra alla facciata gmb_scene_* (CommonLib.Scene3DNative). Nessuna
// copia della scena nel managed: la geometria e il target esistono solo nel runtime C (§0bis).

using System;
using System.Reflection.Emit;
using Basic;
using Compiler;

namespace Basic.IlBackend;

public sealed partial class IlProgramCompiler
{
    private void EmitSceneCommandStatement(SceneCommandStmt stmt)
    {
        var a = stmt.Arguments;

        switch (stmt.Command.Kind)
        {
            case TokenKind.SceneReset:
                RequireSceneArgs(stmt, 0, "SCENE RESET");
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneReset)));
                return;

            // SCENE v2: azzera geometria e thing (camera, target e impostazioni restano).
            case TokenKind.SceneClear:
                RequireSceneArgs(stmt, 0, "SCENE CLEAR non accetta argomenti");
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneClear)));
                return;

            case TokenKind.SceneView:
                // Due forme, un verbo: 3 = target e fov; 5 = anche l'origine (x, y) della
                // copia nella pagina 2D (scissor ai bordi).
                if (a.Length == 5)
                {
                    EmitInt64Argument(a[0]);
                    EmitInt64Argument(a[1]);
                    EmitInt64Argument(a[2]);
                    EmitInt64Argument(a[3]);
                    EmitDoubleArgument(a[4]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneViewAt)));
                    return;
                }
                if (a.Length == 4)
                {
                    EmitInt64Argument(a[0]);
                    EmitInt64Argument(a[1]);
                    EmitDoubleArgument(a[2]);
                    EmitDoubleArgument(a[3]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneViewFar)));
                    return;
                }
                RequireSceneArgs(stmt, 3, "SCENE VIEW w, h, fov | x, y, w, h, fov | w, h, fov, far");
                EmitInt64Argument(a[0]);
                EmitInt64Argument(a[1]);
                EmitDoubleArgument(a[2]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneView)));
                return;

            case TokenKind.SceneDebug:
                RequireSceneArgs(stmt, 1, "SCENE DEBUG 0..3");
                EmitInt64Argument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneDebug)));
                return;

            case TokenKind.SceneShadows:
                RequireSceneArgs(stmt, 1, "SCENE SHADOWS 0..2");
                EmitInt64Argument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneShadows)));
                return;

            case TokenKind.SceneFx:
                RequireSceneArgs(stmt, 1, "SCENE FX 0..3");
                EmitInt64Argument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneFx)));
                return;

            // M-PARTICLE: slot intero e sette decimali (posizione, lato, colore).
            case TokenKind.SceneParticle:
                RequireSceneArgs(stmt, 8, "SCENE PARTICLE n, x, y, z, size, r, g, b");
                EmitInt64Argument(a[0]);
                for (int i = 1; i < 8; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneParticle)));
                return;

            // P10 — terreno georeferenziato (piano §P10.2).
            case TokenKind.SceneTerrainReset:
                RequireSceneArgs(stmt, 0, "SCENE TERRAIN RESET");
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainReset)));
                return;

            case TokenKind.SceneTerrainGrid:
                RequireSceneArgs(stmt, 5, "SCENE TERRAIN GRID n, minlon, minlat, maxlon, maxlat");
                EmitInt64Argument(a[0]);
                EmitDoubleArgument(a[1]);
                EmitDoubleArgument(a[2]);
                EmitDoubleArgument(a[3]);
                EmitDoubleArgument(a[4]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainGrid)));
                return;

            case TokenKind.SceneTerrainNode:
                RequireSceneArgs(stmt, 3, "SCENE TERRAIN NODE i, j, z");
                EmitInt64Argument(a[0]);
                EmitInt64Argument(a[1]);
                EmitDoubleArgument(a[2]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainNode)));
                return;

            case TokenKind.SceneTerrainOrigin:
                RequireSceneArgs(stmt, 3, "SCENE TERRAIN ORIGIN lon, lat, h");
                EmitDoubleArgument(a[0]);
                EmitDoubleArgument(a[1]);
                EmitDoubleArgument(a[2]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainOrigin)));
                return;

            case TokenKind.SceneTerrainTile:
                RequireSceneArgs(stmt, 3, "SCENE TERRAIN TILE lod, x, y");
                EmitInt64Argument(a[0]);
                EmitInt64Argument(a[1]);
                EmitInt64Argument(a[2]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainTile)));
                return;

            // P10.3 — selezione LOD e residenza automatica.
            case TokenKind.SceneTerrainSse:
                RequireSceneArgs(stmt, 1, "SCENE TERRAIN SSE pixels");
                EmitDoubleArgument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainSse)));
                return;

            case TokenKind.SceneTerrainResident:
                RequireSceneArgs(stmt, 1, "SCENE TERRAIN RESIDENT n");
                EmitInt64Argument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainResident)));
                return;

            case TokenKind.SceneTerrainUpdate:
                RequireSceneArgs(stmt, 0, "SCENE TERRAIN UPDATE");
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainUpdate)));
                return;

            // P10.4 — morphing quantizzato e skirts.
            case TokenKind.SceneTerrainMorph:
                RequireSceneArgs(stmt, 1, "SCENE TERRAIN MORPH on|off");
                EmitInt64Argument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainMorph)));
                return;

            case TokenKind.SceneTerrainMorphFactor:
                RequireSceneArgs(stmt, 1, "SCENE TERRAIN MORPHFACTOR t");
                EmitDoubleArgument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainMorphFactor)));
                return;

            case TokenKind.SceneTerrainSkirt:
                RequireSceneArgs(stmt, 1, "SCENE TERRAIN SKIRT metri");
                EmitDoubleArgument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainSkirt)));
                return;

            // P10.5/P10.6 — lettori MBTiles/TMS/XYZ, codifica, cache e offline.
            case TokenKind.SceneTerrainSource:
                RequireSceneArgs(stmt, 2, "SCENE TERRAIN SOURCE kind$, path$");
                EmitStringArgument(a[0]);
                EmitStringArgument(a[1]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainSource)));
                return;

            case TokenKind.SceneTerrainEncoding:
                if (a.Length < 1 || a.Length > 2)
                    throw new NotSupportedException(
                        $"Backend IL: SCENE TERRAIN ENCODING k [, scale] — ricevuti {a.Length} argomenti.");
                EmitInt64Argument(a[0]);
                if (a.Length == 2) EmitDoubleArgument(a[1]); else _il.Emit(OpCodes.Ldc_R8, 1.0);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainEncoding)));
                return;

            case TokenKind.SceneTerrainCache:
                if (a.Length < 1 || a.Length > 2)
                    throw new NotSupportedException(
                        $"Backend IL: SCENE TERRAIN CACHE dir$ [, MB] — ricevuti {a.Length} argomenti.");
                EmitStringArgument(a[0]);
                /* −1 = «lascia il budget com'è» (o 256 MB al primo uso). */
                if (a.Length == 2) EmitDoubleArgument(a[1]); else _il.Emit(OpCodes.Ldc_R8, -1.0);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainCache)));
                return;

            case TokenKind.SceneTerrainOffline:
                RequireSceneArgs(stmt, 1, "SCENE TERRAIN OFFLINE on|off");
                EmitInt64Argument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainOffline)));
                return;

            // Resti di P10 — griglia della piramide e campo in blocco.
            case TokenKind.SceneTerrainProfile:
                if (a.Length < 1 || a.Length > 2)
                    throw new NotSupportedException(
                        $"Backend IL: SCENE TERRAIN PROFILE mode [, maxlod] — ricevuti {a.Length} argomenti.");
                EmitInt64Argument(a[0]);
                if (a.Length == 2) EmitInt64Argument(a[1]); else _il.Emit(OpCodes.Ldc_I8, 18L);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainProfile)));
                return;

            case TokenKind.SceneTerrainHeightfield:
                RequireSceneArgs(stmt, 2, "SCENE TERRAIN HEIGHTFIELD n, z()");
                EmitInt64Argument(a[0]);
                // Il vettore delle quote: un array DOUBLE già materializzato sulla pila.
                EmitExpression(a[1]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainHeightfield)));
                return;

            // P11.1b — immagine del terreno: percorso da solo (box = extent del campo)
            // oppure percorso e i quattro lati del box geografico.
            case TokenKind.SceneTerrainImage:
                if (a.Length != 1 && a.Length != 5)
                    throw new NotSupportedException(
                        $"Backend IL: SCENE TERRAIN IMAGE \"file.png\" [, west, south, east, north] — ricevuti {a.Length} argomenti.");
                EmitStringArgument(a[0]);
                _il.Emit(OpCodes.Ldc_I8, a.Length == 5 ? 1L : 0L);
                for (int k = 1; k <= 4; k++)
                {
                    if (a.Length == 5) EmitDoubleArgument(a[k]);
                    else _il.Emit(OpCodes.Ldc_R8, 0.0);
                }
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainImage)));
                return;

            // P11.2 — finestra della riancoratura dell'origine ENU (km, 0 = spenta).
            case TokenKind.SceneTerrainReanchor:
                if (a.Length != 1)
                    throw new NotSupportedException("Backend IL: SCENE TERRAIN REANCHOR km — un argomento.");
                EmitDoubleArgument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainReanchor)));
                return;

            // P11.4 — ombra del rilievo: flag on|off (0/1).
            case TokenKind.SceneTerrainShadow:
                RequireSceneArgs(stmt, 1, "SCENE TERRAIN SHADOW on|off");
                EmitInt64Argument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainShadow)));
                return;

            // P11.5 — acqua: quota z e colore facoltativo (-1 = default).
            case TokenKind.SceneTerrainWater:
                if (a.Length < 1 || a.Length > 2)
                    throw new NotSupportedException(
                        $"Backend IL: SCENE TERRAIN WATER z [, colore] — ricevuti {a.Length} argomenti.");
                EmitDoubleArgument(a[0]);
                if (a.Length == 2) EmitInt64Argument(a[1]); else _il.Emit(OpCodes.Ldc_I8, -1L);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainWater)));
                return;

            // P11.6 — normal map / dettaglio: PNG e periodo facoltativo (-1 = 64 m).
            case TokenKind.SceneTerrainDetail:
                if (a.Length < 1 || a.Length > 2)
                    throw new NotSupportedException(
                        $"Backend IL: SCENE TERRAIN DETAIL \"file.png\" [, metri] — ricevuti {a.Length} argomenti.");
                EmitStringArgument(a[0]);
                if (a.Length == 2) EmitDoubleArgument(a[1]); else _il.Emit(OpCodes.Ldc_R8, -1.0);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainDetail)));
                return;

            // P11.7 — scrittura del rilievo in un tile XYZ/TMS: path facoltativo ("" = sorgente).
            case TokenKind.SceneTerrainBaketile:
                if (a.Length < 3 || a.Length > 4)
                    throw new NotSupportedException(
                        $"Backend IL: SCENE TERRAIN BAKETILE lod, x, y [, path$] — ricevuti {a.Length} argomenti.");
                EmitInt64Argument(a[0]);
                EmitInt64Argument(a[1]);
                EmitInt64Argument(a[2]);
                if (a.Length == 4) EmitStringArgument(a[3]); else _il.Emit(OpCodes.Ldstr, "");
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainBaketile)));
                return;

            // P11.8 — ondulazione del geoide: flag on|off (0/1).
            case TokenKind.SceneTerrainGeoid:
                RequireSceneArgs(stmt, 1, "SCENE TERRAIN GEOID on|off");
                EmitInt64Argument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainGeoid)));
                return;

            // P11.9 — tile vettoriali: GeoJSON proiettato sul rilievo.
            case TokenKind.SceneTerrainVector:
                RequireSceneArgs(stmt, 1, "SCENE TERRAIN VECTOR \"file.json\"");
                EmitStringArgument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTerrainVector)));
                return;

            // PH — renderer hardware: scelta esplicita (default auto), zero argomenti.
            case TokenKind.SceneHardware:
                RequireSceneArgs(stmt, 0, "SCENE HARDWARE non accetta argomenti");
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneHardware)));
                return;

            case TokenKind.SceneSoftware:
                RequireSceneArgs(stmt, 0, "SCENE SOFTWARE non accetta argomenti");
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneSoftware)));
                return;

            case TokenKind.SceneTexture:
                // Due forme, un verbo: numero = scacchiera procedurale, stringa = PNG su disco.
                // La scelta e' nel TIPO dell'espressione (stessa regola del frontend C, che usa
                // etype()): una variabile `p$` o un letterale stringa vanno al file.
                // SCENE v2: 2 argomenti = handle dello slot (1..8) e la stessa sorgente.
                if (a.Length == 2)
                {
                    EmitInt64Argument(a[0]);
                    if (Parser.IsStringExpression(a[1]))
                    {
                        EmitStringArgument(a[1]);
                        _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTextureSlotFile)));
                    }
                    else
                    {
                        EmitInt64Argument(a[1]);
                        _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTextureSlot)));
                    }
                    return;
                }
                RequireSceneArgs(stmt, 1, "SCENE TEXTURE celle | \"file.png\" | n, <sorgente>");
                if (Parser.IsStringExpression(a[0]))
                {
                    EmitStringArgument(a[0]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTextureFile)));
                }
                else
                {
                    EmitInt64Argument(a[0]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTexture)));
                }
                return;

            case TokenKind.SceneObject:
                if (a.Length == 5)
                {
                    for (int i = 0; i < 5; i++) EmitInt64Argument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneObjectFlags)));
                    return;
                }
                // SCENE v2: 1 argomento = rende corrente l'oggetto `o` (1..nobj);
                // 2 = lo rende corrente e ne imposta i flag M-FLAGS.
                if (a.Length == 2)
                {
                    EmitInt64Argument(a[0]);
                    EmitInt64Argument(a[1]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneObjectFlagsSel)));
                    return;
                }
                if (a.Length == 1)
                {
                    EmitInt64Argument(a[0]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneObjectSel)));
                    return;
                }
                RequireSceneArgs(stmt, 3, "SCENE OBJECT r, g, b [, flags [, luce]] | o [, flags]");
                EmitInt64Argument(a[0]);
                EmitInt64Argument(a[1]);
                EmitInt64Argument(a[2]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneObject)));
                return;

            case TokenKind.SceneVertex:
                if (a.Length == 8)
                {
                    for (int i = 0; i < 8; i++) EmitDoubleArgument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneVertexN)));
                    return;
                }
                // SCENE v2: 6/9 argomenti = il primo è l'oggetto `o` (1..nobj); la forma a 9
                // porta anche la normale MONDO.
                if (a.Length == 9)
                {
                    EmitInt64Argument(a[0]);
                    for (int i = 1; i < 9; i++) EmitDoubleArgument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneVertexNO)));
                    return;
                }
                if (a.Length == 6)
                {
                    EmitInt64Argument(a[0]);
                    for (int i = 1; i < 6; i++) EmitDoubleArgument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneVertexO)));
                    return;
                }
                RequireSceneArgs(stmt, 5, "SCENE VERTEX x, y, z, u, v [, nx, ny, nz] | o, x, y, z, u, v [, nx, ny, nz]");
                for (int i = 0; i < 5; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneVertex)));
                return;

            case TokenKind.SceneQuad:
                RequireSceneArgs(stmt, 4, "SCENE QUAD a, b, c, d");
                for (int i = 0; i < 4; i++) EmitInt64Argument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneQuad)));
                return;

            case TokenKind.SceneBox:
                // SCENE v2: 7 argomenti = il primo è l'oggetto `o` (1..nobj).
                if (a.Length == 7)
                {
                    EmitInt64Argument(a[0]);
                    for (int i = 1; i < 7; i++) EmitDoubleArgument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneBoxO)));
                    return;
                }
                RequireSceneArgs(stmt, 6, "SCENE BOX x0, y0, z0, x1, y1, z1 | o, x0, y0, z0, x1, y1, z1");
                for (int i = 0; i < 6; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneBox)));
                return;

            // SCENE v2: 4 argomenti = oggetto corrente, 5 = oggetto esplicito (1..nobj);
            // più la faccia singola e i due verbi per oggetto (visibilità, luce base).
            case TokenKind.SceneObjPos:
                if (a.Length == 5)
                {
                    EmitInt64Argument(a[0]);
                    for (int i = 1; i < 5; i++) EmitDoubleArgument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneObjPosO)));
                    return;
                }
                RequireSceneArgs(stmt, 4, "SCENE OBJPOS x, y, z, yaw");
                for (int i = 0; i < 4; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneObjPos)));
                return;

            case TokenKind.SceneFace:
                RequireSceneArgs(stmt, 4, "SCENE FACE o, a, b, c");
                for (int i = 0; i < 4; i++) EmitInt64Argument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneFace)));
                return;

            case TokenKind.SceneObjShow:
                RequireSceneArgs(stmt, 2, "SCENE OBJSHOW o, on|off");
                EmitInt64Argument(a[0]);
                EmitInt64Argument(a[1]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneObjShow)));
                return;

            case TokenKind.SceneObjLight:
                RequireSceneArgs(stmt, 2, "SCENE OBJLIGHT o, livello");
                EmitInt64Argument(a[0]);
                EmitInt64Argument(a[1]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneObjLight)));
                return;

            case TokenKind.SceneCamera:
                if (a.Length == 6)
                {
                    // M-TILT: camera con roll attorno alla direzione di vista.
                    for (int i = 0; i < 6; i++) EmitDoubleArgument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneCameraRoll)));
                    return;
                }
                RequireSceneArgs(stmt, 5, "SCENE CAMERA x, y, z, yaw, pitch");
                for (int i = 0; i < 5; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneCamera)));
                return;

            // Flag di materiale (idea #5): stessa forma per tutti e tre (un argomento numerico
            // 0/1, il parser ha già convertito la parola ON/OFF), cambia solo la facciata C.
            case TokenKind.SceneSmooth:
            case TokenKind.SceneAlpha:
            case TokenKind.SceneTwoSided:
            case TokenKind.SceneAa:
            case TokenKind.ScenePick:
            {
                RequireSceneArgs(stmt, 1, "SCENE SMOOTH|ALPHA|TWOSIDED|AA|PICK on|off");
                EmitInt64Argument(a[0]);
                string method = stmt.Command.Kind switch
                {
                    TokenKind.SceneSmooth => nameof(IlRuntime.SceneSmooth),
                    TokenKind.SceneAlpha => nameof(IlRuntime.SceneAlpha),
                    TokenKind.SceneAa => nameof(IlRuntime.SceneAa),
                    TokenKind.ScenePick => nameof(IlRuntime.ScenePickEnable),
                    _ => nameof(IlRuntime.SceneTwoSided)
                };
                _il.Emit(OpCodes.Call, RuntimeMethod(method));
                return;
            }

            case TokenKind.SceneLight:
                if (a.Length == 7)
                {
                    // M-LIGHT-COLOR: direzionale con il colore della luce (r, g, b).
                    for (int i = 0; i < 3; i++) EmitDoubleArgument(a[i]);
                    EmitInt64Argument(a[3]);
                    for (int i = 4; i < 7; i++) EmitDoubleArgument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneLightColor)));
                    return;
                }
                RequireSceneArgs(stmt, 4, "SCENE LIGHT dx, dy, dz, livello");
                for (int i = 0; i < 3; i++) EmitDoubleArgument(a[i]);
                EmitInt64Argument(a[3]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneLight)));
                return;

            // P5: superficie interattiva (specifica §3.3).
            case TokenKind.SceneZone:
                if (a.Length == 8)
                {
                    EmitInt64Argument(a[0]);
                    for (int i = 1; i < 7; i++) EmitDoubleArgument(a[i]);
                    EmitStringArgument(a[7]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneZone)));
                    return;
                }
                RequireSceneArgs(stmt, 7, "SCENE ZONE id, x1, y1, x2, y2, z1, z2");
                EmitInt64Argument(a[0]);
                for (int i = 1; i < 7; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Ldnull);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneZone)));
                return;

            case TokenKind.ScenePlayer:
                RequireSceneArgs(stmt, 4, "SCENE PLAYER raggio, altezza, occhio, step");
                for (int i = 0; i < 4; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ScenePlayer)));
                return;

            case TokenKind.SceneMove:
                RequireSceneArgs(stmt, 2, "SCENE MOVE avanti, destra");
                EmitDoubleArgument(a[0]);
                EmitDoubleArgument(a[1]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneMove)));
                return;

            case TokenKind.SceneTurn:
                if (a.Length < 1 || a.Length > 2)
                    throw new NotSupportedException("Backend IL: SCENE TURN dyaw [, dpitch].");
                EmitDoubleArgument(a[0]);
                if (a.Length == 2) EmitDoubleArgument(a[1]); else _il.Emit(OpCodes.Ldc_R8, 0.0);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTurn)));
                return;

            case TokenKind.SceneLift:
                RequireSceneArgs(stmt, 1, "SCENE LIFT dy");
                EmitDoubleArgument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneLift)));
                return;

            // P5/M-KEY: chiave TRS (primo argomento = indice oggetto, poi sei numeri)
            // e tempo di scena.
            case TokenKind.SceneKey:
                RequireSceneArgs(stmt, 8, "SCENE KEY o, t, x, y, z, yaw, pitch, roll");
                EmitInt64Argument(a[0]);
                for (int i = 1; i < 8; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneKey)));
                return;

            case TokenKind.SceneTime:
                RequireSceneArgs(stmt, 1, "SCENE TIME t");
                EmitDoubleArgument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneTime)));
                return;

            // P5/M-LOD: oggetto, distanza in unità mondo, mesh sostitutiva (primo e
            // terzo argomento sono indici oggetto, il secondo è un numero).
            case TokenKind.SceneLod:
                RequireSceneArgs(stmt, 3, "SCENE LOD o, dist, mesh");
                EmitInt64Argument(a[0]);
                EmitDoubleArgument(a[1]);
                EmitInt64Argument(a[2]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneLod)));
                return;

            // P5/M-INST: oggetto e sorgente, entrambi indici oggetto (1..nobj).
            case TokenKind.SceneInstance:
                RequireSceneArgs(stmt, 2, "SCENE INSTANCE o, src");
                EmitInt64Argument(a[0]);
                EmitInt64Argument(a[1]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneInstance)));
                return;

            // P5/M-SKIN: scheletro (1 argomento intero), posa di un osso (osso
            // intero + TRS, 5 o 7 argomenti) e peso di un vertice (tre interi e
            // un decimale).
            case TokenKind.SceneBones:
                RequireSceneArgs(stmt, 1, "SCENE BONES n");
                EmitInt64Argument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneBones)));
                return;

            case TokenKind.ScenePoseBone:
                if (a.Length == 7)
                {
                    RequireSceneArgs(stmt, 7, "SCENE POSEBONE b, x, y, z, yaw, pitch, roll");
                    EmitInt64Argument(a[0]);
                    for (int i = 1; i < 7; i++) EmitDoubleArgument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ScenePoseBoneTrs)));
                    return;
                }
                RequireSceneArgs(stmt, 5, "SCENE POSEBONE b, x, y, z, yaw");
                EmitInt64Argument(a[0]);
                for (int i = 1; i < 5; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ScenePoseBone)));
                return;

            case TokenKind.SceneWeight:
                RequireSceneArgs(stmt, 4, "SCENE WEIGHT o, v, bone, w");
                EmitInt64Argument(a[0]);
                EmitInt64Argument(a[1]);
                EmitInt64Argument(a[2]);
                EmitDoubleArgument(a[3]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneWeight)));
                return;

            // P5/M-SKIN-KEY: osso e tempo interi, poi la TRS (6 o 8 argomenti).
            case TokenKind.SceneAnim:
                if (a.Length == 8)
                {
                    RequireSceneArgs(stmt, 8, "SCENE ANIM b, t, x, y, z, yaw, pitch, roll");
                    EmitInt64Argument(a[0]);
                    for (int i = 1; i < 8; i++) EmitDoubleArgument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneAnimTrs)));
                    return;
                }
                RequireSceneArgs(stmt, 6, "SCENE ANIM b, t, x, y, z, yaw");
                EmitInt64Argument(a[0]);
                for (int i = 1; i < 6; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneAnim)));
                return;

            // P6/M-SND: slot intero e sette decimali, stessa forma di SCENE KEY.
            case TokenKind.SceneSound:
                RequireSceneArgs(stmt, 8, "SCENE SOUND n, freq, dur, x, y, z, dist, vol");
                EmitInt64Argument(a[0]);
                for (int i = 1; i < 8; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneSound)));
                return;

            case TokenKind.ScenePresent:
                RequireSceneArgs(stmt, 0, "SCENE PRESENT non accetta argomenti");
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ScenePresent)));
                return;

            // P4: lampade, fog, FAR, cielo, colormap, thing.
            case TokenKind.SceneLamp:
                if (a.Length == 10)
                {
                    EmitInt64Argument(a[0]);
                    for (int i = 1; i < 10; i++) EmitDoubleArgument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneLampSpot)));
                    return;
                }
                RequireSceneArgs(stmt, 6, "SCENE LAMP n, x, y, z, raggio, quantità");
                EmitInt64Argument(a[0]);
                for (int i = 1; i < 6; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneLamp)));
                return;

            case TokenKind.SceneFog:
                if (a.Length == 4)
                {
                    for (int i = 0; i < 4; i++) EmitDoubleArgument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneFogColor)));
                    return;
                }
                RequireSceneArgs(stmt, 1, "SCENE FOG distanza [, r, g, b]");
                EmitDoubleArgument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneFog)));
                return;

            case TokenKind.SceneFar:
                RequireSceneArgs(stmt, 1, "SCENE FAR distanza");
                EmitDoubleArgument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneFar)));
                return;

            case TokenKind.SceneSky:
                RequireSceneArgs(stmt, 2, "SCENE SKY repeat, shift");
                EmitDoubleArgument(a[0]);
                EmitDoubleArgument(a[1]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneSky)));
                return;

            case TokenKind.SceneColormap:
                RequireSceneArgs(stmt, 0, "SCENE COLORMAP non accetta argomenti");
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneColorMap)));
                return;

            case TokenKind.SceneThing:
                RequireSceneArgs(stmt, 6, "SCENE THING n, x, y, z, w, h");
                EmitInt64Argument(a[0]);
                for (int i = 1; i < 6; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneThing)));
                return;

            // SCENE v2 — verbi per-thing (seconda parola del verbo, normalizzata nel parser).
            case TokenKind.SceneThingPos:
                RequireSceneArgs(stmt, 4, "SCENE THING POS n, x, y, z");
                EmitInt64Argument(a[0]);
                for (int i = 1; i < 4; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneThingPos)));
                return;

            case TokenKind.SceneThingTex:
                RequireSceneArgs(stmt, 2, "SCENE THING TEX n, tex");
                EmitInt64Argument(a[0]);
                EmitInt64Argument(a[1]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneThingTex)));
                return;

            case TokenKind.SceneThingOff:
                RequireSceneArgs(stmt, 3, "SCENE THING OFF n, uo, vo");
                EmitInt64Argument(a[0]);
                EmitDoubleArgument(a[1]);
                EmitDoubleArgument(a[2]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneThingOff)));
                return;

            case TokenKind.SceneThingLight:
                RequireSceneArgs(stmt, 2, "SCENE THING LIGHT n, livello");
                EmitInt64Argument(a[0]);
                EmitInt64Argument(a[1]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneThingLight)));
                return;

            case TokenKind.SceneThingTrans:
                RequireSceneArgs(stmt, 2, "SCENE THING TRANS n, on|off");
                EmitInt64Argument(a[0]);
                EmitInt64Argument(a[1]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneThingTrans)));
                return;

            case TokenKind.SceneThingMove:
                RequireSceneArgs(stmt, 4, "SCENE THING MOVE n, dx, dy, dz");
                EmitInt64Argument(a[0]);
                for (int i = 1; i < 4; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneThingMove)));
                return;

            case TokenKind.SceneRender:
                RequireSceneArgs(stmt, 0, "SCENE RENDER");
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneRender)));
                return;

            case TokenKind.SceneSave:
                RequireSceneArgs(stmt, 1, "SCENE SAVE path$");
                EmitStringArgument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneSave)));
                return;

            // P8/M-LINE: sei decimali, preceduti dall'oggetto 1..nobj nella forma
            // esplicita (7 argomenti) — la stessa regola di BOX.
            case TokenKind.SceneLine:
                if (a.Length == 7)
                {
                    EmitInt64Argument(a[0]);
                    for (int i = 1; i < 7; i++) EmitDoubleArgument(a[i]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneLineO)));
                    return;
                }
                RequireSceneArgs(stmt, 6, "SCENE LINE x1, y1, z1, x2, y2, z2");
                for (int i = 0; i < 6; i++) EmitDoubleArgument(a[i]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneLine)));
                return;

            // P8/M-MESH: percorso (stringa) e, facoltativo, l'oggetto 1..nobj.
            // Due metodi del runtime come KEY/ANIM/LAMP: la forma con l'oggetto ha
            // il suo, non un `o = 0` che significherebbe "oggetto corrente".
            case TokenKind.SceneLoad:
                if (a.Length == 2)
                {
                    RequireSceneArgs(stmt, 2, "SCENE LOAD \"file\", o");
                    EmitStringArgument(a[0]);
                    EmitInt64Argument(a[1]);
                    _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneLoadObj)));
                    return;
                }
                RequireSceneArgs(stmt, 1, "SCENE LOAD \"file\"");
                EmitStringArgument(a[0]);
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneLoad)));
                return;

            default:
                throw new NotSupportedException($"Backend IL: comando SCENE '{stmt.Command.Kind}' non supportato.");
        }
    }

    // --- letture (funzioni) ----------------------------------------------------------------

    /// <summary>SCENE.VERTS() e simili: nessun argomento, risultato double.</summary>
    private void EmitSceneReadNoArg(BuiltinFunctionCallExpr expr, string methodName)
    {
        if (expr.Args.Length != 0)
            throw new NotSupportedException($"Backend IL: {expr.OriginalToken.Lexeme} non accetta argomenti.");
        _il.Emit(OpCodes.Call, RuntimeMethod(methodName));
    }

    /// <summary>SCENE.FLOORAT/CEILAT/ZONE(x, y, z): tre argomenti double, risultato double.</summary>
    private void EmitSceneReadPoint(BuiltinFunctionCallExpr expr, string methodName)
    {
        if (expr.Args.Length != 3)
            throw new NotSupportedException($"Backend IL: {expr.OriginalToken.Lexeme} richiede 3 argomenti (x, y, z).");
        for (int i = 0; i < 3; i++) EmitDoubleArgument(expr.Args[i]);
        _il.Emit(OpCodes.Call, RuntimeMethod(methodName));
    }

    /// <summary>SCENE.ZONETAG(id): un argomento intero, risultato stringa.</summary>
    private void EmitSceneReadZoneTag(BuiltinFunctionCallExpr expr)
    {
        if (expr.Args.Length != 1)
            throw new NotSupportedException("Backend IL: SCENE.ZONETAG richiede 1 argomento (id).");
        EmitInt64Argument(expr.Args[0]);
        _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.SceneZoneTag)));
    }

    /// <summary>SCENE.SHOOT/USE(argomento): un double, risultato double (P5/M-RAYS).</summary>
    private void EmitSceneReadOneDouble(BuiltinFunctionCallExpr expr, string methodName)
    {
        if (expr.Args.Length != 1)
            throw new NotSupportedException($"Backend IL: {expr.OriginalToken.Lexeme} richiede 1 argomento.");
        EmitDoubleArgument(expr.Args[0]);
        _il.Emit(OpCodes.Call, RuntimeMethod(methodName));
    }

    /// <summary>SCENE.STATS(nome$): un argomento stringa, risultato double (P5/M-STATS).</summary>
    private void EmitSceneReadOneString(BuiltinFunctionCallExpr expr, string methodName)
    {
        if (expr.Args.Length != 1)
            throw new NotSupportedException($"Backend IL: {expr.OriginalToken.Lexeme} richiede 1 argomento (nome).");
        EmitStringArgument(expr.Args[0]);
        _il.Emit(OpCodes.Call, RuntimeMethod(methodName));
    }

    /// <summary>SCENE.SEES(n): un id intero, risultato double (1/0/−1).</summary>
    private void EmitSceneReadOneLong(BuiltinFunctionCallExpr expr, string methodName)
    {
        if (expr.Args.Length != 1)
            throw new NotSupportedException($"Backend IL: {expr.OriginalToken.Lexeme} richiede 1 argomento (id).");
        EmitInt64Argument(expr.Args[0]);
        _il.Emit(OpCodes.Call, RuntimeMethod(methodName));
    }

    /// <summary>SCENE.PIXEL(x, y): due argomenti interi, risultato double.</summary>
    private void EmitSceneReadPixel(BuiltinFunctionCallExpr expr, string methodName)
    {
        if (expr.Args.Length != 2)
            throw new NotSupportedException($"Backend IL: {expr.OriginalToken.Lexeme} richiede 2 argomenti (x, y).");
        EmitInt64Argument(expr.Args[0]);
        EmitInt64Argument(expr.Args[1]);
        _il.Emit(OpCodes.Call, RuntimeMethod(methodName));
    }

    private static void RequireSceneArgs(SceneCommandStmt stmt, int n, string usage)
    {
        if (stmt.Arguments.Length != n)
            throw new NotSupportedException($"Backend IL: {usage} — ricevuti {stmt.Arguments.Length} argomenti.");
    }
}
