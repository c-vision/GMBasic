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
        Assert.Equal(20, w.Rect.W);
        Assert.Equal("s", w.ResizeEdgeAt(5, 11));
    }
}
