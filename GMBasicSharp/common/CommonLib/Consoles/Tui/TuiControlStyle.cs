// FILE: CommonLib.Consoles.Tui.TuiControlStyle.cs
// Visual style dei controlli TUI: colori, ruoli, default/from_theme, clone, With* ed
// Effective vivono nel runtime C condiviso (`gmb_tui_style.c` → `ControlStyleNative.cs`).
// Qui restano l'API pubblica C# (CellColor? nullable, Theme/ActiveTheme) e il mapping
// dei tipi host.

using CommonLib.Screens;

namespace CommonLib.Consoles.Tui;

/// <summary>
/// Visual style for a control. Centralizes every color role so controls never
/// hardcode CellColor literals. Color roles:
///  - Normal (no focus): Fg / Bg
///  - Focus:            FgFocus / BgFocus
///  - Error:            FgError / BgError
///  - Selected/Header:  SelFg / SelBg
/// </summary>
public class ControlStyle
{
    private ControlStyleNative.CStyle _c;

    public ControlStyle()
    {
        ControlStyleNative.Init(ref _c);
    }

    private ControlStyle(ControlStyleNative.CStyle c)
    {
        _c = c;
    }

    private static ControlStyleNative.CColor ToC(CellColor c) => new()
    {
        r = c.R, g = c.G, b = c.B, is_default = (byte)(c.IsDefault ? 1 : 0)
    };

    private static CellColor FromC(ControlStyleNative.CColor c) => new()
    {
        R = c.r, G = c.g, B = c.b, IsDefault = c.is_default != 0
    };

    private static NativeTheme.CColor ToThemeC(CellColor c) => new()
    {
        r = c.R, g = c.G, b = c.B, is_default = c.IsDefault
    };

    private CellColor? GetColorProp(int field)
        => ControlStyleNative.GetColor(ref _c, field, out var c) != 0 ? FromC(c) : null;

    private void SetColorProp(int field, CellColor? value)
    {
        if (value is { } c)
            ControlStyleNative.SetColor(ref _c, field, ToC(c), 1);
        else
            ControlStyleNative.SetColor(ref _c, field, default, 0);
    }

    public CellColor? Fg { get => GetColorProp(0); set => SetColorProp(0, value); }
    public CellColor? Bg { get => GetColorProp(1); set => SetColorProp(1, value); }
    public CellColor? FgFocus { get => GetColorProp(2); set => SetColorProp(2, value); }
    public CellColor? BgFocus { get => GetColorProp(3); set => SetColorProp(3, value); }
    public CellColor? FgError { get => GetColorProp(4); set => SetColorProp(4, value); }
    public CellColor? BgError { get => GetColorProp(5); set => SetColorProp(5, value); }
    public CellColor? SelFg { get => GetColorProp(6); set => SetColorProp(6, value); }
    public CellColor? SelBg { get => GetColorProp(7); set => SetColorProp(7, value); }
    public char FillChar { get => (char)_c.fill_char; set => _c.fill_char = (byte)value; }

    /// <summary>True se il chiamante ha impostato colori ESPLICITI (WithColors/...).</summary>
    public bool Explicit => ControlStyleNative.IsExplicit(ref _c) != 0;

    /// <summary>Tema globale attivo (letto dal runtime C).</summary>
    public static Theme ActiveTheme => Theme.Named(NativeTheme.UiThemeName());

    /// <summary>Imposta il tema globale nel runtime C (via unica, come la grafica).</summary>
    public static void SetTheme(Theme theme) => NativeTheme.gmb_ui_set_theme_name(theme.Name);

    public static ControlStyle Default()
        => new(ControlStyleNative.Default());

    /// <summary>Build a ControlStyle from a Theme palette (so themes apply to controls).</summary>
    public static ControlStyle FromTheme(Theme t)
    {
        var ct = new NativeTheme.CTheme
        {
            desktop_bg = ToThemeC(t.DesktopBg), window_bg = ToThemeC(t.WindowBg),
            title_focus = ToThemeC(t.TitleFocus), title_blur = ToThemeC(t.TitleBlur),
            title_fg = ToThemeC(t.TitleFg), border = ToThemeC(t.Border),
            ctrl_fg = ToThemeC(t.CtrlFg), close_fg = ToThemeC(t.CloseFg),
            text = ToThemeC(t.Text), dim = ToThemeC(t.Dim), accent = ToThemeC(t.Accent),
            active_bg = ToThemeC(t.ActiveBg), shadow = ToThemeC(t.Shadow),
        };
        return new ControlStyle(ControlStyleNative.FromTheme(ref ct));
    }

    public ControlStyle Clone() => new(_c);

    public ControlStyle WithColors(CellColor fg, CellColor bg)
    {
        ControlStyleNative.WithColors(ref _c, ToC(fg), ToC(bg));
        return this;
    }

    public ControlStyle WithFocusColors(CellColor fg, CellColor bg)
    {
        ControlStyleNative.WithFocusColors(ref _c, ToC(fg), ToC(bg));
        return this;
    }

    public ControlStyle WithErrorColors(CellColor fg, CellColor bg)
    {
        ControlStyleNative.WithErrorColors(ref _c, ToC(fg), ToC(bg));
        return this;
    }

    public ControlStyle WithSelectedColors(CellColor fg, CellColor bg)
    {
        ControlStyleNative.WithSelectedColors(ref _c, ToC(fg), ToC(bg));
        return this;
    }

    public ControlStyle WithFill(char fill)
    {
        ControlStyleNative.WithFill(ref _c, (byte)fill);
        return this;
    }

    /// <summary>Resolve the (fg, bg) pair for the given state.</summary>
    public (CellColor fg, CellColor bg) Effective(bool focused = false, bool error = false, bool selected = false)
    {
        ControlStyleNative.Effective(ref _c, focused, error, selected, out var fg, out var bg);
        return (FromC(fg), FromC(bg));
    }
}
