// FILE: CommonLib.Graphics.GfxWindowManager.cs
//
// Window manager PIXEL — <b>proxy P/Invoke</b> sul runtime C.
//
// Lo stato (finestre, z-order, focus, id, desktop, drag/resize, colori, contenuto) vive
// SOLO in C: `gmb_window_manager_static()` (rect/ordine/stato) + il modello `gmb_winstmt_*`
// (DEFINE, compositor, hit-test, mouse). Questa classe non tiene nessuna lista né uno stato
// duplicato: la vecchia implementazione C# (777 righe con stato e renderer propri) è
// archiviata in GMBasicMonoRepo-Deprecated/CommonGraphics/Graphics/GfxWindowManager.cs.
//
// La geometria è in PIXEL LOGICI (title 24, padding client 6, pulsanti a destra, bordo
// resize 4 px) come nel vecchio compositor: le API C espongono esattamente questi valori.

namespace CommonLib.Graphics;

/// <summary>Stato di una finestra pixel.</summary>
public enum GfxWindowState
{
    Floating,
    SnappedLeft,
    SnappedRight,
    Maximized,
    Tiled,
    Minimized
}

/// <summary>Zona di snap pixel: metà sinistra o destra.</summary>
public enum GfxSnapZone
{
    Left,
    Right
}

/// <summary>Finestra pixel: binding sottile sulla finestra C (gmb_managed_window_t).</summary>
public sealed class PixelWindow : IDisposable
{
    // Handle alla struct C (gmb_managed_window_t): il modello C è l'unica sorgente.
    internal IntPtr C;
    private readonly bool _ownsSnapshot;

    internal PixelWindow(IntPtr c, bool ownsSnapshot = false)
    {
        C = c;
        _ownsSnapshot = ownsSnapshot;
    }

    ~PixelWindow()
    {
        if (_ownsSnapshot && C != IntPtr.Zero)
        {
            try { GfxWmNative.gmb_managed_window_snapshot_free(C); } catch { }
            C = IntPtr.Zero;
        }
    }

    public void Dispose()
    {
        if (_ownsSnapshot && C != IntPtr.Zero)
        {
            GfxWmNative.gmb_managed_window_snapshot_free(C);
            C = IntPtr.Zero;
        }
        GC.SuppressFinalize(this);
    }

    // id dei campi del binding C (gmb_tui_windowmanager.c: enum GMB_MWF_*)
    private const int F_X = 0, F_Y = 1, F_W = 2, F_H = 3, F_Z = 4, F_STATE = 5,
        F_SHADOW = 8, F_FOCUSED = 9, F_MINIMIZED = 10, F_DESKTOP = 11,
        F_CURSOR_LINE = 12, F_CURSOR_COL = 13, F_SCROLL = 14, F_CLOSABLE = 16,
        F_DRAGGABLE = 17, F_ID = 18, F_RX = 19, F_RY = 20, F_RW = 21, F_RH = 22,
        F_EDITABLE = 23, F_BODY_COLOR = 24, F_FG_COLOR = 25, F_TITLE_COLOR = 26,
        F_PIXEL = 27, F_RADIUS = 28, F_RESIZABLE = 29;

    private int Get(int f) => GfxWmNative.GetInt(C, f);
    private void Set(int f, int v) => GfxWmNative.SetInt(C, f, v);

    public int Id { get => Get(F_ID); set { /* id immutabile nel modello C */ } }
    public string Name
    {
        get => GfxWmNative.GetStr(C, 1);
        set => GfxWmNative.SetStr(C, 1, value ?? "");
    }
    public string Title
    {
        get => GfxWmNative.GetStr(C, 0);
        set => GfxWmNative.SetStr(C, 0, value ?? "");
    }
    public int X { get => Get(F_X); set => Set(F_X, value); }
    public int Y { get => Get(F_Y); set => Set(F_Y, value); }
    public int W { get => Get(F_W); set => Set(F_W, value); }
    public int H { get => Get(F_H); set => Set(F_H, value); }
    public int Z { get => Get(F_Z); set => Set(F_Z, value); }

    /// <summary>Stato: mappato fra GfxWindowState (C#) e stati C (0 floating, 1 maximized,
    /// 2 minimized, 3 snapped-left, 4 snapped-right, 5 tiled).</summary>
    public GfxWindowState State
    {
        get
        {
            if (Get(F_MINIMIZED) != 0) return GfxWindowState.Minimized;
            return Get(F_STATE) switch
            {
                1 => GfxWindowState.Maximized,
                3 => GfxWindowState.SnappedLeft,
                4 => GfxWindowState.SnappedRight,
                5 => GfxWindowState.Tiled,
                _ => GfxWindowState.Floating,
            };
        }
        set
        {
            Set(F_MINIMIZED, value == GfxWindowState.Minimized ? 1 : 0);
            Set(F_STATE, value switch
            {
                GfxWindowState.Maximized => 1,
                GfxWindowState.SnappedLeft => 3,
                GfxWindowState.SnappedRight => 4,
                GfxWindowState.Tiled => 5,
                _ => 0,
            });
        }
    }

    public int RestoreX { get => Get(F_RX); set => Set(F_RX, value); }
    public int RestoreY { get => Get(F_RY); set => Set(F_RY, value); }
    public int RestoreW { get => Get(F_RW); set => Set(F_RW, value); }
    public int RestoreH { get => Get(F_RH); set => Set(F_RH, value); }
    public bool Focused { get => Get(F_FOCUSED) != 0; set => Set(F_FOCUSED, value ? 1 : 0); }
    public bool Shadow { get => Get(F_SHADOW) != 0; set => Set(F_SHADOW, value ? 1 : 0); }
    public int BorderRadius { get => Get(F_RADIUS); set => Set(F_RADIUS, value); }
    public bool Closable { get => Get(F_CLOSABLE) != 0; set => Set(F_CLOSABLE, value ? 1 : 0); }
    public bool Draggable { get => Get(F_DRAGGABLE) != 0; set => Set(F_DRAGGABLE, value ? 1 : 0); }
    public bool Resizable { get => Get(F_RESIZABLE) != 0; set => Set(F_RESIZABLE, value ? 1 : 0); }
    public int Desktop { get => Get(F_DESKTOP); set => Set(F_DESKTOP, value); }

    /// <summary>Colori per-finestra (ARGB). 0 = colore del tema.</summary>
    public uint BodyColor { get => (uint)Get(F_BODY_COLOR); set => Set(F_BODY_COLOR, (int)value); }
    public uint FgColor { get => (uint)Get(F_FG_COLOR); set => Set(F_FG_COLOR, (int)value); }
    public uint TitleColor { get => (uint)Get(F_TITLE_COLOR); set => Set(F_TITLE_COLOR, (int)value); }

    public List<string> Lines
    {
        get
        {
            var n = GfxWmNative.LinesCount(C);
            var list = new List<string>(n);
            for (var i = 0; i < n; i++) list.Add(GfxWmNative.GetLine(C, i));
            return list;
        }
        set
        {
            GfxWmNative.LinesClear(C);
            if (value is null) return;
            foreach (var line in value)
                GfxWmNative.LineInsert(C, GfxWmNative.LinesCount(C), line);
        }
    }

    public int ScrollOffset { get => Get(F_SCROLL); set => Set(F_SCROLL, value); }
    public bool Editable { get => Get(F_EDITABLE) != 0; set => Set(F_EDITABLE, value ? 1 : 0); }
    public int CursorLine { get => Get(F_CURSOR_LINE); set => Set(F_CURSOR_LINE, value); }
    public int CursorCol { get => Get(F_CURSOR_COL); set => Set(F_CURSOR_COL, value); }

    public int TitleHeight => 24;
    public int ClientPadding => 6;

    /// <summary>Rettangolo client in pixel logici (title 24, padding 6): dal C.</summary>
    public (int x, int y, int w, int h) ClientRect
    {
        get
        {
            var r = new int[4];
            GfxWmNative.gmb_managed_window_client_rect_px(C, r);
            return (r[0], r[1], r[2], r[3]);
        }
    }

    public void AppendLine(string line)
        => GfxWmNative.PixelAppendLine(C, line ?? "", GfxWindowManager.CharHeight());

    public string SayAt(int row, int col, string text)
        => GfxWmNative.PixelSayAt(C, row, col, text ?? "", GfxWindowManager.CharWidth());

    public void BoxAt(int top, int left, int bottom, int right, string? border)
        => GfxWmNative.PixelBoxAt(C, top, left, bottom, right, border, GfxWindowManager.CharWidth());

    /// <summary>Snapshot STACCATO (SAVESCREEN sulla finestra pixel), copia C indipendente.</summary>
    public PixelWindow Snapshot()
    {
        var p = GfxWmNative.gmb_managed_window_snapshot_new(C);
        if (p == IntPtr.Zero)
            throw new InvalidOperationException("PixelWindow: snapshot C non allocato.");
        return new PixelWindow(p, ownsSnapshot: true);
    }

    public void RestoreFrom(PixelWindow snap)
    {
        if (snap is null) return;
        GfxWmNative.gmb_managed_window_restore_content(C, snap.C);
    }
}

/// <summary>Compositor di finestre pixel: proxy sul runtime C (nessuno stato locale).</summary>
public sealed class GfxWindowManager
{
    private static IntPtr M => GfxWmNative.gmb_window_manager_static();

    public GfxWindowManager()
    {
        // Finestre pixel e TUI convivono nel manager C: si distinguono per il flag `pixel`.
    }

    public int ScreenW
    {
        get { var r = new int[4]; GfxWmNative.gmb_window_manager_work_area4(M, r); return r[2]; }
        set => GfxWmNative.SyncWorkArea(Math.Max(1, value), ScreenH);
    }

    public int ScreenH
    {
        get { var r = new int[4]; GfxWmNative.gmb_window_manager_work_area4(M, r); return r[3]; }
        set => GfxWmNative.SyncWorkArea(ScreenW, Math.Max(1, value));
    }

    public int CurrentDesktop => GfxWmNative.gmb_window_manager_current_desktop(M);

    public void SwitchDesktop(int desktop)
    {
        var d = Math.Max(1, desktop);
        GfxWmNative.gmb_window_manager_switch_desktop(M, d);
        GfxWmNative.gmb_winstmt_desktop(d);
    }

    public void MoveWindowToDesktop(int id, int desktop)
        => GfxWmNative.gmb_window_manager_move_to_desktop(M, id, Math.Max(1, desktop));

    /// <summary>Finestre PIXEL (tutte, come la vecchia lista `windows`).</summary>
    public IReadOnlyList<PixelWindow> Windows
    {
        get
        {
            var total = GfxWmNative.gmb_window_manager_window_count(M, 0);
            if (total <= 0) return [];
            var ids = new int[total];
            var n = GfxWmNative.gmb_window_manager_pixel_ids(M, ids, total);
            var list = new List<PixelWindow>(n);
            for (var i = 0; i < n; i++)
                if (Get(ids[i]) is { } w) list.Add(w);
            return list;
        }
    }

    public int? ActiveId => FocusedId;

    public int AddWindow(string name, string title, int x, int y, int w, int h, bool shadow = true)
    {
        var id = GfxWmNative.Define(name, title, x, y, Math.Max(16, w), Math.Max(24, h), shadow);
        if (id < 0) return -1;
        if (Get(id) is { } win)
        {
            win.Closable = true;
            win.Draggable = true;
            win.Resizable = true;
            win.BorderRadius = 6;
        }
        GfxWmNative.gmb_window_manager_raise(M, id);
        return id;
    }

    public PixelWindow? Get(int id)
    {
        var ptr = GfxWmNative.gmb_window_manager_get(M, id);
        if (ptr == IntPtr.Zero) return null;
        if (GfxWmNative.GetInt(ptr, 27 /* F_PIXEL */) == 0) return null;   // finestra TUI
        return new PixelWindow(ptr);
    }

    public PixelWindow? Find(string name)
    {
        if (string.IsNullOrEmpty(name)) return null;
        var id = GfxWmNative.Id(name);
        var w = id >= 0 ? Get(id) : null;
        if (w is not null) return w;
        var titleId = GfxWmNative.FindPixelByTitle(M, name);
        return titleId >= 0 ? Get(titleId) : null;
    }

    public int? FocusedId
    {
        get
        {
            var id = GfxWmNative.gmb_window_manager_focused(M);
            if (id < 0) return null;
            return GfxWmNative.GetInt(GfxWmNative.gmb_window_manager_get(M, id), 27) != 0 ? id : null;
        }
    }

    public List<PixelWindow> ZOrdered
    {
        get
        {
            var total = GfxWmNative.gmb_window_manager_window_count(M, 0);
            if (total <= 0) return [];
            var ids = new int[total];
            var n = GfxWmNative.gmb_window_manager_zordered_ids(M, CurrentDesktop, 1, ids, total);
            var list = new List<PixelWindow>(n);
            for (var i = 0; i < n; i++)
                if (Get(ids[i]) is { } w) list.Add(w);
            return list;
        }
    }

    public int WindowCount => GfxWmNative.gmb_window_manager_pixel_count(M, CurrentDesktop);

    public PixelWindow? TopmostAt(int x, int y)
    {
        var id = GfxWmNative.gmb_window_manager_topmost_at(M, x, y);
        return id >= 0 ? Get(id) : null;
    }

    public void Raise(int id) => GfxWmNative.gmb_window_manager_raise(M, id);

    public void Select(int? id)
    {
        if (id is int nid) GfxWmNative.gmb_window_manager_select(M, nid);
        else GfxWmNative.gmb_window_manager_clear_focus(M);
    }

    public void Close(int id)
    {
        var wasFocused = FocusedId == id;
        GfxWmNative.gmb_window_manager_remove(M, id);
        if (wasFocused) { /* il C azzera il focus: nessuna finestra attiva */ }
    }

    public void MoveTo(int id, int x, int y) => GfxWmNative.gmb_window_manager_move_to(M, id, x, y);

    public void ResizeTo(int id, int wNew, int hNew)
    {
        var w = Get(id);
        if (w is null) return;
        GfxWmNative.gmb_window_manager_resize_by(M, id, Math.Max(16, wNew) - w.W, Math.Max(24, hNew) - w.H);
    }

    public void Snap(int id, GfxSnapZone zone)
        => GfxWmNative.gmb_window_manager_snap_zone(M, id, zone == GfxSnapZone.Left ? 0 : 1);

    public void MaximizeToggle(int id) => GfxWmNative.gmb_window_manager_maximize_toggle(M, id);

    public void Minimize(int id) => GfxWmNative.gmb_window_manager_minimize(M, id);

    public void Restore(int id)
    {
        var w = Get(id);
        if (w is null || w.State != GfxWindowState.Minimized) return;
        GfxWmNative.gmb_window_manager_restore(M, id);
        GfxWmNative.gmb_window_manager_unminimize(M, id);
        Raise(id);
    }

    public bool IsDragging => GfxWmNative.gmb_window_manager_is_dragging(M) != 0;

    public void StartDrag(int id, int x, int y) => GfxWmNative.gmb_window_manager_start_drag(M, id, x, y);
    public void UpdateDrag(int x, int y) => GfxWmNative.gmb_window_manager_update_drag(M, x, y);
    public void EndDrag() => GfxWmNative.gmb_window_manager_end_drag(M);

    public void StartResize(int id, int x, int y, string edge)
    {
        var w = Get(id);
        if (w is null || !w.Resizable || w.State != GfxWindowState.Floating) return;
        GfxWmNative.StartResize(M, id, x, y, edge);
    }

    public void UpdateResize(int x, int y) => GfxWmNative.gmb_window_manager_update_resize(M, x, y);
    public void EndResize() => GfxWmNative.gmb_window_manager_end_resize(M);

    /// <summary>Controllo titlebar sotto il punto: "close" / "maximize" / "minimize" / null (C).</summary>
    public string? ControlAt(PixelWindow w, int x, int y) =>
        GfxWmNative.ControlAt(w.Name, x, y) switch
        {
            1 => "close",
            2 => "minimize",
            3 => "maximize",
            _ => null
        };

    /// <summary>Bordo di resize sotto il cursore: "n"/"s"/"e"/"w"/"ne"/... o null (C).</summary>
    public string? ResizeEdgeAt(PixelWindow w, int x, int y)
    {
        if (!w.Resizable || w.State != GfxWindowState.Floating) return null;
        return GfxWmNative.ResizeEdgeAt(w.Name, x, y) switch
        {
            1 => "n", 2 => "s", 4 => "e", 8 => "w",
            5 => "ne", 9 => "nw", 6 => "se", 10 => "sw",
            _ => null
        };
    }

    /// <summary>Gestisce un evento mouse (coordinate LOGICHE). True se consumato (C).</summary>
    public bool HandleMouse(int kind, int x, int y) => GfxWmNative.gmb_winstmt_pixel_handle_mouse(kind, x, y) != 0;

    /// <summary>Composita tutte le finestre pixel (desktop + taskbar) sul buffer grafico (C).</summary>
    public void Render() => GfxWmNative.gmb_winstmt_render_all();

    public void SetStatusBar(string text) => GfxWmNative.SetStatusBar(M, text);

    public bool HasStatusText => GfxWmNative.HasStatus(M);

    /// <summary>Larghezza carattere corrente (per layout colonne nel client area).</summary>
    public static int CharWidth()
    {
        try { var w = GfxWmNative.gmb_gfx_text_width_logical("M"); return w > 0 ? w : 8; }
        catch { return 8; }
    }

    /// <summary>Altezza riga corrente (per layout righe nel client area).</summary>
    public static int CharHeight()
    {
        try { var h = GfxWmNative.gmb_gfx_text_height_logical(); return h > 0 ? h : 16; }
        catch { return 16; }
    }
}
