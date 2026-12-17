using System.Runtime.InteropServices;
using CommonLib.Screens;
using CommonLib.Clipboard;

namespace CommonLib.Consoles.Tui;

/// <summary>Zona di snap sinistra/destra.</summary>
public enum SnapZone { Left, Right }

/// <summary>Stato di una finestra gestita.</summary>
public enum WindowState
{
    Floating,
    SnappedLeft,
    SnappedRight,
    Maximized,
    Tiled
}

/// <summary>Stile del bordo finestra.</summary>
public enum FrameStyle
{
    Single,
    Double,
    Rounded
}

/// <summary>Griglia per tile layout.</summary>
public class TileGrid
{
    public int Rows { get; }
    public int Cols { get; }

    public TileGrid(int rows, int cols)
    {
        TuiPrimitivesNative.TileGridInit(rows, cols, out var r, out var c);
        Rows = r;
        Cols = c;
    }

    public int Cells => TuiPrimitivesNative.TileGridCells(Rows, Cols);

    public (int row, int col) RowCol(int index)
    {
        TuiPrimitivesNative.TileGridRowCol(Rows, Cols, index, out var r, out var c);
        return (r, c);
    }
}

/// <summary>Finestra gestita dal WindowManager.</summary>
public class ManagedWindow : IDisposable
{
    // Handle alla struct C (gmb_managed_window_t): il modello C e' l'unica sorgente;
    // questa classe e' un binding sottile (P/Invoke). Gli snapshot sono copie heap C.
    internal IntPtr C;
    private readonly bool _ownsSnapshot;

    internal ManagedWindow(IntPtr c, bool ownsSnapshot = false)
    {
        C = c;
        _ownsSnapshot = ownsSnapshot;
    }

    ~ManagedWindow()
    {
        if (_ownsSnapshot && C != IntPtr.Zero)
        {
            try { ClipperWmNative.gmb_managed_window_snapshot_free(C); } catch { }
            C = IntPtr.Zero;
        }
    }

    public void Dispose()
    {
        if (_ownsSnapshot && C != IntPtr.Zero)
        {
            ClipperWmNative.gmb_managed_window_snapshot_free(C);
            C = IntPtr.Zero;
        }
        GC.SuppressFinalize(this);
    }

    private const int F_X = 0, F_Y = 1, F_W = 2, F_H = 3, F_Z = 4, F_STATE = 5, F_BORDER = 6,
        F_FRAME = 7, F_SHADOW = 8, F_FOCUSED = 9, F_MINIMIZED = 10, F_DESKTOP = 11,
        F_CURSOR_LINE = 12, F_CURSOR_COL = 13, F_SCROLL = 14, F_LINES_COUNT = 15,
        F_CLOSABLE = 16, F_DRAGGABLE = 17, F_ID = 18, F_RX = 19, F_RY = 20, F_RW = 21,
        F_RH = 22, F_EDITABLE = 23;

    private int Get(int f) => ClipperWmNative.GetInt(C, f);
    private void Set(int f, int v) => ClipperWmNative.SetInt(C, f, v);
    private string GetS(int f) => ClipperWmNative.GetStr(C, f);
    private void SetS2(int f, string v) => ClipperWmNative.SetStr(C, f, v);

    public int Id { get => Get(F_ID); set { /* id immutabile nel modello C */ } }
    public string Title { get => GetS(0); set => SetS2(0, value ?? ""); }
    /// <summary>Nome della finestra (dal DEFINE, es. "Edit") — distinto dal Title (es. "Editor").</summary>
    public string Name { get => GetS(1); set => SetS2(1, value ?? ""); }

    public ScreenRect Rect
    {
        get => new(Get(F_X), Get(F_Y), Get(F_W), Get(F_H));
        set { Set(F_X, value.X); Set(F_Y, value.Y); Set(F_W, value.W); Set(F_H, value.H); }
    }
    public int Z { get => Get(F_Z); set => Set(F_Z, value); }
    public WindowState State { get => (WindowState)Get(F_STATE); set => Set(F_STATE, (int)value); }
    public ScreenRect RestoreRect
    {
        get => new(Get(F_RX), Get(F_RY), Get(F_RW), Get(F_RH));
        set { Set(F_RX, value.X); Set(F_RY, value.Y); Set(F_RW, value.W); Set(F_RH, value.H); }
    }
    public bool Minimized { get => Get(F_MINIMIZED) != 0; set => Set(F_MINIMIZED, value ? 1 : 0); }
    public PanelBorder Border { get => (PanelBorder)Get(F_BORDER); set => Set(F_BORDER, (int)value); }
    public bool Shadow { get => Get(F_SHADOW) != 0; set => Set(F_SHADOW, value ? 1 : 0); }
    public FrameStyle FrameStyle { get => (FrameStyle)Get(F_FRAME); set => Set(F_FRAME, (int)value); }
    public int Desktop { get => Get(F_DESKTOP); set => Set(F_DESKTOP, value); }
    public bool Focused { get => Get(F_FOCUSED) != 0; set => Set(F_FOCUSED, value ? 1 : 0); }
    public bool Closable { get => Get(F_CLOSABLE) != 0; set => Set(F_CLOSABLE, value ? 1 : 0); }
    public bool Draggable { get => Get(F_DRAGGABLE) != 0; set => Set(F_DRAGGABLE, value ? 1 : 0); }

    // ── Contenuto della finestra (buffer + scroll) ──
    private CWindowLines? _proxyLines;
    /// <summary>Righe del contenuto: vista sul buffer C.</summary>
    public IList<string> Lines
    {
        get => _proxyLines ??= new CWindowLines(this);
        set => ClipperWmNative.SetLines(C, value?.ToList() ?? []);
    }
    public int ScrollOffset { get => Get(F_SCROLL); set => Set(F_SCROLL, value); }
    /// <summary>Se true il contenuto accetta editing da tastiera.</summary>
    public bool Editable { get => Get(F_EDITABLE) != 0; set => Set(F_EDITABLE, value ? 1 : 0); }
    public int CursorLine { get => Get(F_CURSOR_LINE); set => Set(F_CURSOR_LINE, value); }
    public int CursorCol { get => Get(F_CURSOR_COL); set => Set(F_CURSOR_COL, value); }

    /// <summary>Aggiunge una riga al buffer e scrolla in fondo se eravamo in coda.</summary>
    public void AppendLine(string line) => ClipperWmNative.AppendLine(C, line ?? "");

    /// <summary>Imposta il buffer (array di righe) e riporta lo scroll in cima.</summary>
    public void SetLines(IEnumerable<string> lines)
        => ClipperWmNative.SetLines(C, lines?.ToList() ?? []);

    /// <summary>Scroll verticale vincolato ai limiti del buffer.</summary>
    public void ScrollTo(int offset) => ClipperWmNative.ScrollTo(C, offset);
    public void ScrollBy(int delta) => ClipperWmNative.ScrollBy(C, delta);

    /// <summary>Scrive un testo alla riga relativa `row` e colonna relativa `col` della
    /// viewport. Ritorna la riga scritta.</summary>
    public string SayAt(int row, int col, string text)
        => ClipperWmNative.SayAt(C, row, col, text ?? "");

    /// <summary>Disegna un box (bordi) alle coordinate relative della viewport.</summary>
    public void BoxAt(int top, int left, int bottom, int right, string? border)
        => ClipperWmNative.BoxAt(C, top, left, bottom, right, border);

    /// <summary>Snapshot del buffer (SAVESCREEN sulla finestra): copia C indipendente.</summary>
    public ManagedWindow Snapshot()
    {
        var p = ClipperWmNative.gmb_managed_window_snapshot_new(C);
        if (p == IntPtr.Zero)
            throw new InvalidOperationException("ManagedWindow: snapshot C non allocato.");
        return new ManagedWindow(p, ownsSnapshot: true);
    }

    /// <summary>Ripristina lo snapshot del buffer (RESTORESCREEN sulla finestra).</summary>
    public void RestoreFrom(ManagedWindow snap)
    {
        if (snap is null) return;
        ClipperWmNative.gmb_managed_window_restore_content(C, snap.C);
    }

    /// <summary>Rettangolo interno del contenuto (esclude titolo e bordi).</summary>
    public ScreenRect ContentRect
    {
        get { var r = ClipperWmNative.gmb_managed_window_content_rect(C); return new(r.x, r.y, r.w, r.h); }
    }

    /// <summary>Rettangolo della titlebar (riga superiore di Rect).</summary>
    public ScreenRect TitlebarRect
    {
        get { var r = ClipperWmNative.gmb_managed_window_titlebar_rect(C); return new(r.x, r.y, r.w, r.h); }
    }

    /// <summary>Colonne dei pulsanti titlebar in stile Turbo Vision: (close, min, max) offset da Rect.X.</summary>
    public (int close, int min, int max) ControlColumns
    {
        get
        {
            var w = Rect.W;
            return (2, w - 8, w - 5);
        }
    }

    /// <summary>Quale controllo titlebar si trova nel punto globale (x,y), se presente.</summary>
    public WinControl? ControlAt(int x, int y)
        => ClipperWmNative.gmb_managed_window_control_at(C, x, y) switch
        { 1 => WinControl.Close, 2 => WinControl.Minimize, 3 => WinControl.Maximize, _ => (WinControl?)null };

    /// <summary>Bordo di resize sotto il cursore, se presente: null / "s" / "e" / "w" / "ne" / "nw" / "se" / "sw".</summary>
    public string? ResizeEdgeAt(int x, int y)
        => ClipperWmNative.gmb_managed_window_resize_edge_at(C, x, y) switch
        { 2 => "s", 4 => "e", 8 => "w", 5 => "ne", 9 => "nw", 6 => "se", 10 => "sw", _ => (string?)null };

    /// <summary>Vista IList&lt;string&gt; sul buffer C (line_set/insert/remove).</summary>
    private sealed class CWindowLines(ManagedWindow w) : IList<string>
    {
        public string this[int index]
        {
            get => ClipperWmNative.GetLine(w.C, index);
            set => ClipperWmNative.LineSet(w.C, index, value);
        }
        public int Count => ClipperWmNative.LinesCount(w.C);
        public bool IsReadOnly => false;
        public void Add(string item) => ClipperWmNative.LineInsert(w.C, Count, item);
        public void Clear() => ClipperWmNative.SetLines(w.C, Array.Empty<string>());
        public bool Contains(string item) { for (int i = 0; i < Count; i++) if (this[i] == item) return true; return false; }
        public void CopyTo(string[] array, int arrayIndex) { for (int i = 0; i < Count; i++) array[arrayIndex + i] = this[i]; }
        public IEnumerator<string> GetEnumerator() { for (int i = 0; i < Count; i++) yield return this[i]; }
        System.Collections.IEnumerator System.Collections.IEnumerable.GetEnumerator() => GetEnumerator();
        public int IndexOf(string item) { for (int i = 0; i < Count; i++) if (this[i] == item) return i; return -1; }
        public void Insert(int index, string item) => ClipperWmNative.LineInsert(w.C, index, item);
        public bool Remove(string item) { int i = IndexOf(item); if (i < 0) return false; RemoveAt(i); return true; }
        public void RemoveAt(int index) => ClipperWmNative.LineRemove(w.C, index);
    }
}

/// <summary>Argomenti degli eventi di finestra.</summary>
public class WindowEventArgs : EventArgs
{
    public WindowEventArgs(int id) => Id = id;

    public int Id { get; }
    public string Title { get; init; } = "";
    public ScreenRect Rect { get; init; }
    public WindowState State { get; init; }
    public bool Handled { get; set; }
    public bool Cancel { get; set; }
}

/// <summary>Window Manager: gestisce finestre multiple con z-order, focus, e layout.</summary>
/// <summary>
/// Window Manager — <b>proxy P/Invoke</b> sul runtime C (<c>gmb_window_manager_t</c>).
///
/// Lo stato (finestre, z-order, focus, id, desktop, drag/resize, statusbar, contenuto)
/// vive <b>solo in C</b>: questa classe non tiene nessuna copia. Ogni operazione delega a
/// <c>gmb_window_manager_*</c> e ogni lettura torna dal C; gli eventi (<c>WindowOpened</c>,
/// <c>WindowClosed</c>, …) sono emessi qui come esito dell'operazione, non da uno stato
/// duplicato. La vecchia implementazione C# è archiviata in
/// <c>GMBasicMonoRepo-Deprecated/ClipperLib/Controls/WindowManager.cs</c>.
/// </summary>
public class WindowManager
{
    private readonly IntPtr _c;

    public WindowManager(ScreenRect workArea)
    {
        _c = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_new(workArea.X, workArea.Y, workArea.W, workArea.H);
    }

    ~WindowManager()
    {
        try { CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_free(_c); } catch { }
    }

    // ── Eventi ────────────────────────────────────────────────────

    public event EventHandler<WindowEventArgs>? WindowOpening;
    public event EventHandler<WindowEventArgs>? WindowOpened;
    public event EventHandler<WindowEventArgs>? WindowClosing;
    public event EventHandler<WindowEventArgs>? WindowClosed;
    public event EventHandler<WindowEventArgs>? WindowMoved;
    public event EventHandler<WindowEventArgs>? WindowResized;
    public event EventHandler<WindowEventArgs>? WindowStateChanged;
    public event EventHandler<WindowEventArgs>? WindowFocused;
    public event EventHandler<WindowEventArgs>? WindowMinimized;
    public event EventHandler<WindowEventArgs>? WindowRestored;

    private WindowEventArgs Args(int id)
    {
        var w = Get(id);
        return new WindowEventArgs(id)
        {
            Title = w?.Title ?? "",
            Rect = w?.Rect ?? default,
            State = w?.State ?? WindowState.Floating,
        };
    }

    protected virtual void OnWindowOpening(WindowEventArgs e) => WindowOpening?.Invoke(this, e);
    protected virtual void OnWindowOpened(WindowEventArgs e) => WindowOpened?.Invoke(this, e);
    protected virtual void OnWindowClosing(WindowEventArgs e) => WindowClosing?.Invoke(this, e);
    protected virtual void OnWindowClosed(WindowEventArgs e) => WindowClosed?.Invoke(this, e);
    protected virtual void OnWindowMoved(WindowEventArgs e) => WindowMoved?.Invoke(this, e);
    protected virtual void OnWindowResized(WindowEventArgs e) => WindowResized?.Invoke(this, e);
    protected virtual void OnWindowStateChanged(WindowEventArgs e) => WindowStateChanged?.Invoke(this, e);
    protected virtual void OnWindowFocused(WindowEventArgs e) => WindowFocused?.Invoke(this, e);
    protected virtual void OnWindowMinimized(WindowEventArgs e) => WindowMinimized?.Invoke(this, e);
    protected virtual void OnWindowRestored(WindowEventArgs e) => WindowRestored?.Invoke(this, e);

    // ── Work area / statusbar ─────────────────────────────────────

    public ScreenRect WorkArea
    {
        get { var r = new int[4]; CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_work_area4(_c, r); return new(r[0], r[1], r[2], r[3]); }
        set => CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_sync_workarea(_c, Math.Max(1, value.W), Math.Max(1, value.H));
    }

    /// <summary>Sincronizza l'area di lavoro con le dimensioni REALI del buffer di render.</summary>
    public void SyncWorkArea(int width, int height)
    {
        var r = new int[4]; CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_work_area4(_c, r);
        var w = Math.Max(1, width);
        var h = Math.Max(1, height);
        if (r[2] != w || r[3] != h)
            CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_sync_workarea(_c, w, h);
    }

    public void SetStatusBar(string text)
    {
        var p = Marshal.StringToHGlobalAnsi(text ?? "");
        try { CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_set_statusbar(_c, p); }
        finally { Marshal.FreeHGlobal(p); }
    }

    public bool HasStatusText => CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_has_status(_c) != 0;

    // ── Virtual Desktops ──────────────────────────────────────────

    public int CurrentDesktop => CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_current_desktop(_c);

    public void SwitchDesktop(int desktop)
    {
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_switch_desktop(_c, Math.Max(1, desktop));
    }

    public void MoveWindowToDesktop(int windowId, int desktop)
    {
        if (Get(windowId) is null) return;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_move_to_desktop(_c, windowId, Math.Max(1, desktop));
    }

    public void MoveWindowToDesktop(string name, int desktop)
    {
        if (FindByTitle(name) is int id) MoveWindowToDesktop(id, desktop);
    }

    public int WindowCount =>
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_window_count(_c,
            CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_current_desktop(_c));

    public int TotalWindowCount => CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_window_count(_c, 0);

    // ── Window CRUD ────────────────────────────────────────────────

    public int AddWindow(string title, ScreenRect rect)
    {
        var nextId = 1;
        for (var i = 0; i < TotalWindowCount; i++)
        {
            var wid = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_window_id_at(_c, i);
            if (wid >= nextId) nextId = wid + 1;
        }

        var ev = new WindowEventArgs(nextId) { Title = title, Rect = rect, State = WindowState.Floating };
        OnWindowOpening(ev);
        if (ev.Cancel) return -1;

        var id = CommonLib.Consoles.Tui.ClipperWmNative.AddWindowEx(_c, title, title, rect.X, rect.Y, rect.W, rect.H,
            (int)PanelBorder.Double, (int)FrameStyle.Double, 1,
            CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_current_desktop(_c));
        if (id < 0) return -1;

        if (Get(id) is { } w)
        {
            w.Closable = true;
            w.Draggable = true;
        }
        OnWindowOpened(Args(id));
        return id;
    }

    /// <summary>Binding alla finestra C (null se l'id non esiste). Ogni chiamata crea il proxy:
    /// non c'è nessuna lista lato C#.</summary>
    public ManagedWindow? Get(int id)
    {
        var ptr = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_get(_c, id);
        return ptr == IntPtr.Zero ? null : new ManagedWindow(ptr);
    }

    public int? Focused
    {
        get
        {
            var id = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_focused(_c);
            return id >= 0 ? id : null;
        }
    }

    /// <summary>Finestre del desktop attivo ordinate per z (dalla più bassa alla più alta).</summary>
    public List<ManagedWindow> ZOrdered
    {
        get
        {
            var list = new List<ManagedWindow>();
            var desktop = CurrentDesktop;
            var total = TotalWindowCount;
            for (var i = 0; i < total; i++)
            {
                var id = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_window_id_at(_c, i);
                var w = Get(id);
                if (w is not null && w.Desktop == desktop) list.Add(w);
            }
            return [.. list.OrderBy(w => w.Z)];
        }
    }

    /// <summary>Finestra visibile più in alto nel desktop corrente in un punto, o null.</summary>
    public int? TopmostAt(int x, int y)
    {
        var id = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_topmost_at(_c, x, y);
        return id >= 0 ? id : null;
    }

    public void Raise(int id)
    {
        if (Get(id) is null) return;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_raise(_c, id);
        /* FOCUS a ogni raise (parità runtime C: `WINDOW … ACTIVATE`/click innalzano sempre
         * "FOCUS" per la finestra, non solo al cambio di focus). */
        OnWindowFocused(Args(id));
    }

    public void RemoveWindow(int id) => Close(id);

    /// <summary>Rimuove il focus dalla finestra (WINDOW DEACTIVATE).</summary>
    public void Deactivate(int id)
    {
        if (Focused != id) return;
        if (Get(id) is not { } w) return;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_deactivate(_c, id);
        OnWindowFocused(Args(w.Id));
    }

    /// <summary>Cerca l'ID della finestra per titolo O nome (case-insensitive).</summary>
    public int? FindByTitle(string title)
    {
        if (string.IsNullOrEmpty(title)) return null;
        var id = CommonLib.Consoles.Tui.ClipperWmNative.FindByTitle(_c, title);
        return id >= 0 ? id : null;
    }

    /// <summary>Cerca l'ID della finestra per NOME BASIC (`WINDOW DEFINE nome ...`),
    /// distinto dal titolo. Serve al re-DEFINE: la finestra si aggiorna, non si duplica.</summary>
    public int? FindByName(string name)
    {
        if (string.IsNullOrEmpty(name)) return null;
        var id = CommonLib.Consoles.Tui.ClipperWmNative.FindByName(_c, name);
        return id >= 0 ? id : null;
    }

    /// <summary>Imposta il titolo della finestra focalizzata (WINDOW SET TITLE).</summary>
    public int? SetFocusedTitle(string title)
    {
        if (Focused is not int fid || Get(fid) is null) return null;
        var p = Marshal.StringToHGlobalAnsi(title ?? "");
        try { CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_set_title(_c, fid, p); }
        finally { Marshal.FreeHGlobal(p); }
        return fid;
    }

    /// <summary>Id della finestra attiva (viewport di output corrente), o null se lo schermo base.</summary>
    public int? ActiveWindowId => Focused;

    /// <summary>Seleziona la finestra attiva (viewport corrente): id o nome. null → schermo base.</summary>
    public int? Select(int? id)
    {
        if (id is int nid)
        {
            if (Get(nid) is null) return null;
            var wasFocused = Focused;
            CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_select(_c, nid);
            if (wasFocused != nid) OnWindowFocused(Args(nid));
            return nid;
        }
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_clear_focus(_c);
        return null;
    }

    public int? Select(string? title)
    {
        if (string.IsNullOrEmpty(title)) return Select((int?)null);
        return Select(FindByTitle(title));
    }

    // ── Move / Resize ──────────────────────────────────────────────

    public void MoveBy(int id, int dx, int dy)
    {
        if (Get(id) is not { } w) return;
        var old = w.Rect;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_move_by(_c, id, dx, dy);
        if (w.State != WindowState.Floating) w.State = WindowState.Floating;
        if (w.Rect.X != old.X || w.Rect.Y != old.Y)
            OnWindowMoved(Args(id));
    }

    public void MoveTo(int id, int x, int y)
    {
        if (Get(id) is not { } w) return;
        var old = w.Rect;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_move_to(_c, id, x, y);
        if (w.State != WindowState.Floating) w.State = WindowState.Floating;
        if (w.Rect.X != old.X || w.Rect.Y != old.Y)
            OnWindowMoved(Args(id));
    }

    public void ResizeTo(int id, int wNew, int hNew)
    {
        if (Get(id) is not { } win) return;
        var old = win.Rect;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_resize_by(_c, id, wNew - old.W, hNew - old.H);
        win.State = WindowState.Floating;
        if (win.Rect.W != old.W || win.Rect.H != old.H)
            OnWindowResized(Args(id));
    }

    // ── Snap / Tile / Maximize / Minimize ─────────────────────────

    public void Snap(int id, SnapZone zone)
    {
        if (Get(id) is not { } w) return;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_snap_zone(_c, id,
            zone == SnapZone.Left ? 0 : zone == SnapZone.Right ? 1 : -1);
        w.State = zone switch
        {
            SnapZone.Left => WindowState.SnappedLeft,
            SnapZone.Right => WindowState.SnappedRight,
            _ => WindowState.Floating,
        };
        OnWindowStateChanged(Args(id));
    }

    public void SendToCell(int id, TileGrid grid, int row, int col, int gap)
    {
        if (Get(id) is not { } w) return;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_send_to_cell(_c, id, grid.Rows, grid.Cols, row, col, gap);
        w.State = WindowState.Tiled;
        OnWindowStateChanged(Args(id));
    }

    public void TileAll(TileGrid grid, int gap)
    {
        var visible = ZOrdered.Where(w => !w.Minimized).ToList();
        if (visible.Count == 0) return;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_tile_all(_c, grid.Rows, grid.Cols, gap);
        foreach (var w in visible)
        {
            w.State = WindowState.Tiled;
            OnWindowStateChanged(Args(w.Id));
        }
    }

    public void MaximizeToggle(int id)
    {
        if (Get(id) is not { } w) return;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_maximize_toggle(_c, id);
        OnWindowStateChanged(Args(w.Id));
    }

    public void Minimize(int id)
    {
        if (Get(id) is not { } w) return;
        var wasFocused = Focused;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_minimize(_c, id);
        OnWindowStateChanged(Args(id));
        OnWindowMinimized(Args(id));
        if (wasFocused == id && Focused is int nid)
            OnWindowFocused(Args(nid));
    }

    public void Unminimize(int id)
    {
        if (Get(id) is not { } w) return;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_unminimize(_c, id);
        OnWindowRestored(Args(id));
        OnWindowStateChanged(Args(id));
        Raise(id);
    }

    public void Restore(int id)
    {
        if (Get(id) is not { } w) return;
        if (!w.Minimized) return;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_restore(_c, id);
        OnWindowStateChanged(Args(id));
        OnWindowRestored(Args(id));
    }

    public void Close(int id)
    {
        if (Get(id) is not { } w) return;
        var ev = Args(id);
        OnWindowClosing(ev);
        if (ev.Cancel) return;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_remove(_c, id);
        OnWindowClosed(Args(id));
        /* Nessun focus-transfer alla chiusura (semantica C: focus = -1). */
    }

    public bool IsMinimized(int id) => Get(id)?.Minimized ?? false;

    // ── Drag / Resize ──────────────────────────────────────────────

    public bool IsDragging => CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_is_dragging(_c) != 0;

    public void StartDrag(int id, int x, int y)
    {
        if (Get(id) is { Draggable: true, State: WindowState.Floating })
            CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_start_drag(_c, id, x, y);
    }

    public bool UpdateDrag(int x, int y)
    {
        if (!IsDragging) return false;
        var dragging = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_drag_id(_c);
        if (dragging < 0) return false;
        var old = Get(dragging)?.Rect ?? default;
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_update_drag(_c, x, y);
        var now = Get(dragging)?.Rect ?? default;
        if (now.X != old.X || now.Y != old.Y) OnWindowMoved(Args(dragging));
        return true;
    }

    public int? EndDrag()
    {
        var id = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_end_drag(_c);
        return id >= 0 ? id : null;
    }

    /// <summary>Trova la finestra sotto la titlebar in un punto (C).</summary>
    public int? WindowAtTitleBar(int x, int y)
    {
        var id = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_window_at_titlebar(_c, x, y);
        return id >= 0 ? id : null;
    }

    public bool StartResize(int id, int x, int y, string edge)
    {
        if (Get(id) is not { State: WindowState.Floating }) return false;
        return CommonLib.Consoles.Tui.ClipperWmNative.StartResize(_c, id, x, y, edge ?? "") != 0;
    }

    public bool UpdateResize(int x, int y)
    {
        if (CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_is_resizing(_c) == 0) return false;
        var id = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_resize_id(_c);
        if (id < 0) return false;
        var old = Get(id)?.Rect ?? default;
        if (CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_update_resize(_c, x, y) == 0) return false;
        var w = Get(id);
        if (w is not null) w.State = WindowState.Floating;
        var now = w?.Rect ?? default;
        if (now.X != old.X || now.Y != old.Y || now.W != old.W || now.H != old.H)
            OnWindowResized(Args(id));
        return true;
    }

    public void EndResize()
    {
        var id = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_resize_id(_c);
        CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_end_resize(_c);
        if (id >= 0) Raise(id);
    }

    /// <summary>Applica un'azione di controllo titlebar (min/max/close).</summary>
    public void ControlAction(int id, WinControl ctrl)
    {
        switch (ctrl)
        {
            case WinControl.Minimize: Minimize(id); break;
            case WinControl.Maximize: MaximizeToggle(id); break;
            case WinControl.Close: Close(id); break;
        }
    }

    // ── Input event-driven ─────────────────────────────────────────

    public Func<(string Title, ScreenRect Rect)>? NewWindowFactory { get; set; }

    /// <summary>Servizio clipboard per Ctrl+C/V/X sul contenuto delle finestre.</summary>
    public IClipboardService? ClipboardService { get; set; }

    /// <summary>Sposta il focus alla finestra successiva/precedente in ordine z (C).</summary>
    public int? FocusNext(bool forward)
    {
        var id = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_focus_next(_c, forward ? 1 : 0);
        if (id < 0) return null;
        OnWindowFocused(Args(id));
        return id;
    }

    /// <summary>Gestisce un UiEvent per la gestione finestre. True se consumato.</summary>
    public bool HandleEvent(UiEvent evt)
    {
        switch (evt)
        {
            case UiKey(var key, var mods):
                if ((mods & KeyModifiers.Control) != 0 && HandleClipboardKey(key)) return true;
                if (HandleEditKey(key, mods)) return true;
                switch (key)
                {
                    case KeyConstants.K_TAB: return FocusNext(true) != null;
                    case KeyConstants.K_BTAB: return FocusNext(false) != null;
                    case KeyConstants.K_F6: return FocusNext(true) != null;
                    case KeyConstants.K_PGUP:
                        if (Focused is int puId && Get(puId) is { } puw) { puw.ScrollBy(-Math.Max(1, puw.ContentRect.H)); return true; }
                        return false;
                    case KeyConstants.K_PGDN:
                        if (Focused is int pdId && Get(pdId) is { } pdw) { pdw.ScrollBy(Math.Max(1, pdw.ContentRect.H)); return true; }
                        return false;
                    case 'n' or 'N':
                        if (NewWindowFactory == null) return false;
                        var (title, rect) = NewWindowFactory();
                        AddWindow(title, rect);
                        return true;
                    case KeyConstants.K_DEL:
                        if (Focused is int delId) { Close(delId); return true; }
                        return false;
                    case 'm' or 'M':
                        if (Focused is int mid) { MaximizeToggle(mid); return true; }
                        return false;
                }
                return false;

            case UiMouse(var ma):
                return HandleMouse(ma);

            default:
                return false;
        }
    }

    /// <summary>Processa un tasto sull'ActiveWindow (editing/clipboard).</summary>
    public bool ProcessKeyOnActive(int key, KeyModifiers mods)
    {
        if ((mods & KeyModifiers.Control) != 0 && HandleClipboardKey(key)) return true;
        return HandleEditKey(key, mods);
    }

    private bool HandleClipboardKey(int key)
    {
        if (Focused is not int cid || Get(cid) is not { } cw) return false;
        var upper = (char)(key >= 'a' && key <= 'z' ? key - 32 : key);
        switch (upper)
        {
            case 'C':
            {
                var text = string.Join(Environment.NewLine, cw.Lines);
                try { ClipboardService?.SetText(text); } catch { }
                return true;
            }
            case 'V':
                if (!cw.Editable) return false;
                try
                {
                    var pasted = ClipboardService?.GetText() ?? "";
                    foreach (var line in pasted.Split('\n'))
                        cw.AppendLine(line.TrimEnd('\r'));
                }
                catch { }
                return true;
            case 'X':
                if (!cw.Editable) return false;
                try { ClipboardService?.SetText(string.Join(Environment.NewLine, cw.Lines)); } catch { }
                cw.Lines.Clear();
                cw.ScrollOffset = 0;
                return true;
        }
        return false;
    }

    /// <summary>Editing da tastiera sulla finestra focalizzata se Editable.</summary>
    private bool HandleEditKey(int key, KeyModifiers mods)
    {
        if (Focused is not int eid || Get(eid) is not { } ew) return false;
        if (!ew.Editable) return false;
        var cr = ew.ContentRect;
        switch (key)
        {
            case KeyConstants.K_UP:
                if (ew.CursorLine > 0) ew.CursorLine--;
                ew.CursorCol = Math.Min(ew.CursorCol, ew.Lines.Count > 0 && ew.CursorLine < ew.Lines.Count ? ew.Lines[ew.CursorLine].Length : 0);
                if (ew.CursorLine < ew.ScrollOffset) ew.ScrollOffset = ew.CursorLine;
                return true;
            case KeyConstants.K_DOWN:
                if (ew.CursorLine < ew.Lines.Count - 1) ew.CursorLine++;
                ew.CursorCol = Math.Min(ew.CursorCol, ew.Lines.Count > 0 && ew.CursorLine < ew.Lines.Count ? ew.Lines[ew.CursorLine].Length : 0);
                if (ew.CursorLine >= ew.ScrollOffset + cr.H) ew.ScrollOffset = ew.CursorLine - cr.H + 1;
                return true;
            case KeyConstants.K_LEFT:
                if (ew.CursorCol > 0) ew.CursorCol--;
                return true;
            case KeyConstants.K_RIGHT:
                if (ew.Lines.Count > 0 && ew.CursorLine < ew.Lines.Count && ew.CursorCol < ew.Lines[ew.CursorLine].Length) ew.CursorCol++;
                return true;
            case KeyConstants.K_ENTER:
                if (ew.Lines.Count == 0) ew.Lines.Add("");
                var rest = ew.Lines[ew.CursorLine][ew.CursorCol..];
                ew.Lines[ew.CursorLine] = ew.Lines[ew.CursorLine][..ew.CursorCol];
                ew.Lines.Insert(ew.CursorLine + 1, rest);
                ew.CursorLine++;
                ew.CursorCol = 0;
                if (ew.CursorLine >= ew.ScrollOffset + cr.H) ew.ScrollOffset = ew.CursorLine - cr.H + 1;
                return true;
            case KeyConstants.K_BS:
                if (ew.Lines.Count == 0) return true;
                if (ew.CursorCol > 0)
                {
                    ew.Lines[ew.CursorLine] = ew.Lines[ew.CursorLine].Remove(ew.CursorCol - 1, 1);
                    ew.CursorCol--;
                }
                else if (ew.CursorLine > 0)
                {
                    var prevLen = ew.Lines[ew.CursorLine - 1].Length;
                    ew.Lines[ew.CursorLine - 1] += ew.Lines[ew.CursorLine];
                    ew.Lines.RemoveAt(ew.CursorLine);
                    ew.CursorLine--;
                    ew.CursorCol = prevLen;
                }
                return true;
            case KeyConstants.K_HOME: ew.CursorCol = 0; return true;
            case KeyConstants.K_END:
                if (ew.Lines.Count > 0 && ew.CursorLine < ew.Lines.Count) ew.CursorCol = ew.Lines[ew.CursorLine].Length;
                return true;
            default:
                if (key is >= 32 and <= 126)
                {
                    if (ew.Lines.Count == 0) ew.Lines.Add("");
                    ew.Lines[ew.CursorLine] = ew.Lines[ew.CursorLine].Insert(ew.CursorCol, ((char)key).ToString());
                    ew.CursorCol++;
                    return true;
                }
                break;
        }
        return false;
    }

    private bool HandleMouse(MouseAction ma)
    {
        var x = ma.X;
        var y = ma.Y;

        switch (ma.Kind)
        {
            case MouseActionKind.Click:
            case MouseActionKind.DoubleClick:
            {
                if (TaskbarChipAt(x, y) is int chipId) { Restore(chipId); return true; }
                var topId = TopmostAt(x, y);
                if (topId is not int id) return false;
                Raise(id);
                if (Get(id) is not { } w) return false;

                var ctrl = w.ControlAt(x, y);
                if (ctrl != null)
                {
                    ControlAction(id, ctrl.Value);
                    return true;
                }

                if (y == w.Rect.Y && w.State == WindowState.Floating && w.Draggable)
                {
                    var e = w.ResizeEdgeAt(x, y);
                    if (e is "ne" or "nw")
                        return StartResize(id, x, y, e);
                    StartDrag(id, x, y);
                    return true;
                }

                var edge = w.ResizeEdgeAt(x, y);
                if (edge != null && w.State == WindowState.Floating)
                    return StartResize(id, x, y, edge);
                return true;
            }

            case MouseActionKind.Drag:
                if (IsDragging) return UpdateDrag(x, y);
                if (CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_is_resizing(_c) != 0) return UpdateResize(x, y);
                return false;

            case MouseActionKind.Release:
                var ended = false;
                if (IsDragging) { EndDrag(); ended = true; }
                if (CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_is_resizing(_c) != 0) { EndResize(); ended = true; }
                return ended;

            case MouseActionKind.ScrollUp:
            case MouseActionKind.ScrollDown:
            {
                var id = TopmostAt(x, y);
                if (id is int scId && Get(scId) is { } sw2 && sw2.Lines.Count > 0)
                {
                    sw2.ScrollBy(ma.Kind == MouseActionKind.ScrollUp ? -3 : 3);
                    return true;
                }
                return false;
            }
        }
        return false;
    }

    // ── Rendering ──────────────────────────────────────────────────

    /// <summary>Id della finestra il cui chip taskbar si trova in (x,y), o null (C).</summary>
    public int? TaskbarChipAt(int x, int y)
    {
        var id = CommonLib.Consoles.Tui.ClipperWmNative.gmb_window_manager_taskbar_chip_at(_c, x, y);
        return id >= 0 ? id : null;
    }

    // (contenuto finestre: disegnato dal runtime C in gmb_window_manager_render)
    /// <summary>Composita l'intero WindowManager in un buffer: desktop, cornici, titoli,
    /// taskbar, statusbar E contenuto delle finestre (Lines + scrollbar + caret).
    /// Tutto il disegno è nel runtime C (gmb_window_manager_render_named).</summary>
    public void RenderWm(ScreenBuffer buf, Theme theme, string header, string status)
    {
        ControlStyle.SetTheme(theme);
        if (!string.IsNullOrEmpty(status)) SetStatusBar(status);
        CommonLib.Consoles.Tui.ClipperWmNative.RenderNamed(_c, buf.Handle, theme.Name, string.IsNullOrEmpty(header) ? null : header);
    }
}
