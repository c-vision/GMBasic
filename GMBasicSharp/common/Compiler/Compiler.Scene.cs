// FILE: Interpreter.Compiler.Scene.cs
// Comandi del dominio SCENE (motore 3D, renderer mesh) verso la bytecode PCode: argomenti sullo
// stack e UNA syscall per verbo. Il caso è eseguito da PCodeProcessor.Syscalls (gamba PCode) e
// dalla tabella syscall di gmb_vm_core.c (gamba VM/C): entrambe inoltrano alla facciata
// gmb_scene_* del runtime C, che è la sola proprietaria della scena (§0bis).

namespace Compiler;

public sealed partial class Compiler
{
    /// <summary>Syscall del verbo SCENE. TokenKind come chiave, mai il lessema (§12).</summary>
    private static SysCall SceneSysCall(TokenKind kind, int argc) => kind switch
    {
        TokenKind.SceneReset => SysCall.SCENE_RESET,
        // SCENE v2: azzera geometria e thing (camera e impostazioni restano).
        TokenKind.SceneClear => SysCall.SCENE_CLEAR,
        // VIEW: 5 argomenti = origine (x, y) della copia nella pagina 2D + w, h, fov.
        TokenKind.SceneView => argc == 5 ? SysCall.SCENE_VIEW_AT
                               : argc == 4 ? SysCall.SCENE_VIEW_FAR
                               : SysCall.SCENE_VIEW,
        // TEXTURE a due argomenti = slot + sorgente: la variante stringa la sceglie il
        // chiamante (VisitSceneCommandStatement), perché qui l'arità da sola non basta.
        TokenKind.SceneTexture => SysCall.SCENE_TEXTURE,
        // OBJECT: 1 = rende corrente l'oggetto, 2 = anche i flag, 3 = tinta, 5 = tinta+flag+luce.
        TokenKind.SceneObject => argc switch
        {
            1 => SysCall.SCENE_OBJECT_SEL,
            2 => SysCall.SCENE_OBJECT_FLAGS_SEL,
            5 => SysCall.SCENE_OBJECT_FLAGS,
            _ => SysCall.SCENE_OBJECT
        },
        // VERTEX: 6/9 = oggetto esplicito (con normale nella forma a 9).
        TokenKind.SceneVertex => argc switch
        {
            9 => SysCall.SCENE_VERTEX_NO,
            8 => SysCall.SCENE_VERTEX_N,
            6 => SysCall.SCENE_VERTEX_O,
            _ => SysCall.SCENE_VERTEX
        },
        TokenKind.SceneQuad => SysCall.SCENE_QUAD,
        // BOX: 7 argomenti = oggetto esplicito.
        TokenKind.SceneBox => argc == 7 ? SysCall.SCENE_BOX_O : SysCall.SCENE_BOX,
        // SCENE v2: la forma a 5 argomenti nomina l'oggetto (1..nobj) e non tocca il corrente.
        TokenKind.SceneFace => SysCall.SCENE_FACE,
        TokenKind.SceneObjShow => SysCall.SCENE_OBJSHOW,
        TokenKind.SceneObjLight => SysCall.SCENE_OBJLIGHT,
        TokenKind.SceneObjPos => argc == 5 ? SysCall.SCENE_OBJPOS_O : SysCall.SCENE_OBJPOS,
        TokenKind.SceneCamera => SysCall.SCENE_CAMERA,
        TokenKind.SceneRender => SysCall.SCENE_RENDER,
        TokenKind.SceneSave => SysCall.SCENE_SAVE,
        TokenKind.SceneLight => SysCall.SCENE_LIGHT,
        TokenKind.SceneSmooth => SysCall.SCENE_SMOOTH,
        TokenKind.SceneAlpha => SysCall.SCENE_ALPHA,
        TokenKind.SceneTwoSided => SysCall.SCENE_TWOSIDED,
        TokenKind.ScenePresent => SysCall.SCENE_PRESENT,
        // P4: stesso verbo, due forme distinte per numero di argomenti.
        TokenKind.SceneLamp => argc == 10 ? SysCall.SCENE_LAMP_SPOT : SysCall.SCENE_LAMP,
        TokenKind.SceneFog => SysCall.SCENE_FOG,
        TokenKind.SceneFar => SysCall.SCENE_FAR,
        TokenKind.SceneSky => SysCall.SCENE_SKY,
        TokenKind.SceneColormap => SysCall.SCENE_COLORMAP,
        TokenKind.SceneThing => SysCall.SCENE_THING,
        // SCENE v2 — verbi per-thing (seconda parola del verbo, normalizzata nel parser).
        TokenKind.SceneThingPos => SysCall.SCENE_THING_POS,
        TokenKind.SceneThingTex => SysCall.SCENE_THING_TEX,
        TokenKind.SceneThingOff => SysCall.SCENE_THING_OFF,
        TokenKind.SceneThingLight => SysCall.SCENE_THING_LIGHT,
        TokenKind.SceneThingTrans => SysCall.SCENE_THING_TRANS,
        TokenKind.SceneThingMove => SysCall.SCENE_THING_MOVE,
        TokenKind.SceneAa => SysCall.SCENE_AA,
        TokenKind.SceneDebug => SysCall.SCENE_DEBUG,
        // M-SHADOWS: ombre della direzionale (0 spento, 1 dura, 2 PCF 2×2).
        TokenKind.SceneShadows => SysCall.SCENE_SHADOWS,
        // M-FX: post-effect sul frame (0 spento, 1 vignette, 2 FXAA, 3 entrambi).
        TokenKind.SceneFx => SysCall.SCENE_FX,
        // M-PARTICLE: particella billboard (slot, posizione, lato, colore).
        TokenKind.SceneParticle => SysCall.SCENE_PARTICLE,
        // P10 — terreno georeferenziato (piano §P10.2).
        TokenKind.SceneTerrainReset => SysCall.SCENE_TERRAIN_RESET,
        TokenKind.SceneTerrainGrid => SysCall.SCENE_TERRAIN_GRID,
        TokenKind.SceneTerrainNode => SysCall.SCENE_TERRAIN_NODE,
        TokenKind.SceneTerrainOrigin => SysCall.SCENE_TERRAIN_ORIGIN,
        TokenKind.SceneTerrainTile => SysCall.SCENE_TERRAIN_TILE,
        // P10.3 — selezione e residenza automatica.
        TokenKind.SceneTerrainSse => SysCall.SCENE_TERRAIN_SSE,
        TokenKind.SceneTerrainResident => SysCall.SCENE_TERRAIN_RESIDENT,
        TokenKind.SceneTerrainUpdate => SysCall.SCENE_TERRAIN_UPDATE,
        // P10.4 — morphing quantizzato e skirts.
        TokenKind.SceneTerrainMorph => SysCall.SCENE_TERRAIN_MORPH,
        TokenKind.SceneTerrainMorphFactor => SysCall.SCENE_TERRAIN_MORPHFACTOR,
        TokenKind.SceneTerrainSkirt => SysCall.SCENE_TERRAIN_SKIRT,
        // P10.5/P10.6 — lettori e cache su disco.
        TokenKind.SceneTerrainSource => SysCall.SCENE_TERRAIN_SOURCE,
        TokenKind.SceneTerrainEncoding => SysCall.SCENE_TERRAIN_ENCODING,
        TokenKind.SceneTerrainCache => SysCall.SCENE_TERRAIN_CACHE,
        TokenKind.SceneTerrainOffline => SysCall.SCENE_TERRAIN_OFFLINE,
        // Resti di P10 — griglia della piramide e campo in blocco.
        TokenKind.SceneTerrainProfile => SysCall.SCENE_TERRAIN_PROFILE,
        TokenKind.SceneTerrainHeightfield => SysCall.SCENE_TERRAIN_HEIGHTFIELD,
        // P11.1b — l'immagine del terreno (box facoltativo: la forma la decide l'arità).
        TokenKind.SceneTerrainImage => SysCall.SCENE_TERRAIN_IMAGE,
        // P11.2 — finestra della riancoratura dell'origine ENU.
        TokenKind.SceneTerrainReanchor => SysCall.SCENE_TERRAIN_REANCHOR,
        // P11.4 — ombra del rilievo.
        TokenKind.SceneTerrainShadow => SysCall.SCENE_TERRAIN_SHADOW,
        // P11.5 — acqua del terreno.
        TokenKind.SceneTerrainWater => SysCall.SCENE_TERRAIN_WATER,
        // P11.6 — normal map / dettaglio del terreno.
        TokenKind.SceneTerrainDetail => SysCall.SCENE_TERRAIN_DETAIL,
        // P11.7 — scrittura del rilievo in un tile XYZ/TMS.
        TokenKind.SceneTerrainBaketile => SysCall.SCENE_TERRAIN_BAKETILE,
        // P11.8 — ondulazione del geoide.
        TokenKind.SceneTerrainGeoid => SysCall.SCENE_TERRAIN_GEOID,
        // P11.9 — tile vettoriali.
        TokenKind.SceneTerrainVector => SysCall.SCENE_TERRAIN_VECTOR,
        // PH — renderer hardware: scelta esplicita (default auto).
        TokenKind.SceneHardware => SysCall.SCENE_HARDWARE,
        TokenKind.SceneSoftware => SysCall.SCENE_SOFTWARE,
        TokenKind.ScenePick => SysCall.SCENE_PICK,
        // P5: superficie interattiva.
        TokenKind.SceneZone => SysCall.SCENE_ZONE,
        TokenKind.ScenePlayer => SysCall.SCENE_PLAYER,
        TokenKind.SceneMove => SysCall.SCENE_MOVE,
        TokenKind.SceneTurn => SysCall.SCENE_TURN,
        TokenKind.SceneLift => SysCall.SCENE_LIFT,
        // P5/M-KEY: keyframe TRS e tempo di scena.
        TokenKind.SceneKey => SysCall.SCENE_KEY,
        TokenKind.SceneTime => SysCall.SCENE_TIME,
        // P5/M-LOD: livello di dettaglio per oggetto.
        TokenKind.SceneLod => SysCall.SCENE_LOD,
        // P5/M-INST: instancing per materiale.
        TokenKind.SceneInstance => SysCall.SCENE_INSTANCE,
        // P5/M-SKIN: scheletro, posa di un osso (5 o 7 argomenti) e pesi.
        TokenKind.SceneBones => SysCall.SCENE_BONES,
        TokenKind.ScenePoseBone => argc == 7 ? SysCall.SCENE_POSEBONE_TRS : SysCall.SCENE_POSEBONE,
        TokenKind.SceneWeight => SysCall.SCENE_WEIGHT,
        // P5/M-SKIN-KEY: chiave dell'osso (6 o 8 argomenti).
        TokenKind.SceneAnim => argc == 8 ? SysCall.SCENE_ANIM_TRS : SysCall.SCENE_ANIM,
        // P6/M-SND: sorgente audio posizionale (listener = camera).
        TokenKind.SceneSound => SysCall.SCENE_SOUND,
        // P8/M-MESH: modello nell'oggetto corrente, o in quello indicato (due codici).
        TokenKind.SceneLoad => argc == 2 ? SysCall.SCENE_LOAD_OBJ : SysCall.SCENE_LOAD,
        // P8/M-LINE: segmento nell'oggetto corrente, o in quello indicato (due codici).
        TokenKind.SceneLine => argc == 7 ? SysCall.SCENE_LINE_O : SysCall.SCENE_LINE,
        _ => throw new NotImplementedException($"SCENE: verbo '{kind}' non supportato dalla PCodeVM.")
    };

    /// <summary>
    /// Compila un comando SCENE: valuta gli argomenti (che restano sullo stack nell'ordine della
    /// sorgente) e chiama la syscall del verbo. I comandi non hanno valore di ritorno (§1): il
    /// codice di ritorno della facciata C non è leggibile dal BASIC.
    /// </summary>
    private void VisitSceneCommandStatement(SceneCommandStmt stmt)
    {
        foreach (var arg in stmt.Arguments)
            VisitExpression(arg);

        EmitByte((byte)OpCode.OP_SYSCALL);
        // TEXTURE a due argomenti: la variante la decide il TIPO della sorgente (stringa →
        // PNG su disco, numero → scacchiera), la stessa regola delle altre gambe.
        var sys = stmt.Command.Kind == TokenKind.SceneTexture && stmt.Arguments.Length == 2
            ? (Parser.IsStringExpression(stmt.Arguments[1])
                ? SysCall.SCENE_TEXTURE_SLOT_FILE
                : SysCall.SCENE_TEXTURE_SLOT)
            : SceneSysCall(stmt.Command.Kind, stmt.Arguments.Length);
        EmitSysCall(sys);
        EmitByte((byte)stmt.Arguments.Length);
    }
}
