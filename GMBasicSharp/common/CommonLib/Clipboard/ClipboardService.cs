// FILE: Basic.Runtime.Services.ClipboardService.cs
// ClipboardService di base: delega al buffer clipboard del runtime C condiviso
// (`gmb_clipboard_*`), la stessa sorgente delle gambe BASIC.

using System.Text;

namespace CommonLib.Clipboard;

/// <summary>ClipboardService di base (in-memory fallback sul runtime C condiviso).</summary>
public class ClipboardService : IClipboardService
{
    public string? GetText()
    {
        var buf = new byte[65536];
        var n = ClipboardNative.GetBuf(buf, buf.Length);
        return n <= 0 ? null : Encoding.UTF8.GetString(buf, 0, n);
    }

    public void SetText(string? text) => ClipboardNative.Set(text ?? string.Empty);

    public void Clear() => ClipboardNative.Clear();
}
