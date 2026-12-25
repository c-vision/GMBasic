// FILE: CommonLib.Screens.PaletteManager.cs
// Registro palette condiviso: il catalogo (built-in, 21 named, custom) vive nel runtime C
// (`gmb_palette.c`, via PaletteNative). Qui restano API pubblica e converter JSON.

using System.Runtime.InteropServices;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace CommonLib.Screens;

/// <summary>Registro centralizzato e thread-safe delle palette di colori (runtime C).</summary>
public static class PaletteManager
{
    /// <summary>Registra una nuova palette (o aggiorna una esistente) nel registro globale.
    /// Validazione e registrazione in C; qui solo il mapping degli status nelle eccezioni host.</summary>
    public static void RegisterPalette(string name, byte[][] data)
    {
        var flat = data is null ? null : PaletteNative.FlattenRows(data);
        switch (SettingsLoaderNative.RegisterPaletteStatus(name, flat,
                    data?.Length ?? 0, data is not null ? 1 : 0))
        {
            case 1: throw new ArgumentNullException(nameof(name));
            case 2: throw new ArgumentException("Il nome della palette non può essere vuoto.", nameof(name));
            case 3: throw new ArgumentNullException(nameof(data));
            case 4: throw new InvalidOperationException($"Registrazione palette fallita: '{name}'");
        }
    }

    /// <summary>Recupera una palette dal registro per nome (case-insensitive).</summary>
    public static byte[][] GetPalette(string name)
    {
        if (PaletteNative.NameStatus(name) == 1) throw new ArgumentNullException(nameof(name));
        if (TryRead(name, out var palette)) return palette!;
        throw new KeyNotFoundException($"Nessuna palette con nome '{name}' è stata trovata nel registro.");
    }

    /// <summary>Tentativo di recupero palette senza eccezioni.</summary>
    public static bool TryGetPalette(string name, out byte[][]? palette)
    {
        if (PaletteNative.NameStatus(name) != 0) { palette = null; return false; }
        return TryRead(name, out palette);
    }

    private static bool TryRead(string name, out byte[][]? palette)
    {
        palette = null;
        var n = PaletteNative.Count(name);
        if (n < 0) return false;
        var flat = new byte[n * 3];
        if (n > 0) PaletteNative.Get(name, flat, n);
        var result = new byte[n][];
        for (var i = 0; i < n; i++)
            result[i] = [flat[i * 3], flat[i * 3 + 1], flat[i * 3 + 2]];
        palette = result;
        return true;
    }
}

/// <summary>
/// Converter JSON personalizzato per deserializzare la proprietà Palette di ScreenConfig.
/// Supporta due formati: nome di palette registrata (es. "VGA16") o array di byte inline.
/// In caso di errore, restituisce la palette Console come fallback silenzioso.
/// </summary>
public sealed class PaletteConverter : JsonConverter<byte[][]>
{
    private static byte[][] ResolveNamed(string? paletteName, out int status)
    {
        status = CommonLib.SettingsLoaderNative.ResolvePalette(paletteName, 0, null, 0,
            out var ptr, out var count);
        if (status < 0) throw new InvalidOperationException("PaletteConverter: risoluzione palette C fallita.");
        try
        {
            if (ptr == IntPtr.Zero || count <= 0) return [];
            var flat = new byte[count * 3];
            Marshal.Copy(ptr, flat, 0, flat.Length);
            var result = new byte[count][];
            for (var i = 0; i < count; i++)
                result[i] = [flat[i * 3], flat[i * 3 + 1], flat[i * 3 + 2]];
            return result;
        }
        finally { CommonLib.SettingsLoaderNative.Free(ptr); }
    }

    public override byte[][]? Read(ref Utf8JsonReader reader, Type typeToConvert, JsonSerializerOptions options)
    {
        if (reader.TokenType == JsonTokenType.String)
        {
            var paletteName = reader.GetString();
            var palette = ResolveNamed(paletteName, out var status);
            if (status == 3)
            {
                var warning = CommonLib.SettingsLoaderNative.PaletteConverterWarning(0, paletteName);
                if (!string.IsNullOrEmpty(warning)) Console.Error.WriteLine(warning);
            }
            return palette;
        }
        try
        {
            return JsonSerializer.Deserialize<byte[][]>(ref reader, options);
        }
        catch (JsonException)
        {
            var warning = CommonLib.SettingsLoaderNative.PaletteConverterWarning(1, null);
            if (!string.IsNullOrEmpty(warning)) Console.Error.WriteLine(warning);
            return PaletteManager.GetPalette("Console");
        }
    }

    public override void Write(Utf8JsonWriter writer, byte[][] value, JsonSerializerOptions options)
    {
        JsonSerializer.Serialize(writer, value, options);
    }
}
