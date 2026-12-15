// FILE: Interpreter.StdLib.Graphics.cs
// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: Graphics — namespace 'GRAPHICS'
 * 15 funzioni | 36 comandi | 4 tipi | 0 costanti
 *
 * FUNZIONI (15):
 *   C2PX
 *   C2PY
 *   CELL
 *   CELLSTR
 *   COLLIDE
 *   COLLIDEBATCH
 *   P2CX
 *   P2CY
 *   Point
 *   RGB
 *   SCREEN
 *   ScreenInfo
 *   Screens
 *   TextHeight
 *   TextWidth
 * COMANDI (36):
 *   BLOAD
 *   BSAVE
 *   CANVAS
 *   CCLS
 *   CIRCLE
 *   CLEAR
 *   CLOCATE
 *   CPALETTE
 *   CPRINT
 *   CRESTORESCREEN
 *   CSAVESCREEN
 *   DRAW
 *   FONT
 *   IMAGEGET
 *   IMAGEPUT
 *   IMAGEPUTS
 *   LINE
 *   LOAD
 *   PAINT
 *   PALETTE
 *   PCOPY
 *   PIXEL
 *   PLAY
 *   POINT
 *   POLYGON
 *   PRESET
 *   PSET
 *   SCREEN
 *   SCREENSET
 *   SOUND
 *   SPRITE
 *   SPRITEDEF
 *   SYNC
 *   TEXTMODE
 *   TILEMAP
 *   VIEW
 * TIPI (4):
 *   DisplayModeType
 *   RGBA
 *   RgbaColorType
 *   SPRITEINFO
    ==== GMB-STDLIB-AUDIT-END ==== */


using System.Collections.Immutable;

namespace Basic;

public sealed partial class StdLib
{
    // ========================================================================
    // --- GRAPHICS NAMESPACE ---
    // ========================================================================

    /// <summary>
    /// Crea e registra tutte le definizioni per il namespace 'GRAPHICS'.
    /// </summary>
    private void CreateGraphicsNamespace()
    {
        const string namespaceName = "GRAPHICS";
        const SymbolFlags
            publicFlag = SymbolFlags.IsPublic | SymbolFlags.IsFunction;
        const SymbolFlags noFlags = SymbolFlags.None;
        const SymbolFlags optionalFlag = SymbolFlags.IsOptional;

        // DESIGN (2026-11-28): immagine da righe ASCII. Comando registrato per NOME (nessun
        // TokenKind nuovo, quindi nessun drift del registry generato); `DESIGN = …` resta
        // un'assegnazione perché IsImplicitAssignment è valutato prima di NamedCommandRegistry.
        // Il nodo `DesignStmt` porta id e stringa: la semantica è UNA, nel motore C
        // (gmb_gfx_design) che tutte le gambe chiamano.
        RegisterCommandByName("DESIGN", namespaceName, Parser.ParseDesignStatement);

        // I comandi polimorfici come CLS, COLOR, LOCATE, PRINT sono gestiti da CreatePolymorphicCommands().

        RegisterCommand(TokenKind.Load, "LOAD", namespaceName,
            Parser.ParseLoadStatement);

        // CANVAS (2026-11-05): canvas offscreen. Comando con sottocomandi (come CHART):
        // NEW/USE/END/CLEAR/SET/GET/BLIT/SAVE/LOAD/FREE/WIDTH/HEIGHT. La forma CONTROLS
        // `CANVAS x,y,w,h [NAME …]` è rimandata al parser dei controlli.
        RegisterCommand(TokenKind.Canvas, "CANVAS", namespaceName,
            Parser.DispatchCanvasStatement);

        // LAYER (P7 blocco 8): i cinque layer indicizzati del riferimento. Ha un
        // TokenKind dedicato (TokenKind.Layer, in coda), quindi il dispatch è per CHIAVE,
        // non per grafia; il motore è uno solo, gmb_layers_* nel runtime C condiviso.
        RegisterCommand(TokenKind.Layer, "LAYER", namespaceName,
            Parser.DispatchLayerStatement);

        // TEXTSCREEN (P7 blocco 4): lo schermo di TESTO 80×25 a celle del riferimento.
        // Motore unico `gmb_gfx_textscreen_*` del runtime C condiviso; il comando ha un
        // TokenKind dedicato (in coda), quindi il dispatch è per CHIAVE come LAYER.
        RegisterCommand(TokenKind.TextScreen, "TEXTSCREEN", namespaceName,
            Parser.DispatchTextScreenStatement);

        // FORMDECL (P7 blocco 7): UI DICHIARATIVA — una descrizione YAML diventa i
        // controlli del form esistente. Motore unico `gmb_form_decl_*` del runtime C
        // condiviso; TokenKind dedicato (in coda), dispatch per CHIAVE come LAYER.
        RegisterCommand(TokenKind.FormDecl, "FORMDECL", namespaceName,
            Parser.DispatchFormDeclStatement);

        // FORMDECL (P7 blocco 7): le LETTURE del descrittore vivo. Sono LETTURE,
        // quindi NON sollevano: descrizione assente, indice o nome ignoto rendono -1
        // (numeriche) o "" (testuali), come `LAYER`/`CANVAS`.
        var formDeclProcedures = new ProcedureDefinition[]
        {
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FormDeclCount, "COUNT"),
                [], new LongType(), TokenKind.FormDeclCount),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FormDeclName, "NAME"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "index"), new IntegerType(), noFlags, null, false)
            ], new StringType(), TokenKind.FormDeclName),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FormDeclType, "TYPE"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "index"), new IntegerType(), noFlags, null, false)
            ], new StringType(), TokenKind.FormDeclType),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FormDeclHandle, "HANDLE"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "name"), new StringType(), noFlags, null, false)
            ], new LongType(), TokenKind.FormDeclHandle),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FormDeclFind, "FIND"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "name"), new StringType(), noFlags, null, false)
            ], new LongType(), TokenKind.FormDeclFind),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FormDeclValue, "VALUE"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "name"), new StringType(), noFlags, null, false)
            ], new DoubleType(), TokenKind.FormDeclValue),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FormDeclText, "TEXT"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "name"), new StringType(), noFlags, null, false)
            ], new StringType(), TokenKind.FormDeclText),
        };
        RegisterBuiltinNamespace("FORMDECL", formDeclProcedures, new Dictionary<string, DataType>());

        // FIELD (P7 blocco 9) — INPUT a campi: le REGOLE dei quattro campi del
        // riferimento (testo con caratteri ammessi e lunghezze, maschera posizionale,
        // importo con decimali, data di calendario) come LETTURE deterministiche. Non
        // sono un secondo motore: sono la stessa `gmb_input_rules_*` del runtime C che
        // il loop `@GET`/`READ` usa per convalidare il campo confermato (§0bis).
        // Rifiuto = stringa vuota; il motivo resta in FIELD.ERROR().
        var fieldProcedures = new ProcedureDefinition[]
        {
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FieldText, "TEXT"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "text"), new StringType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "allowed"), new StringType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "minlen"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "maxlen"), new IntegerType(), noFlags, null, false)
            ], new StringType(), TokenKind.FieldText),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FieldMask, "MASK"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "text"), new StringType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "mask"), new StringType(), noFlags, null, false)
            ], new StringType(), TokenKind.FieldMask),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FieldMoney, "MONEY"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "text"), new StringType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "decimals"), new IntegerType(), noFlags, null, false)
            ], new StringType(), TokenKind.FieldMoney),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FieldDate, "DATE"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "text"), new StringType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "century"), new IntegerType(), noFlags, null, false)
            ], new StringType(), TokenKind.FieldDate),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FieldError, "ERROR"),
            [], new StringType(), TokenKind.FieldError),
        };
        RegisterBuiltinNamespace("FIELD", fieldProcedures, new Dictionary<string, DataType>());

        // LAYER (P7 blocco 8bis): le LETTURE dei layer come funzioni qualificate
        // `LAYER.GET(id, x, y)`, `LAYER.PRIORITY(id)`, `LAYER.COUNT()`, `LAYER.WIDTH(id)`,
        // `LAYER.HEIGHT(id)`. Stesso motore dei comandi (gmb_layers_* del runtime C
        // condiviso): le quattro gambe chiamano lo stesso codice. Sono LETTURE, quindi NON
        // sollevano: un handle ignoto o coordinate fuori dal layer rendono -1 (canone unico:
        // leggere -> -1, scrivere -> errore), come `CANVAS GET`/`CANVAS WIDTH`.
        var layerProcedures = new ProcedureDefinition[]
        {
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.LayerGet, "GET"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "id"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "x"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "y"), new IntegerType(), noFlags, null, false)
            ], new LongType(), TokenKind.LayerGet),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.LayerPriority, "PRIORITY"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "id"), new IntegerType(), noFlags, null, false)
            ], new LongType(), TokenKind.LayerPriority),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.LayerCount, "COUNT"),
                [], new LongType(), TokenKind.LayerCount),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.LayerWidth, "WIDTH"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "id"), new IntegerType(), noFlags, null, false)
            ], new LongType(), TokenKind.LayerWidth),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.LayerHeight, "HEIGHT"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "id"), new IntegerType(), noFlags, null, false)
            ], new LongType(), TokenKind.LayerHeight),
        };
        RegisterBuiltinNamespace("LAYER", layerProcedures, new Dictionary<string, DataType>());

        // Comandi registrati globalmente per la sintassi legacy (es. SPRITE ...)
        RegisterCommand(TokenKind.Sprite, "SPRITE", namespaceName,
            Parser.ParseSpriteStatement);

        // PIXEL BUFFER w, h, buffer (comando legacy, GRAFX-03 — sostituisce la funzione
        // PIXELBUFFER(w,h,px)). Niente forma qualificata (§2.0).
        RegisterCommand(TokenKind.Pixel, "PIXEL", namespaceName,
            Parser.ParsePixelBufferStatement);

        // -- TILEMAP --
        RegisterCommand(TokenKind.Tilemap, "TILEMAP", namespaceName,
            Parser.ParseTilemapStatement);

        // -- SPRITEDEF --
        RegisterCommand(TokenKind.Spritedef, "SPRITEDEF", namespaceName,
            Parser.ParseSpritedefStatement);

        // -- AUDIO COMMANDS --
        RegisterCommand(TokenKind.Sound, "SOUND", namespaceName, Parser.ParseSoundStatement);
        RegisterCommand(TokenKind.Play, "PLAY", namespaceName, Parser.ParsePlayStatement);

        // I comandi GRAPHICS sono SOLO legacy (sintassi spazio: PSET, LINE, CIRCLE, ...).
        // Non esiste sintassi qualificata per i comandi GRAPHICS (GRAPHICS.PSET non e' valida).
        // I comandi polimorfici (CLS/COLOR/LOCATE/PRINT) restano gestiti dai dispatcher
        // polimorfici in CONSOLE. Le funzioni che restituiscono valore restano qualificate.
        // Comandi Specifici di GRAPHICS - Puntano ai parser statici
        RegisterCommand(TokenKind.Screen, "SCREEN", namespaceName, Parser.ParseScreenStatement);
        RegisterCommand(TokenKind.TextMode, "TEXTMODE", namespaceName, Parser.ParseTextModeStatement);
        RegisterCommand(TokenKind.Palette, "PALETTE", namespaceName, Parser.ParsePaletteStatement);

        // Varianti FORZATE console (2026-08-06, spostate da CONSOLE): con lo screen grafico
        // attivo servono a forzare il comportamento console. I comandi polimorfici/ibridi
        // senza C (CLS/COLOR/LOCATE/PRINT/SAVESCREEN/RESTORESCREEN) stanno in CONSOLE.
        RegisterCommand(TokenKind.CCLS, "CCLS", namespaceName, Parser.ParseCCLSStatement);
        RegisterCommand(TokenKind.CLocate, "CLOCATE", namespaceName, Parser.ParseCLocateStatement);
        RegisterCommand(TokenKind.CPrint, "CPRINT", namespaceName, Parser.ParseCPrintStatement);
        RegisterCommand(TokenKind.CSaveScreen, "CSAVESCREEN", namespaceName, Parser.ParseCSaveScreenStatement);
        RegisterCommand(TokenKind.CRestoreScreen, "CRESTORESCREEN", namespaceName, Parser.ParseCRestoreScreenStatement);
        RegisterCommand(TokenKind.CPalette, "CPALETTE", namespaceName, Parser.ParseCPaletteStatement);
        RegisterCommand(TokenKind.Sync, "SYNC", namespaceName, Parser.ParseSyncStatement);
        RegisterCommand(TokenKind.PSet, "PSET", namespaceName, Parser.ParsePSetStatement);
        RegisterCommand(TokenKind.Preset, "PRESET", namespaceName, Parser.ParsePresetStatement);
        RegisterCommand(TokenKind.Line, "LINE", namespaceName, Parser.ParseLineStatement);
        RegisterCommand(TokenKind.Circle, "CIRCLE", namespaceName, Parser.ParseCircleStatement);
        RegisterCommand(TokenKind.Paint, "PAINT", namespaceName, Parser.ParsePaintStatement);
        RegisterCommand(TokenKind.Draw, "DRAW", namespaceName, Parser.ParseDrawCommandStatement);
        RegisterCommand(TokenKind.Font, "FONT", namespaceName, Parser.ParseFontStatement);
        RegisterCommand(TokenKind.PCopy, "PCOPY", namespaceName, Parser.ParsePCopyStatement);
        RegisterCommand(TokenKind.ScreenSet, "SCREENSET", namespaceName, Parser.ParseScreenSetStatement);
        RegisterCommand(TokenKind.ImageGet, "IMAGEGET", namespaceName, Parser.ParseImageGetStatement);
        RegisterCommand(TokenKind.ImagePut, "IMAGEPUT", namespaceName, Parser.ParseImagePutStatement);
        RegisterCommand(TokenKind.ImagePuts, "IMAGEPUTS", namespaceName, Parser.ParseImagePutsStatement);
        // SAVESCREEN/RESTORESCREEN spostati nel namespace CONSOLE (polimorfici: console buffer
        // oppure, con schermo grafico attivo, texture via GraphicsManager). Per la grafica
        // forzata restano CSAVESCREEN/CRESTORESCREEN (varianti C*).
        RegisterCommand(TokenKind.BSave, "BSAVE", namespaceName, Parser.ParseBSaveStatement);
        RegisterCommand(TokenKind.BLoad, "BLOAD", namespaceName, Parser.ParseBLoadStatement);
        RegisterCommand(TokenKind.Point, "POINT", namespaceName, Parser.ParsePointStatement);
        RegisterCommand(TokenKind.Clear, "CLEAR", namespaceName, Parser.ParseClearRectStatement);

        RegisterCommand(TokenKind.View, "VIEW", namespaceName, Parser.ParseViewStatement);

        RegisterCommand(TokenKind.Polygon, "POLYGON", namespaceName, Parser.ParsePolygonStatement);

        // --- DEFINIZIONE DELLE FUNZIONI NATIVE ---
        var procedures = new ProcedureDefinition[]
        {
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.Point, "Point"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "x"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "y"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "mode"), new IntegerType(), optionalFlag, null, false)
            ], new LongType(), TokenKind.Point),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.Cell, "CELL"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "row"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "column"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "mode"), new IntegerType(), noFlags, null, false)
            ], new LongType(), TokenKind.Cell),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.CellStr, "CELLSTR"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "row"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "column"), new IntegerType(), noFlags, null, false)
            ], new StringType(), TokenKind.CellStr),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.Screens, "Screens"), [], new InferredType(),
                TokenKind.Screens),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.ScreenInfo, "ScreenInfo"), [],
                new DisplayModeType(),
                TokenKind.ScreenInfo),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.Screen, "SCREEN"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "x"), new IntegerType(), SymbolFlags.IsOptional, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "y"), new IntegerType(), SymbolFlags.IsOptional, null, false)
            ], new DoubleType(), TokenKind.Screen), // Funzione SCREEN() modalità console, SCREEN(x,y) pixel
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TextWidth, "TextWidth"),
                [new Parameter(-1, T(TokenKind.Identifier, "text"), new StringType(), noFlags, null, false)],
                new DoubleType(), TokenKind.TextWidth),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TextHeight, "TextHeight"), [], new DoubleType(),
                TokenKind.TextHeight),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.Collide, "COLLIDE"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "id1"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "id2"), new IntegerType(), optionalFlag, null, false)
            ], new InferredType(), TokenKind.Collide),
new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.CollideBatch, "COLLIDEBATCH"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "x"), new ArrayType(new InferredType()), SymbolFlags.IsArray, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "y"), new ArrayType(new InferredType()), SymbolFlags.IsArray, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "w"), new DoubleType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "h"), new DoubleType(), noFlags, null, false)
            ], new ArrayType(new InferredType()), TokenKind.CollideBatch),
            /* COLLIDEPIXELS(id1, id2) → -1/0 come COLLIDE, ma confronta i PIXEL OPACHI
             * (gmb_gfx_collide_pixels) invece dell'AABB: due sprite le cui aree
             * trasparenti si sovrappongono non collidono. Ritorno DoubleType dichiarato:
             * non ha la forma a un argomento di COLLIDE. */
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.CollidePixels, "COLLIDEPIXELS"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "id1"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "id2"), new IntegerType(), noFlags, null, false)
            ], new DoubleType(), TokenKind.CollidePixels),
            /* P7 blocco 3 — LETTURE dello stato sprite: posizione (SPRITEX/SPRITEY),
             * dimensioni del gruppo (SPRITEGROUPCOLS/ROWS), path in corso
             * (SPRITEPATHACTIVE, -1 mentre corre) e movimento a tick (SPRITEMOVING, 1 in moto).
             * Sono letture: id inesistente rende 0/1/0, mai un errore. Il motore è uno solo
             * (gmb_gfx_sprite_* del runtime C condiviso). */
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.SpriteX, "SPRITEX"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "id"), new IntegerType(), noFlags, null, false)
            ], new DoubleType(), TokenKind.SpriteX),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.SpriteY, "SPRITEY"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "id"), new IntegerType(), noFlags, null, false)
            ], new DoubleType(), TokenKind.SpriteY),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.SpriteGroupCols, "SPRITEGROUPCOLS"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "id"), new IntegerType(), noFlags, null, false)
            ], new DoubleType(), TokenKind.SpriteGroupCols),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.SpriteGroupRows, "SPRITEGROUPROWS"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "id"), new IntegerType(), noFlags, null, false)
            ], new DoubleType(), TokenKind.SpriteGroupRows),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.SpritePathActive, "SPRITEPATHACTIVE"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "id"), new IntegerType(), noFlags, null, false)
            ], new DoubleType(), TokenKind.SpritePathActive),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.SpriteMoving, "SPRITEMOVING"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "id"), new IntegerType(), noFlags, null, false)
            ], new DoubleType(), TokenKind.SpriteMoving),

            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.Rgb, "RGB"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "red"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "green"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "blue"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "alpha"), new IntegerType(), optionalFlag, null, false)
            ], new RgbaColorType(), TokenKind.Rgb),

            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.C2PX, "C2PX"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "col"), new DoubleType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "size"), new DoubleType(), optionalFlag, null, false)
            ], new DoubleType(), TokenKind.C2PX),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.C2PY, "C2PY"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "row"), new DoubleType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "size"), new DoubleType(), optionalFlag, null, false)
            ], new DoubleType(), TokenKind.C2PY),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.P2CX, "P2CX"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "x"), new DoubleType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "size"), new DoubleType(), optionalFlag, null, false)
            ], new DoubleType(), TokenKind.P2CX),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.P2CY, "P2CY"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "y"), new DoubleType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "size"), new DoubleType(), optionalFlag, null, false)
            ], new DoubleType(), TokenKind.P2CY),

            /* P7 blocco 4 — LETTURE del text screen 80×25: stato della modalità, geometria
             * (80×25 di celle 8×12), cursore e contenuto di una cella con penna e carta.
             * Sono letture: coordinate fuori dalla griglia rendono -1, mai un errore. Il
             * motore è uno solo (gmb_gfx_textscreen_* del runtime C condiviso). */
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TextScreenOn, "TEXTSCREENON"),
                [], new DoubleType(), TokenKind.TextScreenOn),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TextScreenCols, "TEXTSCREENCOLS"),
                [], new DoubleType(), TokenKind.TextScreenCols),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TextScreenRows, "TEXTSCREENROWS"),
                [], new DoubleType(), TokenKind.TextScreenRows),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TextScreenX, "TEXTSCREENX"),
                [], new DoubleType(), TokenKind.TextScreenX),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TextScreenY, "TEXTSCREENY"),
                [], new DoubleType(), TokenKind.TextScreenY),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TextScreenChar, "TEXTSCREENCHAR"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "col"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "row"), new IntegerType(), noFlags, null, false)
            ], new DoubleType(), TokenKind.TextScreenChar),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TextScreenFg, "TEXTSCREENFG"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "col"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "row"), new IntegerType(), noFlags, null, false)
            ], new DoubleType(), TokenKind.TextScreenFg),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TextScreenBg, "TEXTSCREENBG"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "col"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "row"), new IntegerType(), noFlags, null, false)
            ], new DoubleType(), TokenKind.TextScreenBg),

        };

        // --- DEFINIZIONE BUILT-IN DEL TIPO SPRITE ---
        var spriteFields = ImmutableArray.CreateBuilder<TypeField>();
        spriteFields.Add(new TypeField(-1, T(TokenKind.Identifier, "TextureID"), new LongType(), [], null));
        spriteFields.Add(new TypeField(-1, T(TokenKind.Identifier, "X"), new DoubleType(), [], null));
        spriteFields.Add(new TypeField(-1, T(TokenKind.Identifier, "Y"), new DoubleType(), [], null));
        spriteFields.Add(new TypeField(-1, T(TokenKind.Identifier, "Rotation"), new DoubleType(), [], null));
        spriteFields.Add(new TypeField(-1, T(TokenKind.Identifier, "Scale"), new DoubleType(), [], null));
        spriteFields.Add(new TypeField(-1, T(TokenKind.Identifier, "Color"), new LongType(), [], null));
        
        var spriteUdt = new UserDefinedType(
            -1,
            T(TokenKind.Identifier, "SPRITEINFO"),
            spriteFields.ToImmutable(),
            SymbolFlags.IsPublic | SymbolFlags.IsStruct
        );
        
        // Registrazione dei tipi di dato del namespace
        var types = new Dictionary<string, DataType>(StringComparer.OrdinalIgnoreCase)
        {
            { "DISPLAYMODE", new DisplayModeType() },
            { "RGBA", new RgbaColorType() },
            { "SPRITEINFO", spriteUdt }
        };

        RegisterTypeSchema(typeof(DisplayModeType), new Dictionary<string, DataType>(StringComparer.OrdinalIgnoreCase)
        {
            { "ModeID", new LongType() },
            { "Width", new LongType() },
            { "Height", new LongType() },
            { "Bpp", new LongType() },
            { "Colors", new LongType() },
            { "Active", new BitType() },
            { "Description", new StringType() }
        });

        RegisterTypeSchema(typeof(RgbaColorType), new Dictionary<string, DataType>(StringComparer.OrdinalIgnoreCase)
        {
            { "Red", new IntegerType() },
            { "Green", new IntegerType() },
            { "Blue", new IntegerType() },
            { "Alpha", new IntegerType() }
        });

        RegisterBuiltinNamespace(namespaceName, procedures, types);
    }
}
