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

    [Fact]
    public void TileGrid_Sul_C()
    {
        var norm = new TileGrid(-3, 0);
        Assert.Equal(1, norm.Rows);
        Assert.Equal(1, norm.Cols);
        Assert.Equal(1, norm.Cells);
        Assert.Equal((0, 0), norm.RowCol(0));

        var g = new TileGrid(2, 3);
        Assert.Equal(6, g.Cells);
        Assert.Equal((1, 1), g.RowCol(4));
        Assert.Equal((1, 2), g.RowCol(5));
    }

    [Fact]
    public void TuiClipper_Prompt_Message_Sul_C()
    {
        TuiClipper.Reset();
        try
        {
            var st = TuiClipper.State;
            var buf = new ScreenBuffer(20, 4);
            st.Buffer = buf;
            Assert.Equal(CellColor.White, st.Fg);
            Assert.Equal(CellColor.Black, st.Bg);
            st.Fg = CellColor.Red;
            st.Bg = CellColor.Blue;
            Assert.Equal(CellColor.Red, st.Fg);
            Assert.Equal(CellColor.Blue, st.Bg);
            Assert.Equal(2, TuiClipper.SetMessage(2));
            TuiClipper.Prompt(2, 0, "hello");
            Assert.Equal('h', buf.Cells[2, 0].Character);
            Assert.Equal('o', buf.Cells[2, 4].Character);
            Assert.Equal(CellColor.Red, buf.Cells[2, 0].ForegroundRgb!.Value);
            Assert.Equal(0, st.MessageCol);

            TuiClipper.Prompt(2, 3, "x");
            Assert.Equal(' ', buf.Cells[2, 0].Character);
            Assert.Equal(' ', buf.Cells[2, 2].Character);
            Assert.Equal('x', buf.Cells[2, 3].Character);
            Assert.Equal(' ', buf.Cells[2, 4].Character);
            Assert.Equal(3, st.MessageCol);
            Assert.Equal("x", st.MessageText);

            TuiClipper.Prompt(1, 5, "y");
            Assert.Equal('x', buf.Cells[2, 3].Character);
            Assert.Equal("y", st.MessageText);

            st.Fg = CellColor.Default;
            Assert.True(st.Fg.IsDefault);
            Assert.Equal(CellColor.Default, st.Fg);
            buf.Dispose();
            TuiClipper.Reset();
        }
        finally { TuiClipper.Reset(); }
    }

    [Fact]
    public void TuiWidgetPainter_StatusBar_Sul_C()
    {
        using var buf = new ScreenBuffer(20, 3);
        Assert.False(TuiWidgetPainter.DrawStatusBar(buf, 0, 2, 0, "x"));
        Assert.True(TuiWidgetPainter.DrawStatusBar(buf, 0, 2, 20, "status"));
        Assert.True(TuiWidgetPainter.DrawStatusBar(buf, 0, 2, 20, null!));
    }

    [Fact]
    public void MouseAction_InkeyCode_Sul_C()
    {
        foreach (var kind in Enum.GetValues<MouseActionKind>())
        {
            var act = new MouseAction(kind, 0, 0);
            Assert.Equal(KeyConstants.K_MOUSE_BASE - (int)kind, act.InkeyCode);
        }
    }

    [Fact]
    public void MouseAction_FromInkeyCode_Sul_C()
    {
        var st = TuiClipper.State;
        var ox = st.MouseX; var oy = st.MouseY;
        var os = new[] { st.GetMouseShift(0), st.GetMouseShift(1), st.GetMouseShift(2) };
        var oc = new[] { st.GetMouseCtrl(0), st.GetMouseCtrl(1), st.GetMouseCtrl(2) };
        try
        {
            st.MouseX = 7; st.MouseY = 9;
            st.SetMouseShift(2, true);
            st.SetMouseCtrl(0, true);
            var a = MouseAction.Drag(0, 0);
            var back = MouseAction.FromInkeyCode(a.InkeyCode);
            Assert.NotNull(back);
            Assert.Equal(MouseActionKind.Drag, back!.Kind);
            Assert.Equal(7, back.X);
            Assert.Equal(9, back.Y);
            Assert.Equal(KeyModifiers.Shift | KeyModifiers.Control, back.Modifiers);
            Assert.Null(MouseAction.FromInkeyCode(1));

            st.SetMouseShift(2, false); st.SetMouseCtrl(0, false);
            st.SetMouseShift(1, true); st.SetMouseCtrl(2, true);
            var onlyMiddle = MouseAction.FromInkeyCode(MouseAction.Click(0, 0).InkeyCode);
            Assert.NotNull(onlyMiddle);
            Assert.Equal(MouseActionKind.Click, onlyMiddle!.Kind);
            Assert.Equal(KeyModifiers.Shift | KeyModifiers.Control, onlyMiddle.Modifiers);

            st.SetMouseShift(1, false); st.SetMouseCtrl(2, false);
            var plain = MouseAction.FromInkeyCode(MouseAction.Release(0, 0).InkeyCode);
            Assert.NotNull(plain);
            Assert.Equal(MouseActionKind.Release, plain!.Kind);
            Assert.Equal(KeyModifiers.None, plain.Modifiers);
        }
        finally
        {
            st.MouseX = ox; st.MouseY = oy;
            for (var i = 0; i < 3; i++) { st.SetMouseShift(i, os[i]); st.SetMouseCtrl(i, oc[i]); }
        }
    }

    [Fact]
    public void TuiClipper_State_Flags_Sul_C()
    {
        TuiClipper.Reset();
        try
        {
            var st = TuiClipper.State;
            Assert.True(st.SetBell);
            Assert.False(st.SetConfirm);
            Assert.False(st.SetCentury);
            Assert.True(st.CursorVisible);
            st.SetBell = false;
            st.SetConfirm = true;
            st.SetCentury = true;
            st.CursorVisible = false;
            Assert.False(st.SetBell);
            Assert.True(st.SetConfirm);
            Assert.True(st.SetCentury);
            Assert.False(st.CursorVisible);
            TuiClipper.SetCursor(true);
            Assert.True(st.CursorVisible);
            st.MouseX = 12; st.MouseY = 34;
            Assert.Equal(12, st.MouseX);
            Assert.Equal(34, st.MouseY);
        }
        finally { TuiClipper.Reset(); }
    }
}
