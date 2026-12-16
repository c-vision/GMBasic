// FILE: CommonLib.Consoles.Tui.ConsoleRenderer.cs
// Facciata host: la costruzione del frame ANSI (SGR differenziale fg/bg, clipping, padding,
// pulizia righe) vive nel runtime C (`gmb_screen_render_ansi_frame` in `gmb_screen_buffer.c`,
// lib `gmb_screen`); qui restano selezione console attiva, IConsole.Put/Present e scrittura.
using System;
using System.Runtime.InteropServices;
using System.Text;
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

    [DllImport(Lib, EntryPoint = "gmb_screen_render_ansi_frame", CallingConvention = CallingConvention.Cdecl)]
    private static extern nuint RenderAnsiFrameNative(IntPtr buffer, int termW, int termH, byte[] outBuf, nuint cap);

    /// <summary>Frame ANSI completo per la Console diretta (home, righe, SGR, padding, reset).</summary>
    public static string RenderAnsiFrame(ScreenBuffer buf, int termW, int termH)
    {
        var cap = Math.Max(4096, termW * Math.Max(1, termH) * 24 + 1024);
        for (var attempt = 0; attempt < 8; attempt++)
        {
            var outBuf = new byte[cap];
            var len = RenderAnsiFrameNative(buf.Handle, termW, termH, outBuf, (nuint)outBuf.Length);
            if (len > 0) return Encoding.UTF8.GetString(outBuf, 0, (int)len);
            cap *= 2;
        }
        return string.Empty;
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
            int cw = Math.Min(buf.Width, con.BufferWidth);
            int chh = Math.Min(buf.Height, con.BufferHeight);
            if (cw > 0 && chh > 0)
            {
                var cells = new ScreenCell[chh, cw];
                for (var y = 0; y < chh; y++)
                    for (var x = 0; x < cw; x++)
                        cells[y, x] = buf.Cells[y, x];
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
            if (visible) ActiveConsoleIO.SetCursorPosition(Math.Max(0, x), Math.Max(0, y));
            ActiveConsoleIO.Present();
            return;
        }
        try
        {
            if (!visible)
            {
                Console.Write("\x1b[?25l");
                return;
            }
            Console.Write("\x1b[?25h");
            Console.SetCursorPosition(Math.Max(0, x), Math.Max(0, y));
        }
        catch { }
    }
}
