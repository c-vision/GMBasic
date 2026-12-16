// FILE: tests/GMBASIC.IlBackend.Tests/TuiPrimitivesCBackedTests.cs
// Verifica ANSI, decodifica key mouse e ScreenConfig sul runtime C condiviso.
using CommonLib.Consoles.Tui;
using CommonLib.Screens;
using Xunit;

namespace Basic.IlBackend.Tests;

public class TuiPrimitivesCBackedTests
{
    [Fact]
    public void Ansi_E_MouseKey_Sul_C()
    {
        Assert.Equal("\x1b[38;2;1;2;3m", Ansi.FgRgb(1, 2, 3));
        Assert.Equal("\x1b[48;2;4;5;6m", Ansi.BgRgb(4, 5, 6));
        Assert.Equal("\x1b[38;5;9m", Ansi.Fg256(9));
        Assert.Equal("\x1b[48;5;12m", Ansi.Bg256(12));
        Assert.Equal("\x1b[2;5H", Ansi.MoveTo(5, 2));

        var (x, y, button, pressed) = KeyConstants.DecodeMouseKey(-12035011);
        Assert.Equal(12, x);
        Assert.Equal(34, y);
        Assert.Equal(1, button);
        Assert.True(pressed);
        var none = KeyConstants.DecodeMouseKey(0);
        Assert.Equal((0, 0, 0, false), none);
    }

    [Fact]
    public void ScreenConfig_Da_Runtime_C()
    {
        var cfg = ScreenConfig.ManagedTextDefault;
        Assert.Equal(ScreenMode.Text, cfg.Mode);
        Assert.Equal(100, cfg.CharGridWidth);
        Assert.Equal(40, cfg.CharGridHeight);
        Assert.Equal(15, cfg.DefaultFgColor);
        Assert.Equal("Console", cfg.PaletteName);
        Assert.Equal("Fira Code", cfg.FontPath);
        Assert.Equal(14, cfg.FontSize);
        Assert.Equal(16, cfg.ResolvedPalette.Length);

        var vga = ScreenConfig.Palettes.Vga16Managed;
        Assert.Equal(16, vga.Length);
        Assert.Equal(new byte[] { 0, 0, 0 }, vga[0]);
    }
}
