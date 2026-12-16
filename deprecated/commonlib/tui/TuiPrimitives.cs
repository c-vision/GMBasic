// FILE: CommonLib.Consoles.Tui.TuiPrimitives.cs
// Primitivi TUI/Clipper condivisi C-backed: geometria, tasti, eventi UI e mouse.
// Sostituiscono ClipperLib.Clipper (deprecato): i codici chiave sono quelli del runtime
// C (gmb_tui_clipper.h / gmb_tui.h GMB_K_*), i tipi sono il contratto dei bridge.
using System;
using System.Collections.Generic;
using CommonLib.Screens;

namespace CommonLib.Consoles.Tui;

/// <summary>Rettangolo a celle (X,Y,W,H; Right/Bottom inclusivi come Clipper).</summary>
public struct ScreenRect
{
    public int X { get; set; }
    public int Y { get; set; }
    public int W { get; set; }
    public int H { get; set; }

    public ScreenRect(int x, int y, int w, int h)
    {
        X = x; Y = y; W = w; H = h;
    }

    public int Right => X + W - 1;
    public int Bottom => Y + H - 1;

    public bool Contains(int x, int y) =>
        x >= X && x < X + W && y >= Y && y < Y + H;

    public ScreenRect? Intersect(ScreenRect o)
    {
        var x = Math.Max(X, o.X);
        var y = Math.Max(Y, o.Y);
        var r = Math.Min(Right, o.Right);
        var b = Math.Min(Bottom, o.Bottom);
        if (r < x || b < y) return null;
        return new ScreenRect(x, y, r - x + 1, b - y + 1);
    }
}

/// <summary>Stile del bordo di un pannello/finestra.</summary>
public enum PanelBorder { None, Single, Double, Rounded }

/// <summary>Azioni dei pulsanti titlebar di una finestra gestita.</summary>
public enum WinControl
{
    Minimize,
    Maximize,
    Close
}

/// <summary>Modificatori di tasto (maschera compatibile GMB_KM_* del runtime C).</summary>
[Flags]
public enum KeyModifiers : byte
{
    None = 0,
    Shift = 1,
    Control = 2,
    Alt = 4,
    Meta = 8,
    Super = 16,
    Hyper = 32,
}

/// <summary>Codici dei tasti interni Clipper (gmb_tui.h GMB_K_*).</summary>
public static class KeyConstants
{
    public const int K_LEFT = 19;
    public const int K_RIGHT = 4;
    public const int K_UP = 5;
    public const int K_DOWN = 24;
    public const int K_ENTER = 13;
    public const int K_RETURN = 13;
    public const int K_ESC = 27;
    public const int K_TAB = 9;
    public const int K_BTAB = 15;
    public const int K_BS = 127;
    public const int K_INS = 22;
    public const int K_DEL = 7;
    public const int K_HOME = 1;
    public const int K_END = 6;
    public const int K_PGUP = 18;
    public const int K_PGDN = 3;
    public const int K_MOUSE_BASE = -1000;

    /// <summary>Decodifica una key code di mouse (x, y, button, pressed).</summary>
    public static (int x, int y, int button, bool pressed) DecodeMouseKey(int key)
    {
        var raw = K_MOUSE_BASE - key;
        var p = raw % 10;
        var btn = (raw / 10) % 100;
        var yy = (raw / 1000) % 1000;
        var xx = raw / 1000000;
        return (xx, yy, btn, p != 0);
    }

    // I codici F-Key (300..311) stanno SOPRA l'intervallo caratteri stampabili (32..126).
    public const int K_F1 = 300;
    public const int K_F2 = 301;
    public const int K_F3 = 302;
    public const int K_F4 = 303;
    public const int K_F5 = 304;
    public const int K_F6 = 305;
    public const int K_F7 = 306;
    public const int K_F8 = 307;
    public const int K_F9 = 308;
    public const int K_F10 = 309;
    public const int K_F11 = 310;
    public const int K_F12 = 311;

    public const int BLINK_MS = 400;

    public static string BORDER_SINGLE = "┌─┐│┘─└│ ";
    public static string BORDER_DOUBLE = "╔═╗║╝═╚║ ";
}

/// <summary>Evento UI unificato: tastiera, mouse, resize o paste.</summary>
public abstract record UiEvent;

public sealed record UiKey(int Key, KeyModifiers Modifiers) : UiEvent;
public sealed record UiMouse(MouseAction Action) : UiEvent;
public sealed record UiResize(int Width, int Height) : UiEvent;
public sealed record UiPaste(string Text) : UiEvent;
public sealed record UiNone : UiEvent;

/// <summary>Tipi di azione mouse riconosciuti (con coordinate).</summary>
public enum MouseActionKind
{
    Click,
    DoubleClick,
    RightClick,
    MiddleClick,
    Drag,
    ScrollUp,
    ScrollDown,
    ScrollLeft,
    ScrollRight,
    Release,
    None,
    Move,
    /// <summary>Terzo click rapido sulla stessa cella (seleziona la riga).</summary>
    TripleClick,
}

/// <summary>Azione mouse con coordinate 0-based e sentinella INKEY.</summary>
public sealed class MouseAction
{
    public MouseActionKind Kind { get; }
    public int X { get; }
    public int Y { get; }
    public KeyModifiers Modifiers { get; }

    public MouseAction(MouseActionKind kind, int x, int y, KeyModifiers modifiers = KeyModifiers.None)
    {
        Kind = kind;
        X = x;
        Y = y;
        Modifiers = modifiers;
    }

    public static MouseAction Click(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.Click, x, y, mods);
    public static MouseAction DoubleClick(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.DoubleClick, x, y, mods);
    public static MouseAction TripleClick(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.TripleClick, x, y, mods);
    public static MouseAction RightClick(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.RightClick, x, y, mods);
    public static MouseAction MiddleClick(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.MiddleClick, x, y, mods);
    public static MouseAction Drag(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.Drag, x, y, mods);
    public static MouseAction ScrollUp(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.ScrollUp, x, y, mods);
    public static MouseAction ScrollDown(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.ScrollDown, x, y, mods);
    public static MouseAction ScrollLeft(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.ScrollLeft, x, y, mods);
    public static MouseAction ScrollRight(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.ScrollRight, x, y, mods);
    public static MouseAction Release(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.Release, x, y, mods);
    public static MouseAction None(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.None, x, y, mods);
    public static MouseAction Move(int x, int y, KeyModifiers mods = KeyModifiers.None) => new(MouseActionKind.Move, x, y, mods);

    /// <summary>INKEY sentinel coerente con <see cref="KeyConstants.K_MOUSE_BASE"/>.</summary>
    public int InkeyCode => KeyConstants.K_MOUSE_BASE - (int)Kind;

    /// <summary>Ricostruisce l'azione da un codice INKEY leggendo le coordinate dallo stato.</summary>
    public static MouseAction? FromInkeyCode(int inkey)
    {
        var raw = KeyConstants.K_MOUSE_BASE - inkey;
        if (Enum.IsDefined(typeof(MouseActionKind), raw))
        {
            var st = TuiClipper.State;
            var mods = KeyModifiers.None;
            if (st.MouseShift[0] || st.MouseShift[1] || st.MouseShift[2]) mods |= KeyModifiers.Shift;
            if (st.MouseCtrl[0] || st.MouseCtrl[1] || st.MouseCtrl[2]) mods |= KeyModifiers.Control;
            return new MouseAction((MouseActionKind)raw, st.MouseX, st.MouseY, mods);
        }
        return null;
    }

    public override string ToString() => $"{Kind}({X},{Y})";
}

/// <summary>Mappa i tasti ConsoleKey ai codici interni KeyConstants (frecce/TAB/INS/DEL...).</summary>
public static class TuiKeyMapper
{
    public static int ToInternalKey(ConsoleKeyInfo cki)
    {
        return cki.Key switch
        {
            ConsoleKey.UpArrow => KeyConstants.K_UP,
            ConsoleKey.DownArrow => KeyConstants.K_DOWN,
            ConsoleKey.LeftArrow => KeyConstants.K_LEFT,
            ConsoleKey.RightArrow => KeyConstants.K_RIGHT,
            ConsoleKey.Tab => KeyConstants.K_TAB,
            ConsoleKey.Enter => KeyConstants.K_ENTER,
            ConsoleKey.Escape => KeyConstants.K_ESC,
            ConsoleKey.Backspace => KeyConstants.K_BS,
            ConsoleKey.Delete => KeyConstants.K_DEL,
            ConsoleKey.Insert => KeyConstants.K_INS,
            ConsoleKey.Home => KeyConstants.K_HOME,
            ConsoleKey.End => KeyConstants.K_END,
            ConsoleKey.PageUp => KeyConstants.K_PGUP,
            ConsoleKey.PageDown => KeyConstants.K_PGDN,
            _ => (int)cki.Key
        };
    }
}
