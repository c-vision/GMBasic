// FILE: CommonLib.Consoles.Tui.TuiClipperState.cs
// Stato Clipper/TUI condiviso dai backend gestiti (IL/PCode): buffer di schermo C-backed
// (`gmb_screen_buffer_t`), hook di rendering, messaggio/prompt e cursore. Il motore TUI
// (widget, finestre, clipper) vive nel runtime C (gmb_tui_*/gmb_clipper_*/gmb_winstmt_*);
// questa classe è il piccolo stato di orchestrazione del render lato runtime C#.
using System;
using System.Runtime.InteropServices;
using CommonLib.Screens;

namespace CommonLib.Consoles.Tui;

public sealed class TuiClipperState
{
    private readonly IntPtr _msg;

    public ScreenBuffer Buffer { get; set; }
    public Action<ScreenBuffer>? RenderHook { get; set; }

    public int? MessageRow
    {
        get => TuiPrimitivesNative.ClipMsgHasRow(_msg) != 0
            ? TuiPrimitivesNative.ClipMsgRow(_msg) : null;
        set => TuiPrimitivesNative.ClipMsgSetRow(_msg, value ?? 0);
    }

    public string MessageText
    {
        get
        {
            var p = TuiPrimitivesNative.ClipMsgText(_msg);
            return p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
        }
        set => TuiPrimitivesNative.ClipMsgSetText(_msg, value ?? "");
    }

    public int MessageCol
    {
        get => TuiPrimitivesNative.ClipMsgCol(_msg);
        set => TuiPrimitivesNative.ClipMsgSetCol(_msg, value);
    }

    internal IntPtr MsgHandle => _msg;

    public CellColor Fg
    {
        get => ReadColor(0);
        set => WriteColor(0, value);
    }
    public CellColor Bg
    {
        get => ReadColor(1);
        set => WriteColor(1, value);
    }

    private CellColor ReadColor(int which)
    {
        var v = TuiPrimitivesNative.ClipMsgGetColor(_msg, which);
        return new CellColor
        {
            R = (byte)v, G = (byte)(v >> 8), B = (byte)(v >> 16),
            IsDefault = ((v >> 24) & 1) != 0
        };
    }

    private void WriteColor(int which, CellColor c)
        => TuiPrimitivesNative.ClipMsgSetColor(_msg, which,
            (uint)c.R | ((uint)c.G << 8) | ((uint)c.B << 16) | (c.IsDefault ? 1u << 24 : 0u));
    public bool SetBell
    {
        get => TuiPrimitivesNative.ClipMsgGetFlag(_msg, 0) != 0;
        set => TuiPrimitivesNative.ClipMsgSetFlag(_msg, 0, value ? 1 : 0);
    }
    public bool SetConfirm
    {
        get => TuiPrimitivesNative.ClipMsgGetFlag(_msg, 1) != 0;
        set => TuiPrimitivesNative.ClipMsgSetFlag(_msg, 1, value ? 1 : 0);
    }
    public bool SetCentury
    {
        get => TuiPrimitivesNative.ClipMsgGetFlag(_msg, 2) != 0;
        set => TuiPrimitivesNative.ClipMsgSetFlag(_msg, 2, value ? 1 : 0);
    }
    public bool CursorVisible
    {
        get => TuiPrimitivesNative.ClipMsgGetFlag(_msg, 3) != 0;
        set => TuiPrimitivesNative.ClipMsgSetFlag(_msg, 3, value ? 1 : 0);
    }
    public int MouseX
    {
        get => TuiPrimitivesNative.ClipMsgGetInt(_msg, 0);
        set => TuiPrimitivesNative.ClipMsgSetInt(_msg, 0, value);
    }
    public int MouseY
    {
        get => TuiPrimitivesNative.ClipMsgGetInt(_msg, 1);
        set => TuiPrimitivesNative.ClipMsgSetInt(_msg, 1, value);
    }
    public bool GetMouseShift(int index) => TuiPrimitivesNative.ClipMsgGetMouseMod(_msg, 0, index) != 0;
    public void SetMouseShift(int index, bool value)
        => TuiPrimitivesNative.ClipMsgSetMouseMod(_msg, 0, index, value ? 1 : 0);
    public bool GetMouseCtrl(int index) => TuiPrimitivesNative.ClipMsgGetMouseMod(_msg, 1, index) != 0;
    public void SetMouseCtrl(int index, bool value)
        => TuiPrimitivesNative.ClipMsgSetMouseMod(_msg, 1, index, value ? 1 : 0);

    public TuiClipperState(int width = 80, int height = 24)
    {
        Buffer = new ScreenBuffer(width, height);
        _msg = TuiPrimitivesNative.ClipMsgNew();
        if (_msg == IntPtr.Zero)
            throw new InvalidOperationException("TuiClipperState: allocazione stato message C fallita.");
    }

    ~TuiClipperState()
    {
        if (_msg != IntPtr.Zero) TuiPrimitivesNative.ClipMsgFree(_msg);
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
        TuiPrimitivesNative.ClipMsgPrompt(st.MsgHandle, st.Buffer.Handle, row, col, text ?? "");
    }

    /// <summary>Cursore visibile/nascosto.</summary>
    public static void SetCursor(bool on) => State.CursorVisible = on;
}

/// <summary>Disegno di widget singoli sul buffer tramite il runtime C (gmb_tui_draw_control).</summary>
public static class TuiWidgetPainter
{
    /// <summary>STATUSBAR TUI su una riga del buffer (costruzione richiesta e disegno nel C).</summary>
    public static bool DrawStatusBar(ScreenBuffer buf, int x, int y, int width, string text)
        => NativeControlDraw.gmb_tui_draw_statusbar(buf.Handle, x, y, width, text ?? "") != 0;
}
