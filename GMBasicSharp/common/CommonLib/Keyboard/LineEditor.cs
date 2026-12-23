// FILE: CommonLib.Keyboard.LineEditor.cs
// Editor di riga gestito come handle sul buffer C condiviso (`gmb_line_edit_abi_*`):
// testo, cursore e operazioni di editing vivono in C; qui restano proprietario dell'handle
// e adapter stringa/char.
using System;
using System.Runtime.InteropServices;

namespace CommonLib.Keyboard;

internal sealed class LineEditor : IDisposable
{
    private IntPtr _h;

    internal LineEditor(string? initial = null)
    {
        _h = LineEditorNative.New();
        if (_h == IntPtr.Zero)
            throw new InvalidOperationException("LineEditor: allocazione C fallita.");
        LineEditorNative.SetText(_h, initial);
    }

    ~LineEditor() => Release();

    private void Release()
    {
        var h = _h;
        _h = IntPtr.Zero;
        if (h != IntPtr.Zero) LineEditorNative.Free(h);
    }

    internal string Text
    {
        get
        {
            if (_h == IntPtr.Zero) return string.Empty;
            var p = LineEditorNative.Text(_h);
            if (p == IntPtr.Zero) return string.Empty;
            try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
            finally { LineEditorNative.FreeStr(p); }
        }
    }

    internal int Cursor
    {
        get => _h == IntPtr.Zero ? 0 : LineEditorNative.Cursor(_h);
        set { if (_h != IntPtr.Zero) LineEditorNative.SetCursor(_h, value); }
    }

    internal int Length => _h == IntPtr.Zero ? 0 : LineEditorNative.Length(_h);

    internal void InsertChar(char ch)
    {
        if (_h != IntPtr.Zero) LineEditorNative.Insert(_h, ch);
    }

    internal int ApplyKey(ConsoleKey key)
        => _h == IntPtr.Zero ? 0 : LineEditorNative.ApplyKey(_h, (int)key);

    internal int HandleKey(ConsoleKey key, char keyChar)
        => _h == IntPtr.Zero ? LineEditorNative.KeyNone
            : LineEditorNative.HandleKey(_h, (int)key, keyChar);

    public void Dispose()
    {
        Release();
        GC.SuppressFinalize(this);
    }
}
