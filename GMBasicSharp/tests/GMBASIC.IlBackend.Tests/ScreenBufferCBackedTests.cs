// FILE: tests/GMBASIC.IlBackend.Tests/ScreenBufferCBackedTests.cs
// Verifica SetString/FillRect/SetStringN di ScreenBuffer sul kernel C (gmb_screen_*_opts).
using CommonLib.Consoles.Tui;
using CommonLib.Screens;
using Xunit;

namespace Basic.IlBackend.Tests;

public class ScreenBufferCBackedTests
{
    [Fact]
    public void SetString_FillRect_SetStringN_Sul_C()
    {
        using var buf = new ScreenBuffer(6, 3);
        buf.SetChar(0, 0, 'a', CellColor.Red, CellColor.Blue);
        buf.SetChar(1, 0, 'b', CellColor.Green, CellColor.Yellow);
        buf.SetChar(0, 0, 'q');
        Assert.Equal('q', buf.Cells[0, 0].Character);
        Assert.Equal(CellColor.Red, buf.Cells[0, 0].ForegroundRgb!.Value);
        Assert.Equal(CellColor.Blue, buf.Cells[0, 0].BackgroundRgb!.Value);
        buf.SetString(0, 0, "cd");
        Assert.Equal('c', buf.Cells[0, 0].Character);
        Assert.Equal(CellColor.Red, buf.Cells[0, 0].ForegroundRgb!.Value);
        Assert.Equal(CellColor.Blue, buf.Cells[0, 0].BackgroundRgb!.Value);
        Assert.Equal('d', buf.Cells[0, 1].Character);
        Assert.Equal(CellColor.Green, buf.Cells[0, 1].ForegroundRgb!.Value);
        Assert.Equal(CellColor.Yellow, buf.Cells[0, 1].BackgroundRgb!.Value);

        buf.SetString(0, 1, "xy", CellColor.Cyan, CellColor.Black);
        Assert.Equal('x', buf.Cells[1, 0].Character);
        Assert.Equal(CellColor.Cyan, buf.Cells[1, 0].ForegroundRgb!.Value);
        Assert.Equal(CellColor.Black, buf.Cells[1, 0].BackgroundRgb!.Value);

        buf.SetChar(1, 1, 'z', CellColor.Magenta, CellColor.Green);
        buf.FillRect(1, 0, 1, 2, '.');
        Assert.Equal('.', buf.Cells[1, 0].Character);
        Assert.Equal('.', buf.Cells[1, 1].Character);
        Assert.Equal(CellColor.Magenta, buf.Cells[1, 1].ForegroundRgb!.Value);
        Assert.Equal(CellColor.Green, buf.Cells[1, 1].BackgroundRgb!.Value);
        buf.FillRect(-2, -2, 10, 10, ' ', CellColor.White, CellColor.Black);

        Assert.Equal(5, buf.SetStringN(2, 2, "abcdef", 3));
        Assert.Equal('a', buf.Cells[2, 2].Character);
        Assert.Equal('b', buf.Cells[2, 3].Character);
        Assert.Equal('c', buf.Cells[2, 4].Character);
        Assert.Equal(3, buf.SetStringN(1, 2, "ab", 10));
        Assert.Equal('a', buf.Cells[2, 1].Character);
        Assert.Equal('b', buf.Cells[2, 2].Character);
        buf.SetString(-3, -3, "noop");
    }
}
