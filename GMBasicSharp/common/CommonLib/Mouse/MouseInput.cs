// FILE: CommonLib.Mouse.MouseInput.cs
// Wrapper C-backed del kernel mouse condiviso (`gmb_mouse_input.c` in `gmb_runtime_core`):
// stato, parser SGR, coda, limiti e sequenze ANSI vivono nel runtime C (§0bis). Resta qui
// solo il thread di trasporto che legge stdin e alimenta `gmb_mouse_input_process`; il
// lock serializza le chiamate al kernel (il vecchio ConcurrentQueue era thread-safe).

using System;
using System.Threading;

namespace CommonLib;

public static class MouseInput
{
    private static readonly object Gate = new();

    public static int LastX { get { lock (Gate) return MouseNative.LastX(); } }
    public static int LastY { get { lock (Gate) return MouseNative.LastY(); } }
    public static int LastButtons { get { lock (Gate) return MouseNative.LastButtons(); } }
    public static int LastScrollDelta { get { lock (Gate) return MouseNative.LastScrollDelta(); } }
    public static bool Enabled { get { lock (Gate) return MouseNative.Enabled() != 0; } }
    public static bool HasMoved { get { lock (Gate) return MouseNative.HasMoved() != 0; } }

    public static void Enable()
    {
        lock (Gate)
        {
            if (MouseNative.Enabled() != 0) return;
            MouseNative.Enable();
        }
        StartBackgroundReader();
    }

    public static void Disable()
    {
        lock (Gate)
        {
            if (MouseNative.Enabled() == 0) return;
            MouseNative.Disable();
        }
        StopBackgroundReader();
    }

    private static Thread? _readerThread;
    private static CancellationTokenSource? _cts;

    private static void StartBackgroundReader()
    {
        _cts = new CancellationTokenSource();
        _readerThread = new Thread(() => ReaderLoop(_cts.Token))
        {
            IsBackground = true,
            Name = "MouseInputReader"
        };
        _readerThread.Start();
    }

    private static void StopBackgroundReader()
    {
        _cts?.Cancel();
        _readerThread?.Join(500);
        _cts?.Dispose();
        _cts = null;
        _readerThread = null;
    }

    private static void ReaderLoop(CancellationToken ct)
    {
        var stdin = Console.OpenStandardInput();
        var buf = new byte[64];
        while (!ct.IsCancellationRequested)
        {
            try
            {
                int read = stdin.Read(buf, 0, buf.Length);
                if (read > 0)
                    ProcessInput(buf, read);
            }
            catch (OperationCanceledException)
            {
                break;
            }
            catch
            {
                Thread.Sleep(10);
            }
        }
    }

    private static void ProcessInput(byte[] buffer, int count)
    {
        lock (Gate) MouseNative.Process(buffer, count);
    }

    public static void PumpEvents()
    {
        lock (Gate) MouseNative.Pump();
    }

    // --- Polimorfici (funzionano anche in TUI, senza SDL): kernel C condiviso ---

    public static void Show() { lock (Gate) MouseNative.Show(); }
    public static void Hide() { lock (Gate) MouseNative.Hide(); }

    public static void SetPosition(int x, int y)
    {
        lock (Gate) MouseNative.SetPosition(x, y);
    }

    public static void Limit(int x1, int y1, int x2, int y2)
    {
        lock (Gate) MouseNative.Limit(x1, y1, x2, y2);
    }

    public static void Unlimit()
    {
        lock (Gate) MouseNative.Unlimit();
    }

    public static void SetCursor(int cursorId)
    {
        lock (Gate) MouseNative.SetCursor(cursorId);
    }
}
