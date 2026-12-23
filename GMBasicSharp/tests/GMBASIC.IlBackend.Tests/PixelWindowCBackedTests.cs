// FILE: tests/GMBASIC.IlBackend.Tests/PixelWindowCBackedTests.cs
// Verifica PixelWindow sul modello C (testo, box, snapshot/restore content inclusi).
using CommonLib.Graphics;
using Xunit;

namespace Basic.IlBackend.Tests;

public class PixelWindowCBackedTests
{
    [Fact]
    public void PixelWindow_Testo_Snapshot_Restore_Sul_C()
    {
        var wm = new GfxWindowManager();
        var id = wm.AddWindow("pxtest", "Titolo", 10, 20, 200, 150);
        Assert.True(id > 0);
        try
        {
            var w = wm.Get(id);
            Assert.NotNull(w);
            w!.Lines = ["alpha", "beta"];
            w.AppendLine("gamma");
            Assert.Equal(["alpha", "beta", "gamma"], w.Lines);
            w.Lines = null!;
            Assert.Empty(w.Lines);
            w.Lines = ["alpha", "beta", "gamma"];

            Assert.Equal((16, 44, 188, 120), w.ClientRect);
            Assert.Equal(24, w.TitleHeight);
            Assert.Equal(6, w.ClientPadding);
            Assert.Equal("close", wm.ControlAt(w, 190, 30));
            Assert.Equal("minimize", wm.ControlAt(w, 150, 30));
            Assert.Equal("maximize", wm.ControlAt(w, 170, 30));
            Assert.Null(wm.ControlAt(w, 0, 0));
            Assert.True(w.Closable);
            Assert.True(w.Draggable);
            Assert.True(w.Resizable);
            Assert.Equal(6, w.BorderRadius);
            Assert.Equal("Xlpha", w.SayAt(0, 0, "X"));

            w.ScrollOffset = 0;
            w.Editable = true;
            w.CursorLine = 1;
            w.CursorCol = 2;
            var snap = w.Snapshot();
            w.Lines = ["changed"];
            w.Editable = false;
            w.CursorLine = 0;
            w.CursorCol = 0;
            w.RestoreFrom(snap);
            Assert.Equal(["Xlpha", "beta", "gamma"], w.Lines);
            Assert.True(w.Editable);
            Assert.Equal(1, w.CursorLine);
            Assert.Equal(2, w.CursorCol);
            snap.Dispose();

            w.BoxAt(0, 0, 2, 4, "single");
            Assert.StartsWith("┌───┐", w.Lines[0]);
            Assert.StartsWith("│", w.Lines[1]);
            Assert.StartsWith("└───┘", w.Lines[2]);

            var beforeCount = wm.WindowCount;
            var id2 = wm.AddWindow("ptfind_name", "ptfind_title", 10, 20, 100, 80);
            Assert.True(id2 > 0);
            try
            {
                var found = wm.Find("ptfind_title");
                Assert.NotNull(found);
                Assert.Equal(id2, found!.Id);
                Assert.Equal(id2, wm.Find("ptfind_name")?.Id);
                Assert.Null(wm.Find(""));
                Assert.Null(wm.Find(null));
                Assert.True(GfxWindowManager.CharWidth() > 0);
                Assert.True(GfxWindowManager.CharHeight() > 0);
                Assert.Equal(beforeCount + 1, wm.WindowCount);
                var zorder = wm.ZOrdered.Select(x => x.Id).ToList();
                Assert.True(zorder.IndexOf(id) < zorder.IndexOf(id2));
                wm.Raise(id);
                zorder = wm.ZOrdered.Select(x => x.Id).ToList();
                Assert.True(zorder.IndexOf(id) > zorder.IndexOf(id2));
                Assert.Contains(wm.Windows, x => x.Id == id2);
                wm.ResizeTo(id2, 2, 3);
                var resized = wm.Get(id2)!;
                Assert.Equal(16, resized.W);
                Assert.Equal(24, resized.H);
                var tinyId = wm.AddWindow("tiny", "Tiny", 0, 0, 5, 5);
                var tiny = wm.Get(tinyId)!;
                Assert.Equal(16, tiny.W);
                Assert.Equal(24, tiny.H);
                wm.Close(tinyId);
                var origW = wm.ScreenW;
                var origH = wm.ScreenH;
                try
                {
                    wm.ScreenW = 0;
                    wm.ScreenH = -3;
                    Assert.Equal(1, wm.ScreenW);
                    Assert.Equal(1, wm.ScreenH);
                }
                finally { wm.ScreenW = origW; wm.ScreenH = origH; }
            }
            finally { wm.Close(id2); }
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void ResizeEdge_Checked_Sul_C()
    {
        var wm = new GfxWindowManager();
        var id = wm.AddWindow("edgetest", "Title", 10, 20, 200, 150);
        Assert.True(id > 0);
        try
        {
            var w = wm.Get(id)!;
            Assert.Equal("e", wm.ResizeEdgeAt(w, 210, 100));
            Assert.Equal("n", wm.ResizeEdgeAt(w, 100, 20));
            Assert.Equal("s", wm.ResizeEdgeAt(w, 100, 170));
            Assert.Equal("w", wm.ResizeEdgeAt(w, 10, 100));
            Assert.Equal("ne", wm.ResizeEdgeAt(w, 210, 20));
            Assert.Equal("nw", wm.ResizeEdgeAt(w, 10, 20));
            Assert.Equal("se", wm.ResizeEdgeAt(w, 210, 170));
            Assert.Equal("sw", wm.ResizeEdgeAt(w, 10,170));
            w.Resizable = false;
            Assert.Null(wm.ResizeEdgeAt(w, 210, 100));
            w.Resizable = true;
            wm.Minimize(id);
            Assert.Null(wm.ResizeEdgeAt(w, 210, 100));
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void Restore_If_Minimized_Sul_C()
    {
        var wm = new GfxWindowManager();
        var id = wm.AddWindow("restpx", "RestPx", 10, 10, 100, 80);
        Assert.True(id > 0);
        try
        {
            wm.Restore(id);
            Assert.NotEqual(GfxWindowState.Minimized, wm.Get(id)!.State);
            wm.Minimize(id);
            Assert.Equal(GfxWindowState.Minimized, wm.Get(id)!.State);
            wm.Restore(id);
            Assert.NotEqual(GfxWindowState.Minimized, wm.Get(id)!.State);
            wm.Restore(id);
            Assert.NotEqual(GfxWindowState.Minimized, wm.Get(id)!.State);
        }
        finally { wm.Close(id); }
    }

    [Fact]
    public void State_Map_And_Restore_Raised_Sul_C()
    {
        var wm = new GfxWindowManager();
        var id1 = wm.AddWindow("st1", "A", 10, 10, 100, 80);
        var id2 = wm.AddWindow("st2", "B", 30, 30, 100, 80);
        Assert.True(id1 > 0 && id2 > 0);
        try
        {
            var w = wm.Get(id1)!;
            foreach (var st in new[] { GfxWindowState.SnappedLeft, GfxWindowState.SnappedRight,
                GfxWindowState.Maximized, GfxWindowState.Tiled, GfxWindowState.Floating,
                GfxWindowState.Minimized, GfxWindowState.Floating })
            {
                w.State = st;
                Assert.Equal(st, wm.Get(id1)!.State);
            }

            wm.Raise(id1);
            Assert.Equal(id1, wm.ActiveId);
            wm.Minimize(id1);
            Assert.Equal(GfxWindowState.Minimized, wm.Get(id1)!.State);
            wm.Restore(id1);
            Assert.Equal(GfxWindowState.Floating, wm.Get(id1)!.State);
            Assert.Equal(id1, wm.ActiveId);
        }
        finally { wm.Close(id1); wm.Close(id2); }
    }

    [Fact]
    public void Desktop_Clamp_Sul_C()
    {
        var wm = new GfxWindowManager();
        var id = wm.AddWindow("deskpx", "DeskPx", 10, 10, 100, 80);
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
}
