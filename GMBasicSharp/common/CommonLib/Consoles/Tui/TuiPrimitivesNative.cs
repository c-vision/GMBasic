// FILE: CommonLib.Consoles.Tui.TuiPrimitivesNative.cs
// Bridge P/Invoke ai kernel TUI del runtime C condiviso (`gmb_screen_buffer.c` per ANSI,
// `gmb_tui.c` per la decodifica key mouse; esportati da `gmb_runtime_core`).

using System;
using System.Runtime.InteropServices;

namespace CommonLib.Consoles.Tui;

internal static class TuiPrimitivesNative
{
    private const string Lib = "gmb_runtime_core";

    static TuiPrimitivesNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(TuiPrimitivesNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_ansi_fgrgb", CallingConvention = CallingConvention.Cdecl)]
    internal static extern nuint AnsiFgRgb(byte r, byte g, byte b, byte[] outBuf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_ansi_bgrgb", CallingConvention = CallingConvention.Cdecl)]
    internal static extern nuint AnsiBgRgb(byte r, byte g, byte b, byte[] outBuf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_ansi_fg256", CallingConvention = CallingConvention.Cdecl)]
    internal static extern nuint AnsiFg256(int idx, byte[] outBuf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_ansi_bg256", CallingConvention = CallingConvention.Cdecl)]
    internal static extern nuint AnsiBg256(int idx, byte[] outBuf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_ansi_moveto", CallingConvention = CallingConvention.Cdecl)]
    internal static extern nuint AnsiMoveTo(int col, int row, byte[] outBuf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_key_decode_mouse", CallingConvention = CallingConvention.Cdecl)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool KeyDecodeMouse(int key, out int x, out int y, out int button,
        [MarshalAs(UnmanagedType.I1)] out bool pressed);

    [DllImport(Lib, EntryPoint = "gmb_tui_rect_contains", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int RectContains(int x, int y, int w, int h, int px, int py);

    [DllImport(Lib, EntryPoint = "gmb_tui_rect_intersect", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int RectIntersect(int ax, int ay, int aw, int ah,
        int bx, int by, int bw, int bh, out int ox, out int oy, out int ow, out int oh);

    [DllImport(Lib, EntryPoint = "gmb_tui_key_from_console", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int KeyFromConsole(int consoleKey);

    [DllImport(Lib, EntryPoint = "gmb_tui_mouse_from_inkey_state", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MouseFromInkeyState(int inkey, int mouseX, int mouseY, int shift, int ctrl,
        out int kind, out int x, out int y, out int mods);

    [DllImport(Lib, EntryPoint = "gmb_tui_mouse_from_inkey_flags", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MouseFromInkeyFlags(int inkey, int mouseX, int mouseY,
        bool shift0, bool shift1, bool shift2, bool ctrl0, bool ctrl1, bool ctrl2,
        out int kind, out int x, out int y, out int mods);

    [DllImport(Lib, EntryPoint = "gmb_tui_mouse_inkey_from_kind", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MouseInkeyFromKind(int kind);

    [DllImport(Lib, EntryPoint = "gmb_tui_tilegrid_init", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void TileGridInit(int rows, int cols, out int outRows, out int outCols);

    [DllImport(Lib, EntryPoint = "gmb_tui_tilegrid_cells", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TileGridCells(int rows, int cols);

    [DllImport(Lib, EntryPoint = "gmb_tui_tilegrid_rowcol", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void TileGridRowCol(int rows, int cols, int index, out int row, out int col);

    [DllImport(Lib, EntryPoint = "gmb_clipmsg_new", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr ClipMsgNew();
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ClipMsgFree(IntPtr m);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_set_row", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ClipMsgSetRow(IntPtr m, int row);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_has_row", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ClipMsgHasRow(IntPtr m);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_row", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ClipMsgRow(IntPtr m);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_set_text", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ClipMsgSetText(IntPtr m, [MarshalAs(UnmanagedType.LPUTF8Str)] string? text);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_text", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr ClipMsgText(IntPtr m);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_col", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ClipMsgCol(IntPtr m);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_set_col", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ClipMsgSetCol(IntPtr m, int col);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_get_flag", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ClipMsgGetFlag(IntPtr m, int id);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_set_flag", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ClipMsgSetFlag(IntPtr m, int id, int value);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_get_int", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ClipMsgGetInt(IntPtr m, int id);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_set_int", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ClipMsgSetInt(IntPtr m, int id, int value);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_get_mouse_mod", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ClipMsgGetMouseMod(IntPtr m, int ctrl, int index);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_set_mouse_mod", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ClipMsgSetMouseMod(IntPtr m, int ctrl, int index, int value);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_get_color", CallingConvention = CallingConvention.Cdecl)]
    internal static extern uint ClipMsgGetColor(IntPtr m, int which);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_set_color", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ClipMsgSetColor(IntPtr m, int which, uint packed);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_prompt", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ClipMsgPrompt(IntPtr m, IntPtr buffer, int row, int col,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? text);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind);
    [DllImport(Lib, EntryPoint = "gmb_clipmsg_error_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_error_free(IntPtr p);

    internal static string ErrorText(int kind)
    {
        var p = p_error_text(kind);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_error_free(p); }
    }
}
