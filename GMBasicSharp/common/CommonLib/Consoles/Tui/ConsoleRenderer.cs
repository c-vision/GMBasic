// FILE: CommonLib.Consoles.Tui.ConsoleRenderer.cs
// Facciata host: la costruzione del frame ANSI (SGR differenziale fg/bg, clipping, padding,
// pulizia righe) vive nel runtime C (`gmb_screen_render_ansi_frame` in `gmb_screen_buffer.c`,
// lib `gmb_screen`); qui restano selezione console attiva, IConsole.Put/Present e scrittura.
using System;
using System.Runtime.InteropServices;
using CommonLib.Screens;

namespace CommonLib.Consoles.Tui;

public static class ConsoleRenderer
{
    private const string Lib = "gmb_screen";

    static ConsoleRenderer()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(ConsoleRenderer).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_screen_render_ansi_frame_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr RenderAnsiFrameAllocNative(IntPtr buffer, int termW, int termH, out nuint outLen);

    [DllImport(Lib, EntryPoint = "gmb_screen_ansi_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void AnsiFreeNative(IntPtr p);
    [DllImport(Lib, EntryPoint = "gmb_screen_clamp_cursor_pos", CallingConvention = CallingConvention.Cdecl)]
    private static extern void ClampCursorPosNative(int x, int y, out int outX, out int outY);

    /// <summary>Frame ANSI completo per la Console diretta (home, righe, SGR, padding, reset).</summary>
    public static string RenderAnsiFrame(ScreenBuffer buf, int termW, int termH)
    {
        var p = RenderAnsiFrameAllocNative(buf.Handle, termW, termH, out _);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { AnsiFreeNative(p); }
    }

    public static void Write(ScreenBuffer buf)
    {
        /* I frame TUI sono INTERFACCIA, non output del programma: se lo stdout del processo è
         * REDIRETTO (file, pipe, harness) NON si scrivono sul canale dati. Stessa regola del
         * runtime C (`gmb_tui_console_out`: terminale → frame; altrimenti /dev/tty o niente). */
        if (ActiveConsoleIO.Console is null && Console.IsOutputRedirected) return;
        // Console attiva (Sdl/Standard/System): copia le celle nel buffer della console e
        // presenta — NIENTE ANSI su System.Console (la console non è fissa).
        if (ActiveConsoleIO.Console is { } con)
        {
            var cells = buf.CopyCellsClipped(con.BufferWidth, con.BufferHeight);
            if (cells.GetLength(0) > 0 && cells.GetLength(1) > 0)
            {
                try { con.Put(0, 0, cells); } catch { }
            }
            try { con.Present(); } catch { }
            return;
        }

        int termH; int termW;
        try { termH = Console.WindowHeight; termW = Console.WindowWidth; }
        catch { termH = -1; termW = -1; }
        if (termH <= 0) termH = buf.Height;
        if (termW <= 0) termW = buf.Width;
        var frame = RenderAnsiFrame(buf, termW, termH);
        try { if (frame.Length > 0) Console.Write(frame); } catch { }
    }

    /// <summary>
    /// Posiziona il cursore di sistema dopo un frame e lo mostra/nasconde secondo
    /// <paramref name="visible"/> (usato per le <see cref="IApp"/> che non disegnano
    /// il cursore a cella).
    /// </summary>
    public static void PositionCursor(int x, int y, bool visible)
    {
        if (ActiveConsoleIO.HasConsole)
        {
            ActiveConsoleIO.CursorVisible = visible;
            if (visible)
            {
                ClampCursorPosNative(x, y, out var cx, out var cy);
                ActiveConsoleIO.SetCursorPosition(cx, cy);
            }
            ActiveConsoleIO.Present();
            return;
        }
        try
        {
            if (!visible)
            {
                Console.Write(Ansi.CursorHide);
                return;
            }
            Console.Write(Ansi.CursorShow);
            ClampCursorPosNative(x, y, out var cx, out var cy);
            Console.SetCursorPosition(cx, cy);
        }
        catch { }
    }
}
