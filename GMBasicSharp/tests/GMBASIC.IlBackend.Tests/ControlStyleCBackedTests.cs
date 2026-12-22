// FILE: tests/GMBASIC.IlBackend.Tests/ControlStyleCBackedTests.cs
// Verifica ControlStyle sul runtime C condiviso (gmb_control_style_*).
using CommonLib.Consoles.Tui;
using CommonLib.Screens;
using Xunit;

namespace Basic.IlBackend.Tests;

public class ControlStyleCBackedTests
{
    [Fact]
    public void WithColors_Effective_Clone_Sul_C()
    {
        var red = new CellColor { R = 255, G = 0, B = 0 };
        var blue = new CellColor { R = 0, G = 0, B = 255 };
        var green = new CellColor { R = 0, G = 255, B = 0 };
        var yellow = new CellColor { R = 255, G = 255, B = 0 };
        var s = new ControlStyle()
            .WithColors(red, blue)
            .WithFocusColors(green, yellow)
            .WithFill('*');

        Assert.True(s.Explicit);
        Assert.Equal(red, s.Fg);
        Assert.Equal(blue, s.Bg);
        Assert.Equal(green, s.FgFocus);
        Assert.Equal(yellow, s.BgFocus);
        Assert.Equal('*', s.FillChar);

        var (fg, bg) = s.Effective();
        Assert.Equal(red, fg);
        Assert.Equal(blue, bg);
        (fg, bg) = s.Effective(focused: true);
        Assert.Equal(green, fg);
        Assert.Equal(yellow, bg);

        var clone = s.Clone();
        Assert.True(clone.Explicit);
        Assert.Equal('*', clone.FillChar);
        Assert.Equal(green, clone.FgFocus);
        Assert.Equal(yellow, clone.BgFocus);
    }

    [Fact]
    public void Property_Set_Get_Explicit_Sul_C()
    {
        var red = new CellColor { R = 255, G = 0, B = 0 };
        var s = new ControlStyle();
        Assert.False(s.Explicit);
        s.Fg = red;
        Assert.True(s.Explicit);
        Assert.Equal(red, s.Fg);
        s.Fg = null;
        Assert.Null(s.Fg);
        Assert.True(s.Explicit);
        s.BgError = red;
        Assert.Equal(red, s.BgError);
        s.BgError = null;
        Assert.Null(s.BgError);
    }

    [Fact]
    public void Default_FromTheme_Dal_C()
    {
        var d = ControlStyle.Default();
        Assert.False(d.Explicit);
        Assert.NotNull(d.Fg);
        Assert.NotNull(d.Bg);
        Assert.NotNull(d.FgFocus);
        Assert.NotNull(d.BgFocus);
        Assert.NotNull(d.FgError);
        Assert.NotNull(d.BgError);
        Assert.NotNull(d.SelFg);
        Assert.NotNull(d.SelBg);
        Assert.Equal(' ', d.FillChar);

        var theme = Theme.Named("midnight");
        Assert.Equal('·', theme.DesktopPattern);
        var ft = ControlStyle.FromTheme(theme);
        Assert.False(ft.Explicit);
        Assert.NotNull(ft.Fg);
        Assert.Equal(theme.Text, ft.Fg);

        var blank = Theme.Named(" ");
        Assert.Equal("TurboVision", blank.Name);
        Assert.Equal('░', blank.DesktopPattern);
        Assert.NotNull(blank.Text);
        ControlStyle.SetTheme(blank);
        Assert.Equal("turbovision", ControlStyle.ActiveTheme.Name);
    }
}
