// FILE: tests/GMBASIC.IlBackend.Tests/TuiWindowManagerCBackedTests.cs
// Verifica ManagedWindow/WindowManager sul modello C (snapshot/restore content inclusi).
using CommonLib.Consoles.Tui;
using Xunit;

namespace Basic.IlBackend.Tests;

public class TuiWindowManagerCBackedTests
{
    [Fact]
    public void ManagedWindow_Content_Snapshot_Restore_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("Test", new ScreenRect(2, 2, 20, 10));
        Assert.True(id > 0);
        var w = wm.Get(id)!;
        Assert.NotNull(w);

        w.SetLines(["one", "two"]);
        w.AppendLine("three");
        Assert.Equal(3, w.Lines.Count);
        Assert.Equal("three", w.Lines[2]);
        Assert.Equal("two", w.Lines[1]);

        w.ScrollOffset = 0;
        w.Editable = true;
        w.CursorLine = 1;
        w.CursorCol = 2;
        Assert.Equal("ONE", w.SayAt(0, 0, "ONE"));
        Assert.Equal("ONE", w.Lines[0]);
        Assert.True(w.Lines.Contains("two"));
        Assert.False(w.Lines.Contains("nope"));
        Assert.Equal(2, w.Lines.IndexOf("three"));
        Assert.Equal(-1, w.Lines.IndexOf("nope"));

        var snap = w.Snapshot();
        w.SetLines(["changed"]);
        w.Editable = false;
        w.CursorLine = 0;
        w.CursorCol = 0;
        w.RestoreFrom(snap);
        Assert.Equal(["ONE", "two", "three"], w.Lines);
        Assert.True(w.Editable);
        Assert.Equal(1, w.CursorLine);
        Assert.Equal(2, w.CursorCol);
        snap.Dispose();

        Assert.Equal(new ScreenRect(3, 3, 18, 8), w.ContentRect);
        Assert.Equal(new ScreenRect(2, 2, 20, 1), w.TitlebarRect);
        Assert.Equal(WinControl.Close, w.ControlAt(4, 2));
        Assert.Equal(WinControl.Minimize, w.ControlAt(14, 2));
        Assert.Equal(WinControl.Maximize, w.ControlAt(17, 2));
        Assert.Null(w.ControlAt(0, 0));
        Assert.Equal(20, w.Rect.W);
        Assert.Equal((2, 12, 15), w.ControlColumns);
        Assert.True(w.Closable);
        Assert.True(w.Draggable);
        Assert.Equal("s", w.ResizeEdgeAt(5, 11));
        Assert.Equal("ne", w.ResizeEdgeAt(21, 2));
        Assert.Equal("nw", w.ResizeEdgeAt(2, 2));
        Assert.Equal("se", w.ResizeEdgeAt(21, 11));
        Assert.Equal("sw", w.ResizeEdgeAt(2, 11));
        Assert.Equal("e", w.ResizeEdgeAt(21, 5));
        Assert.Equal("w", w.ResizeEdgeAt(2, 5));
        Assert.Null(w.ResizeEdgeAt(5, 5));
        Assert.Null(w.ResizeEdgeAt(5, 2));
        Assert.Null(wm.FindByTitle(""));
        Assert.Null(wm.FindByName(""));
        Assert.Null(wm.Select(""));
        Assert.Null(wm.Select((string?)null));
    }

    [Fact]
    public void WindowManager_NextId_ZOrdered_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id1 = wm.AddWindow("First", new ScreenRect(1, 1, 20, 8));
        var id2 = wm.AddWindow("Second", new ScreenRect(5, 5, 20, 8));
        var id3 = -1;
        Assert.True(id1 > 0 && id2 > 0 && id2 > id1);
        try
        {
            Assert.Equal([id1, id2], wm.ZOrdered.Select(x => x.Id).ToArray());
            wm.Raise(id1);
            Assert.Equal([id2, id1], wm.ZOrdered.Select(x => x.Id).ToArray());

            wm.SwitchDesktop(2);
            Assert.Null(wm.Select(id1));
            Assert.Null(wm.Select(99999));
            wm.MoveWindowToDesktop(9999, 2);
            id3 = wm.AddWindow("OtherDesk", new ScreenRect(2, 2, 15, 6));
            Assert.True(id3 > id2);
            Assert.Equal([id3], wm.ZOrdered.Select(x => x.Id).ToArray());

            wm.SwitchDesktop(1);
            Assert.Equal([id2, id1], wm.ZOrdered.Select(x => x.Id).ToArray());
        }
        finally
        {
            wm.Close(id1);
            wm.Close(id2);
            if (id3 > 0) wm.Close(id3);
        }
    }

    [Fact]
    public void WindowManager_Title_Helpers_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("TitleHelper", new ScreenRect(2, 2, 20, 8));
        Assert.True(id > 0);
        try
        {
            Assert.Equal(id, wm.Select("TitleHelper"));
            Assert.Null(wm.Select("inesistente"));
            Assert.Null(wm.Focused);

            wm.MoveWindowToDesktop("TitleHelper", 2);
            Assert.Equal(0, wm.WindowCount);
            wm.SwitchDesktop(2);
            Assert.Equal(1, wm.WindowCount);
            Assert.Contains(wm.ZOrdered, w => w.Id == id);
            wm.MoveWindowToDesktop("inesistente", 1);
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void WindowManager_EditKey_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("EditTest", new ScreenRect(2, 2, 30, 10));
        Assert.True(id > 0);
        try
        {
            var w = wm.Get(id)!;
            w.Editable = true;
            w.SetLines([]);
            Assert.Equal(id, wm.Select(id));
            Assert.True(wm.ProcessKeyOnActive('H', KeyModifiers.None));
            Assert.True(wm.ProcessKeyOnActive('i', KeyModifiers.None));
            Assert.True(wm.ProcessKeyOnActive(KeyConstants.K_ENTER, KeyModifiers.None));
            Assert.True(wm.ProcessKeyOnActive('!', KeyModifiers.None));
            Assert.Equal(["Hi", "!"], w.Lines);
            Assert.Equal(1, w.CursorLine);
            Assert.Equal(1, w.CursorCol);
            Assert.True(wm.ProcessKeyOnActive(KeyConstants.K_HOME, KeyModifiers.None));
            Assert.Equal(0, w.CursorCol);
            Assert.True(wm.ProcessKeyOnActive(KeyConstants.K_BS, KeyModifiers.None));
            Assert.Equal(["Hi!"], w.Lines);
            Assert.Equal(0, w.CursorLine);
            Assert.Equal(2, w.CursorCol);
            Assert.True(wm.ProcessKeyOnActive(KeyConstants.K_BS, KeyModifiers.None));
            Assert.Equal(["H!"], w.Lines);
            Assert.Equal(1, w.CursorCol);
            Assert.True(wm.ProcessKeyOnActive(KeyConstants.K_LEFT, KeyModifiers.None));
            Assert.Equal(0, w.CursorCol);
            Assert.True(wm.ProcessKeyOnActive(KeyConstants.K_END, KeyModifiers.None));
            Assert.Equal(2, w.CursorCol);
            Assert.True(wm.ProcessKeyOnActive('X', KeyModifiers.None));
            Assert.Equal(["H!X"], w.Lines);
            Assert.Equal(3, w.CursorCol);
            w.Editable = false;
            Assert.False(wm.ProcessKeyOnActive('Y', KeyModifiers.None));
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void WindowManager_Clipboard_Key_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("ClipTest", new ScreenRect(2, 2, 30, 10));
        Assert.True(id > 0);
        try
        {
            var clip = new FakeClipboard();
            wm.ClipboardService = clip;
            var w = wm.Get(id)!;
            w.Editable = true;
            w.SetLines(["uno", "due"]);
            Assert.Equal(id, wm.Select(id));

            Assert.True(wm.HandleEvent(new UiKey('C', KeyModifiers.Control)));
            Assert.Equal("uno" + Environment.NewLine + "due", clip.Text);

            clip.Text = "uno\r\ndue\n";
            Assert.True(wm.HandleEvent(new UiKey('V', KeyModifiers.Control)));
            Assert.Equal(["uno", "due", "uno", "due", ""], w.Lines);

            Assert.True(wm.HandleEvent(new UiKey('X', KeyModifiers.Control)));
            Assert.Equal("uno" + Environment.NewLine + "due" + Environment.NewLine +
                         "uno" + Environment.NewLine + "due" + Environment.NewLine + "", clip.Text);
            Assert.Empty(w.Lines);
            Assert.Equal(0, w.ScrollOffset);
            Assert.Equal(0, w.CursorLine);
            Assert.Equal(0, w.CursorCol);

            // C decide: copia sempre possibile; incolla/taglia solo su finestra modificabile.
            w.Editable = false;
            w.SetLines(["abc"]);
            Assert.True(wm.HandleEvent(new UiKey('C', KeyModifiers.Control)));
            Assert.Equal("abc", clip.Text);
            Assert.False(wm.HandleEvent(new UiKey('V', KeyModifiers.Control)));
            Assert.False(wm.HandleEvent(new UiKey('X', KeyModifiers.Control)));
            Assert.Equal(["abc"], w.Lines);
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void WindowManager_SetFocusedTitle_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("TitleTest", new ScreenRect(2, 2, 30, 10));
        Assert.True(id > 0);
        try
        {
            wm.Deactivate(id);
            Assert.Null(wm.SetFocusedTitle("senza focus"));
            Assert.Equal(id, wm.Select(id));
            Assert.Equal(id, wm.SetFocusedTitle("Caffè"));
            Assert.Equal("Caffè", wm.Get(id)!.Title);
            wm.Deactivate(id);
            Assert.Null(wm.SetFocusedTitle("ignorato"));
            Assert.Equal("Caffè", wm.Get(id)!.Title);
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void RenderWm_Status_Policy_Sul_C()
    {
        using var buf = new ScreenBuffer(20, 8);
        var wm = new WindowManager(new ScreenRect(0, 0, 20, 8));
        var id = wm.AddWindow("R", new ScreenRect(1, 1, 10, 4));
        Assert.True(id > 0);
        try
        {
            wm.SetStatusBar("");
            Assert.False(wm.HasStatusText);
            wm.RenderWm(buf, Theme.TurboVision(), "", "nuovo");
            Assert.True(wm.HasStatusText);
            wm.RenderWm(buf, Theme.TurboVision(), "", "");
            Assert.True(wm.HasStatusText);
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void PageScroll_PgUp_PgDn_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("PgScroll", new ScreenRect(1, 1, 20, 8));
        Assert.True(id > 0);
        try
        {
            var w = wm.Get(id)!;
            w.SetLines(Enumerable.Range(0, 20).Select(i => "line" + i));
            w.Editable = true;
            w.CursorLine = 0;
            w.CursorCol = 0;
            w.ScrollOffset = 0;
            Assert.Equal(id, wm.Select(id));
            var pageH = w.ContentRect.H;
            Assert.True(pageH >= 1);
            Assert.True(wm.HandleEvent(new UiKey(KeyConstants.K_PGDN, KeyModifiers.None)));
            Assert.Equal(pageH, w.ScrollOffset);
            Assert.True(wm.HandleEvent(new UiKey(KeyConstants.K_PGUP, KeyModifiers.None)));
            Assert.Equal(0, w.ScrollOffset);
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void StartResize_Checked_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("Res", new ScreenRect(1, 1, 20, 8));
        Assert.True(id > 0);
        try
        {
            Assert.False(wm.StartResize(id, 1, 1, "z"));
            Assert.True(wm.StartResize(id, 1, 1, "e"));
            wm.EndResize();
            wm.Minimize(id);
            Assert.False(wm.StartResize(id, 1, 1, "e"));
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void ManagedWindow_State_Mapping_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("StateMap", new ScreenRect(2, 2, 20, 8));
        Assert.True(id > 0);
        try
        {
            var w = wm.Get(id)!;
            Assert.Equal(WindowState.Floating, w.State);
            foreach (var st in new[] { WindowState.SnappedLeft, WindowState.SnappedRight,
                WindowState.Maximized, WindowState.Tiled, WindowState.Floating })
            {
                w.State = st;
                Assert.Equal(st, w.State);
                Assert.Equal(st, wm.Get(id)!.State);
            }
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void Move_Resize_And_StartDrag_Checked_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("MoveRes", new ScreenRect(5, 5, 20, 8));
        Assert.True(id > 0);
        try
        {
            var w = wm.Get(id)!;
            w.State = WindowState.SnappedLeft;
            wm.MoveBy(id, 3, 2);
            Assert.Equal(new ScreenRect(8, 7, 20, 8), wm.Get(id)!.Rect);
            Assert.Equal(WindowState.Floating, wm.Get(id)!.State);

            w.State = WindowState.Maximized;
            wm.MoveTo(id, 10, 12);
            Assert.Equal(new ScreenRect(10, 12, 20, 8), wm.Get(id)!.Rect);
            Assert.Equal(WindowState.Floating, wm.Get(id)!.State);

            w.State = WindowState.SnappedRight;
            wm.ResizeTo(id, 30, 10);
            Assert.Equal(new ScreenRect(10, 12, 30, 10), wm.Get(id)!.Rect);
            Assert.Equal(WindowState.Floating, wm.Get(id)!.State);

            w.State = WindowState.SnappedLeft;
            wm.StartDrag(id, 12, 13);
            Assert.False(wm.IsDragging);
            w.State = WindowState.Floating;
            w.Draggable = false;
            wm.StartDrag(id, 12, 13);
            Assert.False(wm.IsDragging);
            w.Draggable = true;
            wm.StartDrag(id, 12, 13);
            Assert.True(wm.IsDragging);
            wm.EndDrag();
            Assert.False(wm.IsDragging);
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void Drag_And_Resize_Update_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("DragRes", new ScreenRect(5, 5, 20, 10));
        Assert.True(id > 0);
        try
        {
            var w = wm.Get(id)!;
            Assert.False(wm.UpdateDrag(1, 1));
            Assert.False(wm.UpdateResize(1, 1));

            wm.StartDrag(id, 5, 5);
            Assert.True(wm.IsDragging);
            Assert.True(wm.UpdateDrag(8, 7));
            Assert.Equal(new ScreenRect(8, 7, 20, 10), wm.Get(id)!.Rect);
            wm.EndDrag();
            Assert.False(wm.UpdateDrag(9, 9));

            Assert.True(wm.StartResize(id, 20, 10, "e"));
            w.State = WindowState.SnappedLeft;
            Assert.True(wm.UpdateResize(25, 10));
            Assert.Equal(25, wm.Get(id)!.Rect.W);
            Assert.Equal(WindowState.Floating, wm.Get(id)!.State);
            wm.EndResize();
            Assert.False(wm.UpdateResize(30, 10));
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void Restore_If_Minimized_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("Rest", new ScreenRect(1, 1, 20, 8));
        Assert.True(id > 0);
        try
        {
            wm.Restore(id);
            Assert.False(wm.IsMinimized(id));
            wm.Minimize(id);
            Assert.True(wm.IsMinimized(id));
            wm.Restore(id);
            Assert.False(wm.IsMinimized(id));
            wm.Restore(id);
            Assert.False(wm.IsMinimized(id));
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void Desktop_Clamp_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("DeskTui", new ScreenRect(1, 1, 20, 8));
        Assert.True(id > 0);
        try
        {
            wm.SwitchDesktop(2);
            Assert.Equal(2, wm.CurrentDesktop);
            wm.SwitchDesktop(0);
            Assert.Equal(1, wm.CurrentDesktop);

            wm.MoveWindowToDesktop(id, 2);
            Assert.Equal(2, wm.Get(id)!.Desktop);
            wm.MoveWindowToDesktop(id, 0);
            Assert.Equal(1, wm.Get(id)!.Desktop);
            wm.MoveWindowToDesktop(id, -5);
            Assert.Equal(1, wm.Get(id)!.Desktop);
        }
        finally
        {
            wm.SwitchDesktop(1);
            wm.Close(id);
        }
    }

    [Fact]
    public void Mouse_Routing_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id = wm.AddWindow("Mouse", new ScreenRect(5, 5, 20, 10));
        Assert.True(id > 0);
        var focused = new List<int>();
        var moved = new List<int>();
        var cancelClose = true;
        wm.WindowFocused += (_, e) => focused.Add(e.Id);
        wm.WindowMoved += (_, e) => moved.Add(e.Id);
        wm.WindowClosing += (_, e) => e.Cancel = cancelClose;
        try
        {
            Assert.False(wm.HandleEvent(new UiMouse(MouseAction.Click(0, 0))));

            // Click sulla titlebar (lontano dai controlli): raise + start drag.
            Assert.True(wm.HandleEvent(new UiMouse(MouseAction.Click(10, 5))));
            Assert.Equal([id], focused);
            Assert.True(wm.IsDragging);
            Assert.True(wm.HandleEvent(new UiMouse(MouseAction.Drag(12, 7))));
            Assert.Equal(new ScreenRect(7, 7, 20, 10), wm.Get(id)!.Rect);
            Assert.Equal([id], moved);
            Assert.True(wm.HandleEvent(new UiMouse(MouseAction.Release(12, 7))));
            Assert.False(wm.IsDragging);
            Assert.False(wm.HandleEvent(new UiMouse(MouseAction.Drag(13, 8))));

            // Rotella sulle righe del contenuto.
            var w = wm.Get(id)!;
            w.SetLines(Enumerable.Range(0, 30).Select(i => "L" + i));
            w.ScrollOffset = 0;
            Assert.True(wm.HandleEvent(new UiMouse(MouseAction.ScrollDown(w.Rect.X + 5, w.Rect.Y + 5))));
            Assert.True(w.ScrollOffset > 0);

            // Click sul pulsante chiudi: Closing annulla la chiusura.
            Assert.True(wm.HandleEvent(new UiMouse(MouseAction.Click(w.Rect.X + 2, w.Rect.Y))));
            Assert.NotNull(wm.Get(id));

            // Resize dal bordo inferiore: click avvia, drag ridimensiona, release chiude.
            w.ScrollOffset = 0;
            var beforeH = w.Rect.H;
            var bx = w.Rect.X + 10;
            var by = w.Rect.Y + w.Rect.H - 1;
            Assert.True(wm.HandleEvent(new UiMouse(MouseAction.Click(bx, by))));
            Assert.True(wm.HandleEvent(new UiMouse(MouseAction.Drag(bx, by + 2))));
            Assert.Equal(beforeH + 2, wm.Get(id)!.Rect.H);
            var focusBefore = focused.Count;
            Assert.True(wm.HandleEvent(new UiMouse(MouseAction.Release(bx, by + 2))));
            Assert.Equal(focusBefore + 1, focused.Count);

            // Minimizzata: click sul chip taskbar la ripristina.
            wm.Minimize(id);
            Assert.True(wm.IsMinimized(id));
            var chipX = -1;
            for (var cx = 0; cx < 80; cx++)
                if (wm.TaskbarChipAt(cx, 23) == id) { chipX = cx; break; }
            Assert.True(chipX >= 0);
            Assert.True(wm.HandleEvent(new UiMouse(MouseAction.Click(chipX, 23))));
            Assert.False(wm.IsMinimized(id));

            cancelClose = false;
        }
        finally
        {
            cancelClose = false;
            wm.Close(id);
        }
    }

    [Fact]
    public void Layout_Snap_Tile_Stati_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id1 = wm.AddWindow("A", new ScreenRect(2, 2, 20, 10));
        var id2 = wm.AddWindow("B", new ScreenRect(5, 5, 20, 10));
        Assert.True(id1 > 0 && id2 > 0);
        var changes = new List<int>();
        wm.WindowStateChanged += (_, e) => changes.Add(e.Id);
        try
        {
            wm.Snap(id1, SnapZone.Left);
            Assert.Equal(WindowState.SnappedLeft, wm.Get(id1)!.State);
            Assert.Equal(new ScreenRect(0, 0, 40, 24), wm.Get(id1)!.Rect);
            wm.Snap(id1, SnapZone.Right);
            Assert.Equal(WindowState.SnappedRight, wm.Get(id1)!.State);
            Assert.Equal(new ScreenRect(40, 0, 40, 24), wm.Get(id1)!.Rect);
            Assert.Equal([id1, id1], changes);

            changes.Clear();
            wm.TileAll(new TileGrid(1, 2), 0);
            Assert.Equal(WindowState.Tiled, wm.Get(id1)!.State);
            Assert.Equal(WindowState.Tiled, wm.Get(id2)!.State);
            Assert.Equal([id1, id2], changes);

            changes.Clear();
            wm.SendToCell(id1, new TileGrid(2, 2), 1, 1, 1);
            Assert.Equal(WindowState.Tiled, wm.Get(id1)!.State);
            Assert.Equal(new ScreenRect(40, 12, 39, 11), wm.Get(id1)!.Rect);
            Assert.Equal([id1], changes);

            wm.MaximizeToggle(id2);
            Assert.Equal(WindowState.Maximized, wm.Get(id2)!.State);
            Assert.Equal(new ScreenRect(0, 0, 80, 24), wm.Get(id2)!.Rect);
        }
        finally
        {
            wm.Close(id1);
            wm.Close(id2);
        }
    }

    [Fact]
    public void Key_Routing_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id1 = wm.AddWindow("A", new ScreenRect(2, 2, 20, 10));
        var id2 = wm.AddWindow("B", new ScreenRect(5, 5, 20, 10));
        Assert.True(id1 > 0 && id2 > 0);
        var focused = new List<int>();
        var closed = new List<int>();
        wm.WindowFocused += (_, e) => focused.Add(e.Id);
        wm.WindowClosed += (_, e) => closed.Add(e.Id);
        try
        {
            Assert.Equal(id1, wm.Select(id1));
            focused.Clear();
            Assert.True(wm.HandleEvent(new UiKey(KeyConstants.K_TAB, KeyModifiers.None)));
            Assert.Equal(id2, wm.Focused);
            Assert.Equal([id2], focused);

            Assert.True(wm.HandleEvent(new UiKey(KeyConstants.K_BTAB, KeyModifiers.None)));
            Assert.Equal(id1, wm.Focused);
            Assert.True(wm.HandleEvent(new UiKey(KeyConstants.K_F6, KeyModifiers.None)));
            Assert.Equal(id2, wm.Focused);

            Assert.True(wm.HandleEvent(new UiKey('M', KeyModifiers.None)));
            Assert.Equal(WindowState.Maximized, wm.Get(id2)!.State);

            wm.NewWindowFactory = () => ("Nuova", new ScreenRect(10, 10, 15, 5));
            Assert.True(wm.HandleEvent(new UiKey('n', KeyModifiers.None)));
            var added = wm.FindByTitle("Nuova");
            Assert.NotNull(added);

            Assert.Equal(id2, wm.Select(id2));
            Assert.True(wm.HandleEvent(new UiKey(KeyConstants.K_DEL, KeyModifiers.None)));
            Assert.Null(wm.Get(id2));
            Assert.Contains(id2, closed);
        }
        finally
        {
            wm.Close(id1);
            if (wm.FindByTitle("Nuova") is int nid) wm.Close(nid);
        }
    }

    [Fact]
    public void Focus_Stato_Eventi_Sul_C()
    {
        var wm = new WindowManager(new ScreenRect(0, 0, 80, 24));
        var id1 = wm.AddWindow("A", new ScreenRect(2, 2, 20, 10));
        var id2 = wm.AddWindow("B", new ScreenRect(5, 5, 20, 10));
        Assert.True(id1 > 0 && id2 > 0);
        var focused = new List<int>();
        var stateChanges = new List<int>();
        var minimized = new List<int>();
        var restored = new List<int>();
        wm.WindowFocused += (_, e) => focused.Add(e.Id);
        wm.WindowStateChanged += (_, e) => stateChanges.Add(e.Id);
        wm.WindowMinimized += (_, e) => minimized.Add(e.Id);
        wm.WindowRestored += (_, e) => restored.Add(e.Id);
        try
        {
            Assert.Null(wm.Select(999));
            Assert.Equal(id1, wm.Select(id1));
            Assert.Equal([id1], focused);
            focused.Clear();

            Assert.Equal(id1, wm.Select(id1));
            Assert.Empty(focused);
            Assert.Equal(id2, wm.Select(id2));
            Assert.Equal([id2], focused);
            focused.Clear();

            wm.Raise(id1);
            Assert.Equal([id1], focused);
            focused.Clear();
            wm.Deactivate(id1);
            Assert.Null(wm.Focused);
            Assert.Equal([id1], focused);
            focused.Clear();
            wm.Deactivate(id1);
            Assert.Empty(focused);

            wm.Minimize(id1);
            Assert.True(wm.IsMinimized(id1));
            Assert.Equal([id1], stateChanges);
            Assert.Equal([id1], minimized);
            Assert.Empty(focused);

            stateChanges.Clear();
            wm.Unminimize(id1);
            Assert.False(wm.IsMinimized(id1));
            Assert.Equal([id1], restored);
            Assert.Equal([id1], stateChanges);
            Assert.Equal([id1], focused);

            stateChanges.Clear();
            wm.MaximizeToggle(id1);
            Assert.Equal(WindowState.Maximized, wm.Get(id1)!.State);
            wm.MaximizeToggle(id1);
            Assert.Equal(WindowState.Floating, wm.Get(id1)!.State);
            Assert.Equal([id1, id1], stateChanges);

            stateChanges.Clear();
            focused.Clear();
            minimized.Clear();
            restored.Clear();
            wm.Raise(999);
            wm.Deactivate(999);
            wm.MaximizeToggle(999);
            wm.Minimize(999);
            wm.Unminimize(999);
            Assert.Empty(stateChanges);
            Assert.Empty(focused);
            Assert.Empty(minimized);
            Assert.Empty(restored);
        }
        finally
        {
            wm.Close(id1);
            wm.Close(id2);
        }
    }

    private sealed class FakeClipboard : CommonLib.Clipboard.IClipboardService
    {
        public string? Text { get; set; }
        public string? GetText() => Text;
        public void SetText(string? text) => Text = text;
        public void Clear() => Text = null;
    }
}
