// FILE: tests/GMBASIC.IlBackend.Tests/ConsoleRendererCBackedTests.cs
// Verifica il frame ANSI di ConsoleRenderer sul kernel C (gmb_screen_render_ansi_frame).
using CommonLib.Consoles.Tui;
using CommonLib.Screens;
using Xunit;

namespace Basic.IlBackend.Tests;

public class ConsoleRendererCBackedTests
{
    [Fact]
    public void Frame_Ansi_Sul_C()
    {
        using var buf = new ScreenBuffer(2, 1);
        buf.SetChar(0, 0, 'A', CellColor.Red, CellColor.Blue);
        buf.SetChar(1, 0, 'B', CellColor.Red, CellColor.Blue);
        var frame = ConsoleRenderer.RenderAnsiFrame(buf, termW: 3, termH: 2);
        var expected =
            "\x1b[1;1H" +
            "\x1b[1;1H\x1b[38;2;255;0;0m\x1b[48;2;0;0;255mAB\x1b[49m\x1b[39m " +
            "\x1b[2;1H\x1b[0m   " +
            "\x1b[0m";
        Assert.Equal(expected, frame);
    }

    [Fact]
    public void Attributi_Cella_Preservati_Sul_C()
    {
        using var buf = new ScreenBuffer(2, 1);
        buf.Cells[0, 0] = new ScreenCell('Z', CellColor.Red, CellColor.Blue,
            ScreenCellAttributes.Bold | ScreenCellAttributes.Underline);
        var cell = buf.Cells[0, 0];
        Assert.Equal('Z', cell.Character);
        Assert.Equal(ScreenCellAttributes.Bold | ScreenCellAttributes.Underline, cell.Attributes);
        var copied = buf.CopyCellsClipped(2, 1);
        Assert.Equal(ScreenCellAttributes.Bold | ScreenCellAttributes.Underline, copied[0, 0].Attributes);
    }

    [Fact]
    public void CopyCells_Clipped_Sul_C()
    {
        using var buf = new ScreenBuffer(3, 2);
        buf.SetChar(0, 0, 'A', CellColor.Red, CellColor.Blue);
        buf.SetChar(1, 0, 'B', CellColor.Green, CellColor.Black);
        buf.SetChar(2, 0, 'C', CellColor.Green, CellColor.Black);
        buf.SetChar(0, 1, 'D', CellColor.Green, CellColor.Black);

        var clipped = buf.CopyCellsClipped(2, 1);
        Assert.Equal(1, clipped.GetLength(0));
        Assert.Equal(2, clipped.GetLength(1));
        Assert.Equal('A', clipped[0, 0].Character);
        Assert.Equal('B', clipped[0, 1].Character);
        Assert.Equal(CellColor.Red, clipped[0, 0].ForegroundRgb);
        Assert.Equal(CellColor.Blue, clipped[0, 0].BackgroundRgb);

        var full = buf.CopyCellsClipped(10, 10);
        Assert.Equal(2, full.GetLength(0));
        Assert.Equal(3, full.GetLength(1));
        Assert.Equal('D', full[1, 0].Character);

        var none = buf.CopyCellsClipped(0, 5);
        Assert.Equal(0, none.GetLength(0));
        Assert.Equal(0, none.GetLength(1));
    }

    [Fact]
    public void Frame_Clipping_Sul_C()
    {
        using var buf = new ScreenBuffer(3, 2);
        buf.SetChar(0, 0, 'X', CellColor.Green, CellColor.Black);
        buf.SetChar(1, 0, 'Y', CellColor.Green, CellColor.Black);
        buf.SetChar(2, 0, 'Z', CellColor.Green, CellColor.Black);
        buf.SetChar(0, 1, 'Q', CellColor.Green, CellColor.Black);
        var frame = ConsoleRenderer.RenderAnsiFrame(buf, termW: 2, termH: 1);
        Assert.Contains("\x1b[1;1H\x1b[38;2;0;255;0m\x1b[48;2;0;0;0mXY", frame);
        Assert.DoesNotContain("Z", frame);
        Assert.DoesNotContain("Q", frame);
        Assert.EndsWith("\x1b[0m", frame);
    }
}
