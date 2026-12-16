// FILE: Interpreter.Parser.Stmt.Scene.cs
/*
------------------------------------------------------------------------------------------------------------------------
       DOMINIO SCENE (motore 3D, renderer mesh) — COMANDI LEGACY A SPAZIO
------------------------------------------------------------------------------------------------------------------------
`SCENE` è il namespace del renderer mesh. I suoi verbi sono COMANDI (§1): niente parentesi, verbo
dopo `SCENE`, argomenti separati da virgola. Le letture sono FUNZIONI qualificate con parentesi
(`SCENE.VERTS()`, `SCENE.PIXEL(x, y)`), registrate in StdLib.Scene.cs.

Forme (facciata `gmb_scene_*`, piano §4.2 ridotto a ciò che il kernel P3 espone):
   SCENE RESET                                 ' azzera geometria e camera
   SCENE VIEW w, h, fov                        ' target + campo visivo VERTICALE in gradi
   SCENE TEXTURE celle                         ' texture a scacchi procedurale (1..64 celle)
   SCENE TEXTURE "file.png"                    ' texture da PNG su disco (stesso verbo, argomento stringa)
   SCENE OBJECT r, g, b                        ' apre un oggetto e ne fissa la tinta
   SCENE VERTEX x, y, z, u, v                  ' vertice dell'oggetto corrente
   SCENE QUAD a, b, c, d                       ' due triangoli sui vertici dichiarati
   SCENE BOX x0, y0, z0, x1, y1, z1             ' 24 vertici, 12 triangoli, UV per faccia
   SCENE OBJPOS x, y, z, yaw                   ' posizione/rotazione dell'oggetto corrente
   SCENE CAMERA x, y, z, yaw, pitch            ' yaw 0 = sguardo verso +z, pitch < 0 = in basso
   SCENE LIGHT dx, dy, dz, livello              ' luce direzionale per faccia (dx,dy,dz verso la luce)
   SCENE SMOOTH on|off                         ' bilineare (default on) / nearest
   SCENE ALPHA on|off                          ' alpha-test: alpha 0 scartato (default on)
   SCENE TWOSIDED on|off                       ' niente back-face cull (default off)
   SCENE PICK on|off                           ' buffer di id per pixel, additivo (default off)
   SCENE PRESENT                               ' copia il target 3D nella pagina 2D corrente (GPM)
   SCENE RENDER                                ' rasterizza nel target
   SCENE SAVE path$                            ' PNG del frame corrente

NORMALIZZAZIONE DEL VERBO. `VIEW`, `TEXTURE`, `QUAD`, `BOX` e `SAVE` sono già parole del
linguaggio; `RESET`, `OBJECT`, `VERTEX`, `OBJPOS`, `CAMERA` e `RENDER` no, e riservarli
romperebbe i programmi che li usano come variabili. Il lessema del verbo si traduce quindi QUI,
una volta sola, nei TokenKind `Scene*` dedicati (stesso schema di `CLOCK FPS`): a valle — AST,
linker, compiler, emitter — il dispatch è per TokenKind, mai per lessema (§12).
------------------------------------------------------------------------------------------------------------------------
*/

using System.Collections.Immutable;

namespace Basic;

public sealed partial class Parser
{
    /// <summary>
    /// Dispatcher dei comandi del dominio <c>SCENE</c> (motore 3D, renderer mesh), sintassi legacy
    /// a spazio. Consuma la keyword <c>SCENE</c> e delega al verbo con il suo TokenKind dedicato.
    /// </summary>
    public static Stmt DispatchSceneStatement(Parser parser, string expectedNamespace)
    {
        parser.Consume(TokenKind.Scene, "Internal parser error: Expected 'SCENE' token.");
        var verb = parser.Peek();
        var kind = SceneVerbKind(verb);

        if (kind == TokenKind.Unknown)
            throw CreateError(verb, $"Sottocomando 'SCENE {verb.Lexeme}' non riconosciuto.");

        // Il verbo nel nodo porta il Kind DEDICATO: è la chiave di dispatch dei backend.
        var command = verb with { Kind = kind };
        parser.Advance();

        /* SCENE THING POS|TEX|OFF|LIGHT|TRANS|MOVE: il verbo del thing è su DUE parole. La
         * seconda si normalizza qui, una volta sola, e SOLO se non è seguita da una virgola:
         * `SCENE THING pos, 1, 2, 3, 4, 5` resta il thing numero `pos` (una variabile può
         * chiamarsi così). La regola è sull'arità della frase, mai sul solo lessema (§12).
         * Il parser C fa la stessa cosa in gmb_parser_stmt_domain.c. */
        /* SCENE TERRAIN <verbo> (P10): stessa regola del thing — la seconda parola si
         * normalizza qui nel TokenKind dedicato. Il terreno non ha una forma senza verbo,
         * quindi una seconda parola sconosciuta è un errore esplicito sotto. */
        if (kind == TokenKind.SceneTerrain)
        {
            var sub = parser.Peek();
            var subKind = SceneTerrainKind(sub);
            if (subKind == TokenKind.Unknown)
                throw CreateError(sub, $"Sottocomando 'SCENE TERRAIN {sub.Lexeme}' non riconosciuto.");
            kind = subKind;
            command = sub with { Kind = subKind };
            parser.Advance();
        }

        if (kind == TokenKind.SceneThing)
        {
            var sub = parser.Peek();
            var next = parser.At(1);
            // Il lessema basta: POS/OFF/TRANS sono anche parole chiave del linguaggio, quindi
            // non si può pretendere TokenKind.Identifier (il parser C guarda il testo e basta).
            if (sub.Kind != TokenKind.StringLiteral
                && next.Kind is not (TokenKind.Comma or TokenKind.Newline or TokenKind.Eof or TokenKind.Colon)
                && SceneThingKind(sub) is var subKind && subKind != TokenKind.Unknown)
            {
                kind = subKind;
                command = sub with { Kind = subKind };
                parser.Advance();
            }
        }

        return kind switch
        {
            TokenKind.SceneReset => SceneCmd(command, SceneNoArgs(parser, "SCENE RESET non accetta argomenti")),
            TokenKind.SceneClear => SceneCmd(command, SceneNoArgs(parser, "SCENE CLEAR non accetta argomenti")),
            // PH — scelta del renderer hardware/software (default auto): zero argomenti.
            TokenKind.SceneHardware => SceneCmd(command, SceneNoArgs(parser, "SCENE HARDWARE non accetta argomenti")),
            TokenKind.SceneSoftware => SceneCmd(command, SceneNoArgs(parser, "SCENE SOFTWARE non accetta argomenti")),
            // VIEW: 3 = target e fov; 4 = in più il far del tronco; 5 = in più l'origine
            // (x, y) nella pagina 2D (scissor).
            TokenKind.SceneView => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE VIEW w, h, fov [, far] | x, y, w, h, fov", 3, 4, 5)),
            // TEXTURE: 1 argomento = texture corrente; 2 = slot (1..8) e sorgente.
            TokenKind.SceneTexture => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE TEXTURE celle | \"file.png\" | n, <sorgente>", 1, 2)),
            // OBJECT: 3 = tinta di un nuovo oggetto; 5 = tinta + flag + luce; 1 = rende
            // corrente l'oggetto `o`; 2 = lo rende corrente e imposta i flag M-FLAGS.
            TokenKind.SceneObject => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE OBJECT r, g, b [, flags [, luce]] | o [, flags]", 1, 2, 3, 5)),
            // VERTEX: 5 = oggetto corrente; 8 = con normale; 6 e 9 = oggetto esplicito.
            TokenKind.SceneVertex => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE VERTEX x, y, z, u, v [, nx, ny, nz] | o, x, y, z, u, v [, nx, ny, nz]", 5, 6, 8, 9)),
            TokenKind.SceneQuad => SceneCmd(command, SceneArgs(parser, 4, 4, "SCENE QUAD a, b, c, d")),
            // SCENE v2: triangolo di un oggetto esplicito (indici relativi a o).
            TokenKind.SceneFace => SceneCmd(command, SceneArgs(parser, 4, 4, "SCENE FACE o, a, b, c")),
            // BOX: 6 argomenti = oggetto corrente; 7 = oggetto esplicito (primo argomento).
            TokenKind.SceneBox => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE BOX x0, y0, z0, x1, y1, z1 | o, x0, y0, z0, x1, y1, z1", 6, 7)),
            // 4 argomenti = oggetto corrente; 5 = oggetto esplicito (come KEY/LOD/INSTANCE).
            TokenKind.SceneObjPos => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE OBJPOS x, y, z, yaw | o, x, y, z, yaw", 4, 5)),
            // SCENE v2: visibilità e luce base di un oggetto esplicito.
            TokenKind.SceneObjShow => SceneCmd(command, SceneObjectFlagArgs(parser, "SCENE OBJSHOW o, on|off")),
            TokenKind.SceneObjLight => SceneCmd(command, SceneArgs(parser, 2, 2, "SCENE OBJLIGHT o, livello")),
            TokenKind.SceneCamera => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE CAMERA x, y, z, yaw, pitch [, roll]", 5, 6)),
            // 4 argomenti = direzionale neutra; 7 = con il colore della luce (r, g, b).
            TokenKind.SceneLight => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE LIGHT dx, dy, dz, livello [, r, g, b]", 4, 7)),
            // I tre flag di materiale hanno la stessa forma (un ON/OFF): una sola riga.
            TokenKind.SceneSmooth or TokenKind.SceneAlpha or TokenKind.SceneTwoSided
                or TokenKind.SceneAa
                => SceneCmd(command, SceneFlagArg(parser, "SCENE SMOOTH|ALPHA|TWOSIDED|AA on|off")),
            // Buffer di id per pixel: un flag ON/OFF, additivo e spento di default.
            TokenKind.ScenePick => SceneCmd(command, SceneFlagArg(parser, "SCENE PICK on|off")),
            // Overlay diagnostico: 0 spento, 1 wireframe, 2 +frustum, 3 +normali.
            TokenKind.SceneDebug => SceneCmd(command, SceneArgs(parser, 1, 1, "SCENE DEBUG 0..3")),
            // Ombre della direzionale: 0 spento, 1 mappa dura, 2 PCF 2×2.
            TokenKind.SceneShadows => SceneCmd(command, SceneArgs(parser, 1, 1, "SCENE SHADOWS 0..2")),
            // Post-effect sul frame: 0 spento, 1 vignette, 2 FXAA-lite, 3 entrambi.
            TokenKind.SceneFx => SceneCmd(command, SceneArgs(parser, 1, 1, "SCENE FX 0..3")),
            // Particella billboard: slot, posizione, lato e colore.
            TokenKind.SceneParticle => SceneCmd(command, SceneArgs(parser, 8, 8,
                "SCENE PARTICLE n, x, y, z, size, r, g, b")),
            // P4: lampada puntiforme (6 argomenti) o spot (10), fog, FAR, cielo,
            // colormap a 32 livelli e thing.
            TokenKind.SceneLamp => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE LAMP n, x, y, z, raggio, quantità [, dx, dy, dz, angolo]", 6, 10)),
            // 1 argomento = nebbia nera; 4 = nebbia colorata (r, g, b).
            TokenKind.SceneFog => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE FOG distanza [, r, g, b]", 1, 4)),
            TokenKind.SceneFar => SceneCmd(command, SceneArgs(parser, 1, 1, "SCENE FAR distanza")),
            TokenKind.SceneSky => SceneCmd(command, SceneArgs(parser, 2, 2, "SCENE SKY repeat, shift")),
            TokenKind.SceneColormap => SceneCmd(command, SceneNoArgs(parser, "SCENE COLORMAP non accetta argomenti")),
            TokenKind.SceneThing => SceneCmd(command, SceneArgs(parser, 6, 6, "SCENE THING n, x, y, z, w, h")),
            // SCENE v2 — verbi per-thing (seconda parola del verbo, vedi sopra).
            TokenKind.SceneThingPos => SceneCmd(command, SceneArgs(parser, 4, 4, "SCENE THING POS n, x, y, z")),
            TokenKind.SceneThingTex => SceneCmd(command, SceneArgs(parser, 2, 2, "SCENE THING TEX n, tex")),
            TokenKind.SceneThingOff => SceneCmd(command, SceneArgs(parser, 3, 3, "SCENE THING OFF n, uo, vo")),
            TokenKind.SceneThingLight => SceneCmd(command, SceneArgs(parser, 2, 2, "SCENE THING LIGHT n, livello")),
            TokenKind.SceneThingTrans => SceneCmd(command, SceneObjectFlagArgs(parser, "SCENE THING TRANS n, on|off")),
            TokenKind.SceneThingMove => SceneCmd(command, SceneArgs(parser, 4, 4, "SCENE THING MOVE n, dx, dy, dz")),
            // P10 — terreno georeferenziato: campo in memoria, ancora ENU, tile.
            TokenKind.SceneTerrainReset => SceneCmd(command, SceneNoArgs(parser, "SCENE TERRAIN RESET non accetta argomenti")),
            TokenKind.SceneTerrainGrid => SceneCmd(command, SceneArgs(parser, 5, 5,
                "SCENE TERRAIN GRID n, minlon, minlat, maxlon, maxlat")),
            TokenKind.SceneTerrainNode => SceneCmd(command, SceneArgs(parser, 3, 3, "SCENE TERRAIN NODE i, j, z")),
            TokenKind.SceneTerrainOrigin => SceneCmd(command, SceneArgs(parser, 3, 3, "SCENE TERRAIN ORIGIN lon, lat, h")),
            TokenKind.SceneTerrainTile => SceneCmd(command, SceneArgs(parser, 3, 3, "SCENE TERRAIN TILE lod, x, y")),
            // P10.3 — selezione e residenza automatica dei tile.
            TokenKind.SceneTerrainSse => SceneCmd(command, SceneArgs(parser, 1, 1, "SCENE TERRAIN SSE pixels")),
            TokenKind.SceneTerrainResident => SceneCmd(command, SceneArgs(parser, 1, 1, "SCENE TERRAIN RESIDENT n")),
            TokenKind.SceneTerrainUpdate => SceneCmd(command, SceneNoArgs(parser, "SCENE TERRAIN UPDATE non accetta argomenti")),
            // P10.4 — morphing quantizzato e skirts: un flag, due misure.
            TokenKind.SceneTerrainMorph => SceneCmd(command, SceneFlagArg(parser, "SCENE TERRAIN MORPH on|off")),
            TokenKind.SceneTerrainMorphFactor => SceneCmd(command, SceneArgs(parser, 1, 1,
                "SCENE TERRAIN MORPHFACTOR t")),
            TokenKind.SceneTerrainSkirt => SceneCmd(command, SceneArgs(parser, 1, 1,
                "SCENE TERRAIN SKIRT metri")),
            // P10.5/P10.6 — lettori MBTiles/TMS/XYZ e cache su disco: due stringhe per
            // SOURCE (kind e percorso), una misura con secondo argomento facoltativo per
            // ENCODING (scala) e CACHE (megabyte), un flag per OFFLINE.
            TokenKind.SceneTerrainSource => SceneCmd(command, SceneArgs(parser, 2, 2,
                "SCENE TERRAIN SOURCE kind$, path$")),
            TokenKind.SceneTerrainEncoding => SceneCmd(command, SceneArgs(parser, 1, 2,
                "SCENE TERRAIN ENCODING k [, scale]")),
            TokenKind.SceneTerrainCache => SceneCmd(command, SceneArgs(parser, 1, 2,
                "SCENE TERRAIN CACHE dir$ [, MB]")),
            TokenKind.SceneTerrainOffline => SceneCmd(command, SceneFlagArg(parser,
                "SCENE TERRAIN OFFLINE on|off")),
            // P11.2 — finestra della riancoratura dell'origine ENU (0 = spenta).
            TokenKind.SceneTerrainReanchor => SceneCmd(command, SceneArgs(parser, 1, 1,
                "SCENE TERRAIN REANCHOR km")),
            // P11.4 — ombra del rilievo: un flag, spento di default.
            TokenKind.SceneTerrainShadow => SceneCmd(command, SceneFlagArg(parser,
                "SCENE TERRAIN SHADOW on|off")),
            // P11.5 — acqua: quota z e colore facoltativo (0xRRGGBB).
            TokenKind.SceneTerrainWater => SceneCmd(command, SceneArgs(parser, 1, 2,
                "SCENE TERRAIN WATER z [, colore]")),
            // P11.6 — normal map / dettaglio: PNG e periodo facoltativo in metri.
            TokenKind.SceneTerrainDetail => SceneCmd(command, SceneArgs(parser, 1, 2,
                "SCENE TERRAIN DETAIL \"file.png\" [, metri]")),
            // P11.7 — scrittura del rilievo in un tile XYZ/TMS, con path facoltativo.
            TokenKind.SceneTerrainBaketile => SceneCmd(command, SceneArgs(parser, 3, 4,
                "SCENE TERRAIN BAKETILE lod, x, y [, path$]")),
            // P11.8 — ondulazione del geoide: un flag, spento di default.
            TokenKind.SceneTerrainGeoid => SceneCmd(command, SceneFlagArg(parser,
                "SCENE TERRAIN GEOID on|off")),
            // P11.9 — tile vettoriali: un file GeoJSON proiettato sul rilievo.
            TokenKind.SceneTerrainVector => SceneCmd(command, SceneArgs(parser, 1, 1,
                "SCENE TERRAIN VECTOR \"file.json\"")),
            // Resti di P10 — griglia della piramide e campo n×n in un colpo. Il secondo
            // argomento di HEIGHTFIELD è il VETTORE delle quote (`z()`), non un valore.
            TokenKind.SceneTerrainProfile => SceneCmd(command, SceneArgs(parser, 1, 2,
                "SCENE TERRAIN PROFILE mode [, maxlod]")),
            TokenKind.SceneTerrainHeightfield => SceneCmd(command, SceneArgs(parser, 2, 2,
                "SCENE TERRAIN HEIGHTFIELD n, z()")),
            // P11.1b — immagine del terreno: percorso da solo (box = extent del campo)
            // oppure percorso e i quattro lati del box geografico.
            TokenKind.SceneTerrainImage => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE TERRAIN IMAGE \"file.png\" [, west, south, east, north]", 1, 5)),
            // P5 — superficie interattiva (specifica §3.3).
            TokenKind.SceneZone => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE ZONE id, x1, y1, x2, y2, z1, z2 [, tag]", 7, 8)),
            TokenKind.ScenePlayer => SceneCmd(command, SceneArgs(parser, 4, 4,
                "SCENE PLAYER raggio, altezza, occhio, step")),
            TokenKind.SceneMove => SceneCmd(command, SceneArgs(parser, 2, 2, "SCENE MOVE avanti, destra")),
            TokenKind.SceneTurn => SceneCmd(command, SceneArgs(parser, 1, 2, "SCENE TURN dyaw [, dpitch]")),
            TokenKind.SceneLift => SceneCmd(command, SceneArgs(parser, 1, 1, "SCENE LIFT dy")),
            // P5/M-KEY: keyframe TRS e tempo di scena (quello che RENDER campiona).
            TokenKind.SceneKey => SceneCmd(command, SceneArgs(parser, 8, 8,
                "SCENE KEY o, t, x, y, z, yaw, pitch, roll")),
            TokenKind.SceneTime => SceneCmd(command, SceneArgs(parser, 1, 1, "SCENE TIME t")),
            // P5/M-LOD: livello di dettaglio dell'oggetto (oltre `dist` si disegna
            // la geometria di `mesh`).
            TokenKind.SceneLod => SceneCmd(command, SceneArgs(parser, 3, 3,
                "SCENE LOD o, dist, mesh")),
            // P5/M-INST: instancing per materiale (geometria e materiale di `src`).
            TokenKind.SceneInstance => SceneCmd(command, SceneArgs(parser, 2, 2,
                "SCENE INSTANCE o, src")),
            // P5/M-SKIN: scheletro, posa di un osso (5 o 7 argomenti) e pesi.
            TokenKind.SceneBones => SceneCmd(command, SceneArgs(parser, 1, 1, "SCENE BONES n")),
            TokenKind.ScenePoseBone => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE POSEBONE b, x, y, z, yaw [, pitch, roll]", 5, 7)),
            TokenKind.SceneWeight => SceneCmd(command, SceneArgs(parser, 4, 4,
                "SCENE WEIGHT o, v, bone, w")),
            // P5/M-SKIN-KEY: chiave dell'osso al tempo di scena (6 o 8 argomenti).
            TokenKind.SceneAnim => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE ANIM b, t, x, y, z, yaw [, pitch, roll]", 6, 8)),
            // P6/M-SND: sorgente audio posizionale (slot, tono, posizione, distanza, volume).
            TokenKind.SceneSound => SceneCmd(command, SceneArgs(parser, 8, 8,
                "SCENE SOUND n, freq, dur, x, y, z, dist, vol")),
            // P8/M-MESH: percorso del modello e, facoltativo, l'oggetto (1..nobj).
            TokenKind.SceneLoad => SceneCmd(command, SceneArgs(parser, 1, 2,
                "SCENE LOAD \"file\" [, o]")),
            // P8/M-LINE: 6 argomenti = oggetto corrente; 7 = oggetto esplicito (come BOX).
            TokenKind.SceneLine => SceneCmd(command, SceneArgsOneOf(parser,
                "SCENE LINE x1, y1, z1, x2, y2, z2 | o, x1, y1, z1, x2, y2, z2", 6, 7)),
            TokenKind.ScenePresent => SceneCmd(command, SceneNoArgs(parser, "SCENE PRESENT non accetta argomenti")),
            TokenKind.SceneRender => SceneCmd(command, SceneNoArgs(parser, "SCENE RENDER non accetta argomenti")),
            TokenKind.SceneSave => SceneCmd(command, SceneArgs(parser, 1, 1, "SCENE SAVE: manca il percorso del PNG")),
            _ => throw CreateError(verb, $"Sottocomando 'SCENE {verb.Lexeme}' non riconosciuto.")
        };
    }

    /// <summary>
    /// Lessema del verbo → TokenKind dedicato. Unica sede della traduzione (il parser C fa la
    /// stessa cosa in <c>gmb_parser_stmt_domain.c</c>); a valle nessuno guarda più il lessema.
    /// </summary>
    private static TokenKind SceneVerbKind(Token verb) => verb.Lexeme.ToUpperInvariant() switch
    {
        "RESET" => TokenKind.SceneReset,
        "CLEAR" => TokenKind.SceneClear,
        "HARDWARE" => TokenKind.SceneHardware,
        "SOFTWARE" => TokenKind.SceneSoftware,
        "FACE" => TokenKind.SceneFace,
        "OBJSHOW" => TokenKind.SceneObjShow,
        "OBJLIGHT" => TokenKind.SceneObjLight,
        "VIEW" => TokenKind.SceneView,
        "TEXTURE" => TokenKind.SceneTexture,
        "OBJECT" => TokenKind.SceneObject,
        "VERTEX" => TokenKind.SceneVertex,
        "QUAD" => TokenKind.SceneQuad,
        "BOX" => TokenKind.SceneBox,
        "OBJPOS" => TokenKind.SceneObjPos,
        "CAMERA" => TokenKind.SceneCamera,
        "LIGHT" => TokenKind.SceneLight,
        "SMOOTH" => TokenKind.SceneSmooth,
        "ALPHA" => TokenKind.SceneAlpha,
        "TWOSIDED" => TokenKind.SceneTwoSided,
        "PRESENT" => TokenKind.ScenePresent,
        "LAMP" => TokenKind.SceneLamp,
        "FOG" => TokenKind.SceneFog,
        "FAR" => TokenKind.SceneFar,
        "SKY" => TokenKind.SceneSky,
        "COLORMAP" => TokenKind.SceneColormap,
        "THING" => TokenKind.SceneThing,
        "TERRAIN" => TokenKind.SceneTerrain,
        "AA" => TokenKind.SceneAa,
        "DEBUG" => TokenKind.SceneDebug,
        "SHADOWS" => TokenKind.SceneShadows,
        "FX" => TokenKind.SceneFx,
        "PARTICLE" => TokenKind.SceneParticle,
        "PICK" => TokenKind.ScenePick,
        "ZONE" => TokenKind.SceneZone,
        "PLAYER" => TokenKind.ScenePlayer,
        "MOVE" => TokenKind.SceneMove,
        "TURN" => TokenKind.SceneTurn,
        "LIFT" => TokenKind.SceneLift,
        "KEY" => TokenKind.SceneKey,
        "TIME" => TokenKind.SceneTime,
        "LOD" => TokenKind.SceneLod,
        "INSTANCE" => TokenKind.SceneInstance,
        "BONES" => TokenKind.SceneBones,
        "POSEBONE" => TokenKind.ScenePoseBone,
        "WEIGHT" => TokenKind.SceneWeight,
        "ANIM" => TokenKind.SceneAnim,
        "SOUND" => TokenKind.SceneSound,
        "LOAD" => TokenKind.SceneLoad,
        "LINE" => TokenKind.SceneLine,
        "RENDER" => TokenKind.SceneRender,
        "SAVE" => TokenKind.SceneSave,
        _ => TokenKind.Unknown
    };

    /// <summary>
    /// Seconda parola di <c>SCENE THING POS|TEX|OFF|LIGHT|TRANS|MOVE</c> → TokenKind dedicato
    /// (stessa mappa del parser C, <c>gmb_p_scene_thing_subtk</c>).
    /// </summary>
    /// <summary>
    /// Seconda parola di <c>SCENE TERRAIN RESET|GRID|NODE|ORIGIN|TILE</c> → TokenKind dedicato
    /// (stessa mappa del parser C, <c>gmb_p_scene_terrain_subtk</c>).
    /// </summary>
    private static TokenKind SceneTerrainKind(Token word) => word.Lexeme.ToUpperInvariant() switch
    {
        "RESET" => TokenKind.SceneTerrainReset,
        "GRID" => TokenKind.SceneTerrainGrid,
        "NODE" => TokenKind.SceneTerrainNode,
        "ORIGIN" => TokenKind.SceneTerrainOrigin,
        "TILE" => TokenKind.SceneTerrainTile,
        "SSE" => TokenKind.SceneTerrainSse,
        "RESIDENT" => TokenKind.SceneTerrainResident,
        "UPDATE" => TokenKind.SceneTerrainUpdate,
        "MORPH" => TokenKind.SceneTerrainMorph,
        "MORPHFACTOR" => TokenKind.SceneTerrainMorphFactor,
        "SKIRT" => TokenKind.SceneTerrainSkirt,
        "SOURCE" => TokenKind.SceneTerrainSource,
        "ENCODING" => TokenKind.SceneTerrainEncoding,
        "CACHE" => TokenKind.SceneTerrainCache,
        "OFFLINE" => TokenKind.SceneTerrainOffline,
        "PROFILE" => TokenKind.SceneTerrainProfile,
        "HEIGHTFIELD" => TokenKind.SceneTerrainHeightfield,
        "IMAGE" => TokenKind.SceneTerrainImage,
        "REANCHOR" => TokenKind.SceneTerrainReanchor,
        "SHADOW" => TokenKind.SceneTerrainShadow,
        "WATER" => TokenKind.SceneTerrainWater,
        "DETAIL" => TokenKind.SceneTerrainDetail,
        "BAKETILE" => TokenKind.SceneTerrainBaketile,
        "GEOID" => TokenKind.SceneTerrainGeoid,
        "VECTOR" => TokenKind.SceneTerrainVector,
        _ => TokenKind.Unknown
    };

    private static TokenKind SceneThingKind(Token word) => word.Lexeme.ToUpperInvariant() switch
    {
        "POS" => TokenKind.SceneThingPos,
        "TEX" => TokenKind.SceneThingTex,
        "OFF" => TokenKind.SceneThingOff,
        "LIGHT" => TokenKind.SceneThingLight,
        "TRANS" => TokenKind.SceneThingTrans,
        "MOVE" => TokenKind.SceneThingMove,
        _ => TokenKind.Unknown
    };

    private static Stmt SceneCmd(Token verb, ImmutableArray<Expr> args) =>
        new SceneCommandStmt(verb, args, verb);

    /// <summary>
    /// Argomenti di un verbo SCENE: espressioni separate da virgola, fra <paramref name="min"/> e
    /// <paramref name="max"/>. Meno del minimo è un errore esplicito (nessun comando a metà).
    /// </summary>
    private static ImmutableArray<Expr> SceneArgs(Parser parser, int min, int max, string usage)
    {
        var args = ImmutableArray.CreateBuilder<Expr>();
        do
        {
            /* Fine riga (o ':'): NON è un argomento. Prima ParseExpression a fine
             * statement produceva un letterale 0, quindi `SCENE TEXTURE` senza celle
             * eseguiva con 0 invece di essere rifiutato, e la gamba C# divergeva da
             * C99 (errore di emissione). Stesso difetto della revisione SCENE. */
            if (parser.IsAtEndOfStatement()) break;
            args.Add(parser.ParseExpression());
            if (args.Count >= max || parser.Peek().Kind != TokenKind.Comma) break;
            parser.Consume(TokenKind.Comma, "Expected ','.");
        } while (true);

        /* Arità ESATTA: meno del minimo o argomenti in più sono lo stesso errore,
         * con il testo canonico della forma (lo stesso che stampa l'emitter C99). */
        if (args.Count < min || !parser.IsAtEndOfStatement())
            throw CreateError(parser.Peek(), usage);

        return args.ToImmutable();
    }

    /// <summary>
    /// Argomenti SCENE con arità ammesse <b>esatte</b> (`LAMP` 6 o 10, `OBJECT` 3 o 5): le forme
    /// intermedie non esistono nel kernel, e accettarle lascerebbe argomenti non consumati dalle
    /// gambe a stack fisso (PCode/VM-C).
    /// </summary>
    private static ImmutableArray<Expr> SceneArgsOneOf(Parser parser, string usage, params int[] allowed)
    {
        var args = SceneArgs(parser, allowed[0], allowed[allowed.Length - 1], usage);
        foreach (var n in allowed)
            if (args.Length == n) return args;
        throw CreateError(parser.Peek(), usage);
    }

    /// <summary>
    /// Argomento ON/OFF di un flag SCENE (idea #5): <c>ON</c> e <c>OFF</c> sono keyword del
    /// lessico, non espressioni, quindi qui si convertono nel letterale 1/0 — a valle il flag
    /// resta un normale argomento numerico, identico sulle quattro gambe. Accetta anche un
    /// numero esplicito: <c>SCENE SMOOTH 1</c>.
    /// </summary>
    /// <summary>
    /// Verbi SCENE senza argomenti (RESET, COLORMAP, PRESENT, RENDER): un argomento in più
    /// è un errore esplicito, con lo STESSO testo dell'emitter C99 — prima il parser C#
    /// lasciava il token e produceva "Token inatteso", divergendo dalla gamba nativa.
    /// </summary>
    private static ImmutableArray<Expr> SceneNoArgs(Parser parser, string usage)
    {
        if (!parser.IsAtEndOfStatement())
            throw CreateError(parser.Peek(), usage);
        return ImmutableArray<Expr>.Empty;
    }

    /// <summary>
    /// Argomenti di <c>SCENE OBJSHOW o, on|off</c>: l'oggetto è un'espressione, poi il flag — che
    /// nel lessico è una keyword (ON/OFF), non un'espressione: qui diventa il letterale 1/0, come
    /// per `SCENE PICK`. Accetta anche un numero esplicito (<c>SCENE OBJSHOW 1, 0</c>).
    /// </summary>
    private static ImmutableArray<Expr> SceneObjectFlagArgs(Parser parser, string usage)
    {
        var args = ImmutableArray.CreateBuilder<Expr>();
        args.Add(parser.ParseExpression());
        if (!parser.IsAtEndOfStatement()) parser.Consume(TokenKind.Comma, "Expected ','.");
        var t = parser.Peek();
        if (t.Kind is TokenKind.On or TokenKind.Off)
        {
            parser.Advance();
            args.Add(new NumberExpr(t.Kind == TokenKind.On ? 1.0 : 0.0, t));
        }
        else args.Add(parser.ParseExpression());
        if (!parser.IsAtEndOfStatement())
            throw CreateError(parser.Peek(), usage);
        return args.ToImmutable();
    }

    private static ImmutableArray<Expr> SceneFlagArg(Parser parser, string usage)
    {
        var t = parser.Peek();
        if (t.Kind is TokenKind.On or TokenKind.Off)
        {
            parser.Advance();
            /* Arità ESATTA anche per la forma ON/OFF: `SCENE PICK on, off` non deve
             * arrivare al lettore generico con "Token ',' inatteso" (messaggio diverso
             * dalla gamba C99): stesso testo canonico del flag. */
            if (!parser.IsAtEndOfStatement())
                throw CreateError(parser.Peek(), usage);
            return ImmutableArray.Create<Expr>(new NumberExpr(t.Kind == TokenKind.On ? 1.0 : 0.0, t));
        }
        return SceneArgs(parser, 1, 1, usage);
    }
}
