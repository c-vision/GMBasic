// FILE: tests/GMBASIC.IlBackend.Tests/TuiPrimitivesCBackedTests.cs
// Verifica ANSI, decodifica key mouse, ScreenConfig, geometria ScreenRect e mapping
// TuiKeyMapper sul runtime C condiviso.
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

    [Fact]
    public void ScreenRect_Contains_Intersect_Sul_C()
    {
        var r = new ScreenRect(2, 3, 4, 5);
        Assert.True(r.Contains(2, 3));
        Assert.True(r.Contains(5, 7));
        Assert.False(r.Contains(1, 3));
        Assert.False(r.Contains(6, 7));
        Assert.False(r.Contains(2, 8));

        var hit = r.Intersect(new ScreenRect(4, 1, 4, 4));
        Assert.Equal(new ScreenRect(4, 3, 2, 2), hit);

        Assert.Null(r.Intersect(new ScreenRect(6, 3, 2, 2)));
        Assert.Null(new ScreenRect(0, 0, 1, 1).Intersect(new ScreenRect(5, 5, 1, 1)));
        Assert.Equal(new ScreenRect(2, 3, 4, 5), r.Intersect(r));
    }

    [Theory]
    [InlineData(ConsoleKey.UpArrow, KeyConstants.K_UP)]
    [InlineData(ConsoleKey.DownArrow, KeyConstants.K_DOWN)]
    [InlineData(ConsoleKey.LeftArrow, KeyConstants.K_LEFT)]
    [InlineData(ConsoleKey.RightArrow, KeyConstants.K_RIGHT)]
    [InlineData(ConsoleKey.Tab, KeyConstants.K_TAB)]
    [InlineData(ConsoleKey.Enter, KeyConstants.K_ENTER)]
    [InlineData(ConsoleKey.Escape, KeyConstants.K_ESC)]
    [InlineData(ConsoleKey.Backspace, KeyConstants.K_BS)]
    [InlineData(ConsoleKey.Delete, KeyConstants.K_DEL)]
    [InlineData(ConsoleKey.Insert, KeyConstants.K_INS)]
    [InlineData(ConsoleKey.Home, KeyConstants.K_HOME)]
    [InlineData(ConsoleKey.End, KeyConstants.K_END)]
    [InlineData(ConsoleKey.PageUp, KeyConstants.K_PGUP)]
    [InlineData(ConsoleKey.PageDown, KeyConstants.K_PGDN)]
    [InlineData(ConsoleKey.A, 65)]
    public void TuiKeyMapper_Sul_C(ConsoleKey key, int expected)
    {
        var cki = new ConsoleKeyInfo('x', key, false, false, false);
        Assert.Equal(expected, TuiKeyMapper.ToInternalKey(cki));
    }
}
