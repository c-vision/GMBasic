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
