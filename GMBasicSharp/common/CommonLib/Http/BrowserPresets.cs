// FILE: CommonLib.Http.BrowserPresets.cs
// Preset di header browser: la tabella unica vive nel runtime C (gmb_network.c,
// gmb_net_preset_headers), usata sia dal client C sia da questo wrapper managed.

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace CommonLib.Http;

/// <summary>Preset di header realistici (nome + valore + ORDINE) per simulare un browser reale.</summary>
public static class BrowserPresets
{
    /// <summary>
    /// Restituisce la lista ordinata (nome, valore) di header per il preset indicato
    /// (case-insensitive: "chrome", "firefox", "safari"), o lista vuota se sconosciuto.
    /// </summary>
    public static IReadOnlyList<(string Name, string Value)> GetHeaders(string? preset)
    {
        if (string.IsNullOrWhiteSpace(preset)) return [];
        const int cap = 16;
        var names = new IntPtr[cap];
        var values = new IntPtr[cap];
        var n = HttpNative.PresetHeaders(preset.Trim(), names, values, cap);
        if (n <= 0) return [];
        var result = new List<(string Name, string Value)>(n);
        for (var i = 0; i < n; i++)
        {
            result.Add((Marshal.PtrToStringUTF8(names[i]) ?? "",
                        Marshal.PtrToStringUTF8(values[i]) ?? ""));
        }
        return result;
    }
}
