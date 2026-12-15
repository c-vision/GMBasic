// FILE: CommonLib.Consoles.Tui.TuiClipperState.cs
// Stato Clipper/TUI condiviso dai backend gestiti (IL/PCode): buffer di schermo C-backed
// (`gmb_screen_buffer_t`), hook di rendering, messaggio/prompt e cursore. Il motore TUI
// (widget, finestre, clipper) vive nel runtime C (gmb_tui_*/gmb_clipper_*/gmb_winstmt_*);
// questa classe è il piccolo stato di orchestrazione del render lato runtime C#.
using System;
using CommonLib.Screens;

namespace CommonLib.Consoles.Tui;

public sealed class TuiClipperState
{
    public ScreenBuffer Buffer { get; set; }
    public Action<ScreenBuffer>? RenderHook { get; set; }
    public int? MessageRow;
    public string MessageText = "";
    public int MessageCol;
    public CellColor Fg { get; set; } = CellColor.White;
    public CellColor Bg { get; set; } = CellColor.Black;
    public bool SetBell = true;
    public bool SetConfirm;
    public bool SetCentury;
    public bool CursorVisible = true;
    public int MouseX;
    public int MouseY;
    public bool[] MouseShift = new bool[3];
    public bool[] MouseCtrl = new bool[3];

    public TuiClipperState(int width = 80, int height = 24)
    {
        Buffer = new ScreenBuffer(width, height);
    }

    public void InvokeRenderHook() => RenderHook?.Invoke(Buffer);
}

/// <summary>Operazioni Clipper di stato/render usate dai backend gestiti.</summary>
public static class TuiClipper
{
    private static TuiClipperState? _state;
    public static TuiClipperState State => _state ??= new TuiClipperState();

    public static void Reset() => _state = null;

    /// <summary>SET MESSAGE TO n — riga del messaggio; 0 disabilita, null = getter.</summary>
    public static int? SetMessage(int? row = null)
    {
        if (row.HasValue) State.MessageRow = row.Value == 0 ? null : row.Value;
        return State.MessageRow;
    }

    /// <summary>MESSAGE()/MESSAGE(text) — testo corrente del messaggio.</summary>
    public static string Message(string? text = null)
    {
        if (text != null) State.MessageText = text;
        return State.MessageText;
    }

    /// <summary>@...PROMPT(row, col, text) — disegna il messaggio sulla riga SET MESSAGE.</summary>
    public static void Prompt(int row, int col, string text)
    {
        var st = State;
        if (st.MessageRow.HasValue && st.MessageRow.Value == row)
        {
            var fg = st.Fg;
            var bg = st.Bg;
            if (st.MessageText.Length > 0)
            {
                var blank = new string(' ', st.MessageText.Length);
                st.Buffer.SetString(st.MessageCol, st.MessageRow.Value, blank, fg, bg);
            }
            st.Buffer.SetString(col, st.MessageRow.Value, text, fg, bg);
            st.MessageCol = col;
        }
        st.MessageText = text;
    }

    /// <summary>Cursore visibile/nascosto.</summary>
    public static void SetCursor(bool on) => State.CursorVisible = on;
}

/// <summary>Disegno di widget singoli sul buffer tramite il runtime C (gmb_tui_draw_control).</summary>
public static class TuiWidgetPainter
{
    /// <summary>STATUSBAR TUI su una riga del buffer (kind GMB_DK_STATUSBAR = 15).</summary>
    public static bool DrawStatusBar(ScreenBuffer buf, int x, int y, int width, string text)
    {
        if (buf.Handle == IntPtr.Zero || width <= 0) return false;
        var r = new NativeControlDraw.Req
        {
            Kind = 15, X = x, Y = y, W = width, H = 1, Text = text ?? ""
        };
        return NativeControlDraw.gmb_tui_draw_control(buf.Handle, ref r) != 0;
    }
}
