// FILE: Basic.IlBackend.PCode.PCodeGraphics.cs
// Router grafico della PCodeVM.
//
// Motore unico C (libgmb_gfx) per tutto il routing grafico della PCodeVM:
// le operazioni senza variante *Gpm dedicata usano CGfxGraphicsService.RunGpm
// (esecuzione sul main thread + completion dopo l'esecuzione). Il vecchio
// motore C# (CommonGraphics) è deprecato.
//
// Contratto: stesse firme dei metodi GraphicsManager.*_GPM usati dalla PCodeVM,
// completion park-based (mai attese).
using System;
using System.Linq;
using Basic.Runtime;
using CommonLib.Screens;

namespace Basic.IlBackend.PCode;

internal sealed class PCodeGraphics
{
    internal static PCodeGraphics Instance { get; } = new();

    private CGfxGraphicsService _c = new();

    /// <summary>Collega il router all'host corrente (CGfxGraphicsService; in headless un
    /// servizio C diretto, lo stato vive nel runtime C).</summary>
    internal static void Bind(IRuntimeHost host) => Instance._c = host.Graphics as CGfxGraphicsService ?? new CGfxGraphicsService();

    internal bool IsScreenOn => CGfxGraphicsService.IsScreenOnC;

    /// <summary>Spazio coordinate DICHIARATO (SCREEN ... USE CELLS|PIXELS). Motore unico: runtime C.</summary>
    internal void CoordMode(int mode)
    {
        _c.ScreenCoords(mode);
    }

    internal void TextMode(int mode)
    {
        _c.TextMode(mode);
    }

    internal int CurrentScreenMode => CGfxGraphicsService.CurrentModeC;

    internal int CharCellWidth => (int)_c.CharCellWidthC;

    internal int ScreenWidth => _c.ScreenWidthC;

    internal int ScreenHeight => _c.ScreenHeightC;

    internal (int X, int Y) CursorPosition => _c.CursorPositionC;

    /// <summary>WINDOW SHOW/HIDE (globale) — visibilita' della finestra dello screen.</summary>
    internal void WindowVisible(bool visible)
    {
        _c.WindowVisible(visible);
    }

    internal void EnqueueGpmOperation(Func<object?> op, Action<object?, Exception?> cb)
    {
        _c.RunGpm(op, cb);
    }

    internal void SetViewport(int x1, int y1, int x2, int y2)
    {
        _c.ViewPort(x1, y1, x2, y2);
    }

    internal int CharCellHeight => (int)_c.CharCellHeightC;

    /// <summary>Risoluzione colore per le finestre PIXEL: runtime C (palette/flag RGB/ARGB).</summary>
    internal uint GfxResolveColor(object? value, uint fallback)
        => CGfxGraphicsService.ResolveColorNative(value, fallback);

    // ── Screen / console grafica ──
    internal void SCREEN_GPM(int m, int ap, int vp, ScreenConfig? config, ScreenWindowMode swm,
        Action<object?, Exception?> cb)
    {
        var cfg = config ?? ScreenConfig.GetDefault((ScreenMode)m);
        _c.ScreenGpm(m, cfg.LogicalWidth, cfg.LogicalHeight, 32, cb);
    }

    internal void SCREENSET_GPM(int? v, int? a, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.ScreenSetPages(v, a), cb);
    }

    internal void CLS_GPM(int? c, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.Clear(c), cb);
    }

    internal void COLOR_GPM(int? f, int? b, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.Color(f, b), cb);
    }

    internal void LOCATE_GPM(int x, int y, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.Locate(x, y), cb);
    }

    internal void PRINT_GPM(string t, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.Print(t), cb);
    }

    internal void PSET_GPM(double x, double y, int? c, Action<object?, Exception?> cb)
    {
        // PSET con colore null = PRESET (pixel → BACKGROUND, parità IL Preset): passare
        // -1 al C userebbe il FOREGROUND (resolve_color(-1)=fg) → 15 invece di 0.
        _c.RunGpm(() => { if (c is null) _c.Preset((int)x, (int)y); else _c.PSet((int)x, (int)y, c.Value); }, cb);
    }

    internal void POINT_GPM(int x, int y, Action<object?, Exception?> cb)
    {
        _c.PointGpm(x, y, cb);
    }

    internal void LINE_GPM(int x1, int y1, int x2, int y2, int? c, string? s, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.Line(x1, y1, x2, y2, c ?? -1, s), cb);
    }

    internal void CIRCLE_GPM(int x, int y, int r, int? c, double? sa, double? ea, double? a, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.CircleEx(x, y, r, c ?? -1, sa ?? 0, ea ?? (2 * Math.PI), a ?? 1.0), cb);
    }

    internal void PAINT_GPM(int x, int y, int? fc, int? bc, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.Paint(x, y, fc ?? -1, bc ?? -1), cb);
    }

    internal void DRAW_GPM(string cs, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.Draw(cs), cb);
    }

    /// <summary>DRAW con il risolutore di `X&lt;var$&gt;` (P7 blocco 6): la gamba passa i nomi dei
    /// propri GLOBALI e l'array dei valori; la tabella si compone all'esecuzione dell'operazione
    /// (valori correnti). Il turtle resta quello del runtime C condiviso.</summary>
    internal void DRAW_GPM(string cs, string[]? names, object?[]? globals, Action<object?, Exception?> cb)
    {
        if (names is null || names.Length == 0 || globals is null) { DRAW_GPM(cs, cb); return; }
        _c.RunGpm(() =>
        {
            var values = new object?[names.Length];
            for (int i = 0; i < names.Length; i++) values[i] = i < globals.Length ? globals[i] : null;
            CGfxGraphicsService.DrawWithVarsNative(cs, names, values);
        }, cb);
    }

    internal void DrawText_GPM(string text, int x, int y, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.DrawText(text, x, y, 0), cb);
    }

    internal void FONT_GPM(string p, int s, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.Font(p, s), cb);
    }

    internal void PCOPY_GPM(int sp, int dp, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.PCopy(sp, dp), cb);
    }

    internal void SAVE_SCREEN_GPM(string name, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.SaveScreen(name), cb);
    }

    internal void RESTORE_SCREEN_GPM(string name, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.RestoreScreen(name), cb);
    }

    internal void TAB_ZONE_GPM(Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.GraphicsTabZone(), cb);
    }

    internal void PALETTE_GPM(int index, int r, int g, int b, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.Palette(index, r, g, b), cb);
    }

    internal void VIEW_GPM(int x1, int y1, int x2, int y2, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.ViewPort(x1, y1, x2, y2), cb);
    }

    internal void SYNC_GPM(Action<object?, Exception?> cb)
    {
        _c.SyncGpm(cb);
    }

    // ── Immagini / texture ──
    internal void IMAGEGET_GPM(int x, int y, int w, int h, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => (object?)_c.ImageGet(x, y, x + w - 1, y + h - 1), cb);
    }

    internal void IMAGEPUT_GPM(int x, int y, int[] i, string m, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.ImagePut(x, y, i, 0), cb);
    }

    internal void IMAGEPUTS_GPM(int[] spriteData, int[] positions, string mode, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.ImagePuts(spriteData, positions, 0), cb);
    }

    internal void LOAD_TEXTURE_GPM(string filePath, Action<object?, Exception?> cb)
    {
        _c.LoadTextureGpm(filePath, cb);
    }

    internal void DRAW_TEXTURE_GPM(int textureId, int x, int y, double rotation, double scaleX, double? scaleY,
        int color, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.DrawTextureEx(textureId, x, y, rotation, scaleX, scaleY ?? scaleX, color), cb);
    }

    internal void DRAW_TEXTURES_GPM(int textureId, Array xPos, Array yPos, Array rotations, Array scales,
        Action<object?, Exception?> cb)
    {
        _c.RunGpm(() =>
        {
            var n = Math.Min(Math.Min(xPos.Length, yPos.Length), Math.Min(rotations.Length, scales.Length));
            for (var i = 0; i < n; i++)
            {
                var sc = Convert.ToDouble(scales.GetValue(i));
                _c.DrawTextureEx(textureId, Convert.ToInt32(xPos.GetValue(i)), Convert.ToInt32(yPos.GetValue(i)),
                    Convert.ToDouble(rotations.GetValue(i)), sc, sc, -1);
            }
        }, cb);
    }

    internal void EnqueuePixelBuffer(byte[] argb, int width, int height)
    {
        var px = new uint[width * height];
        for (var i = 0; i < px.Length; i++)
            px[i] = (uint)((argb[i * 4 + 3] << 24) | (argb[i * 4 + 2] << 16) | (argb[i * 4 + 1] << 8) | argb[i * 4]);
        _c.DrawPixelBuffer(width, height, px);
    }

    internal void UnloadTexture(int textureId)
    {
        _c.UnloadTextureC(textureId);
    }

    internal void UnloadFont()
    {
        _c.UnloadFontC();
    }

    // ── Finestre / viewport ──
    internal void SetWindow(double x1, double y1, double x2, double y2, bool screen)
    {
        _c.Window((int)x1, (int)y1, (int)x2, (int)y2);
    }

    internal void WINDOW_GPM(double x1, double y1, double x2, double y2, bool screen, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.Window((int)x1, (int)y1, (int)x2, (int)y2), cb);
    }

    internal void ResetViewportAndWindow()
    {
        _c.ViewPort(0, 0, 0, 0);
        _c.Window(0, 0, 0, 0);
    }

    // ── Collisioni ──
    internal bool Collide(int id1, int id2)
        /* Convenzione BASIC: -1 = collisione, 0 = no. `_c.SpriteCollide` (motore C) ritorna
         * -1/0 → il vecchio `> 0` era SEMPRE falso: su PCode `COLLIDE()` rispondeva 0 anche
         * con gli sprite sovrapposti (C99/IL/VM-C davano -1). */
        => _c.SpriteCollide(id1, id2) != 0;

    /* COLLIDEPIXELS: pixel OPACHI, non l'AABB (motore C `gmb_gfx_collide_pixels`). */
    internal bool CollidePixels(int id1, int id2)
        => _c.SpriteCollidePixels(id1, id2) != 0;

    internal int[] CollideAll(int id)
    {
        return _c.SpriteCollideAll(id)
            .Select(o => Convert.ToInt32(o))
            .ToArray();
    }

    // AABB puro su array (nessun sistema sprite): motore C (`gmb_gfx_collide_batch`, CPU-only).
    internal int[] CollideBatch(float[] xs, float[] ys, float w, float h)
        => CGfxGraphicsService.CollideBatchNative(xs, ys, w, h);

    internal System.Collections.Generic.List<(int id1, int id2, float x, float y)> TakeLastCollisions()
    {
        return _c.TakeLastCollisions()
            .Select(h => (h.Id1, h.Id2, h.X, h.Y))
            .ToList();
    }

    // ── Sprite / tilemap / poligoni ──
    internal void POLYGON_GPM((float x, float y)[] points, int color, Action<object?, Exception?> cb)
    {
        var flat = new float[points.Length * 2];
        for (var i = 0; i < points.Length; i++) { flat[i * 2] = points[i].x; flat[i * 2 + 1] = points[i].y; }
        _c.RunGpm(() => _c.Polygon(flat, color), cb);
    }

    internal void SPRITEDEF_LOAD_GPM(int spriteId, int width, int height, byte[] pixelData, Action<object?, Exception?> cb)
    {
        // RGBA (byte) → packed 0xRRGGBB (0 = trasparente), contratto gmb_gfx_sprite_def.
        var packed = new int[width * height];
        for (var i = 0; i < packed.Length; i++)
        {
            var a = pixelData[i * 4 + 3];
            packed[i] = a == 0 ? 0 : (pixelData[i * 4] << 16) | (pixelData[i * 4 + 1] << 8) | pixelData[i * 4 + 2];
        }
        _c.RunGpm(() => _c.SpriteDef(spriteId, width, height, packed), cb);
    }

    internal void SPRITE_LOAD_GPM(string filePath, Action<object?, Exception?> cb)
    {
        _c.SpriteLoadGpm(filePath, cb);
    }

    internal void SPRITE_SET_POSITION_GPM(int spriteId, float x, float y, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.SpriteSetPosition(spriteId, x, y), cb);
    }

    internal void SPRITE_SET_SCALE_GPM(int spriteId, float sx, float sy, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.SpriteSetScale(spriteId, sx, sy), cb);
    }

    internal void SPRITE_SET_ROTATION_GPM(int spriteId, float degrees, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.SpriteSetRotation(spriteId, degrees), cb);
    }

    // P7 blocco 3 — gruppi, path e MOVETO a tick. Il motore C li ha; la PCodeVM senza motore
    // solleva un errore BASIC esplicito e catturabile (canone COLLIDEPIXELS/LAYER), mai un no-op.
    /* P7 blocco 3 — i tre comandi cambiano stato in modo SINCRONO: chiamano il servizio C
     * direttamente (drena le ops, poi parla al motore), così un rifiuto — dimensioni, path
     * non compilabile, id inesistente — è un BasicException che la PCodeVM traduce in un
     * errore BASIC catturabile da TRY/CATCH. Dentro RunGpm la callback la inghiottirebbe. */
    internal void SPRITE_SET_SIZE_GPM(int spriteId, int w, int h, Action<object?, Exception?> cb)
    {
        _c.SpriteSetSize(spriteId, w, h);
        cb(null, null);
    }

    internal void SPRITE_SET_PATH_GPM(int spriteId, string program, Action<object?, Exception?> cb)
    {
        _c.SpriteSetPath(spriteId, program);
        cb(null, null);
    }

    internal void SPRITE_MOVETO_GPM(int spriteId, float x, float y, int ticks, Action<object?, Exception?> cb)
    {
        _c.SpriteMoveTo(spriteId, x, y, ticks);
        cb(null, null);
    }

    internal void SPRITE_ON_GPM(int spriteId, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.SpriteSetVisible(spriteId, true), cb);
    }

    internal void SPRITE_OFF_GPM(int spriteId, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.SpriteSetVisible(spriteId, false), cb);
    }

    internal void SPRITE_PRIORITY_GPM(int spriteId, int priority, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.SpriteSetPriority(spriteId, priority), cb);
    }

    internal void SPRITE_TRANSFORM_GPM(int spriteId, long matrixId, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.SpriteSetMatrix(spriteId, matrixId), cb);
    }

    internal void SPRITE_SET_MATRIX_GPM(int spriteId, long matrixId, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.SpriteSetMatrix(spriteId, matrixId), cb);
    }

    internal void GetSpriteImagePixelsGpm(int spriteId, Action<object?, Exception?> cb)
    {
        _c.SpriteGetPixelsGpm(spriteId, cb);
    }

    internal void TILEMAP_LOAD_GPM(int textureId, int tileW, int tileH, int tilesPerRow, int mapW, int mapH, int[] tiles,
        Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.TilemapLoad(textureId, tileW, tileH, tilesPerRow, mapW, mapH, tiles), cb);
    }

    internal void TILEMAP_SET_GPM(int row, int col, int tileIndex, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.TilemapSet(row, col, tileIndex), cb);
    }

    internal void TILEMAP_OFFSET_GPM(float x, float y, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.TilemapSetOffset(x, y), cb);
    }

    internal void TILEMAP_SCROLL_GPM(float dx, float dy, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.TilemapScroll(dx, dy), cb);
    }

    internal void TILEMAP_DRAW_GPM(Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.TilemapDraw(), cb);
    }

    // ── Chart ──
    internal void ChartCreate_GPM(string title, string xLabel, string yLabel, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => (object?)(long)_c.ChartCreate(title, xLabel, yLabel), cb);
    }

    internal void ChartPlot_GPM(long handle, double[] xData, double[] yData, string plotType, string legend,
        Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.ChartPlot(handle, xData, yData, plotType, legend), cb);
    }

    internal void ChartFinancial_GPM(long handle, object[] ohlc, string plotType, string legend,
        Action<object?, Exception?> cb)
    {
        var data = new double[ohlc.Length];
        for (var i = 0; i < ohlc.Length; i++) data[i] = Convert.ToDouble(ohlc[i]);
        _c.RunGpm(() => _c.ChartFinancialC(handle, data, plotType, legend), cb);
    }

    internal void ChartClear_GPM(long handle, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.ChartClear(handle), cb);
    }

    internal void ChartClose_GPM(long handle, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.ChartClose(handle), cb);
    }

    /// <summary>CHART.SAVE handle, path: salva il PNG del grafico (gmb_gfx_chart_save).</summary>
    internal void ChartSave_GPM(long handle, string path, Action<object?, Exception?> cb)
        => _c.RunGpm(() => _c.ChartSave(handle, path), cb);

    /// <summary>CHART SHOW handle, x, y: mostra il grafico alla posizione (x,y)
    /// (gmb_gfx_chart_show, parity IL → IGraphicsService.ChartShow).</summary>
    internal void ChartShow_GPM(long handle, int x, int y, Action<object?, Exception?> cb)
    {
        _c.RunGpm(() => _c.ChartShow(handle, x, y), cb);
    }

    // ── Matrici 3D: la cache mondo/vista/proiezione era del renderer C# (deprecato);
    // il motore C non la usa (le matrici degli sprite passano da SPRITE SET MATRIX).
    // No-op come su IL (`IlRuntime.MatrixSetTransformMatrix`), mai errore.
    internal void UPDATE_WORLD_MATRIX_GPM(long matrixId, Action<object?, Exception?> cb) => cb(null, null);
    internal void UPDATE_VIEW_MATRIX_GPM(long matrixId, Action<object?, Exception?> cb) => cb(null, null);
    internal void UPDATE_PROJECTION_MATRIX_GPM(long matrixId, Action<object?, Exception?> cb) => cb(null, null);
}
