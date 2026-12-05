// FILE: Basic.Databases.Speed.SpeedRecordJson
// ReSharper disable once CheckNamespace

/* Formato UNICO dei record SPEED: JSON per nome campo.
 *
 * PERCHÉ. Il motore C (`gmb_db_speed_*`) è l'unica implementazione a runtime dal
 * 2026-12-01, ma i record erano scritti in due formati: JSON da VM/C e C99Native
 * (e dal PCodeVM, che lo faceva già) e BINARIO a schema fisso da IL/PCode
 * (`SpeedMarshaller`, `[len32][bytes]` per campo). Due formati = due database
 * incompatibili sullo stesso percorso e, dal lato C, filtri e query costretti a
 * indovinare il formato.
 *
 * Qui il formato è uno: JSON `{"Campo":valore,...}` nell'ordine dello schema.
 * `ToBytes` scrive, `FromBytes` legge; la variante tipizzata riporta i valori ai
 * tipi CLR che gli struct UDT si aspettano (`long` per LONG, `decimal` per
 * CURRENCY, `bool` per BIT, …), come faceva `SpeedMarshaller.FromBytes`.
 *
 * È pubblico perché lo usano sia il driver RDD (assembly Database) sia il
 * PCodeVM (assembly common): una sola implementazione (§0bis).
 */
using System.Collections;
using System.Globalization;
using System.Text;
using System.Text.Json;

namespace Basic.Databases.Speed;

/// <summary>Serializzazione dei record SPEED: JSON per nome campo, un solo formato.</summary>
public static class SpeedRecordJson
{
    // ========================================================================
    // Scrittura
    // ========================================================================

    /// <summary>
    /// Serializza i campi nell'ordine dello <paramref name="schema"/> (se presente) e
    /// nell'ordine del dizionario altrimenti.
    /// </summary>
    public static byte[] ToBytes(IReadOnlyDictionary<string, object?> fields, Config.SpeedSchema? schema = null)
    {
        var sb = new StringBuilder(128);
        sb.Append('{');
        var first = true;
        if (schema is not null)
        {
            foreach (var field in schema.Fields)
            {
                if (!fields.TryGetValue(field.Name, out var value)) continue;
                AppendPair(sb, ref first, field.Name, value);
            }
            // Campi presenti nel dizionario ma non nello schema (es. `__key__`): restano.
            foreach (var kv in fields)
                if (!schema.Fields.Any(f => f.Name.Equals(kv.Key, StringComparison.OrdinalIgnoreCase)))
                    AppendPair(sb, ref first, kv.Key, kv.Value);
        }
        else
        {
            foreach (var kv in fields) AppendPair(sb, ref first, kv.Key, kv.Value);
        }
        sb.Append('}');
        return Encoding.UTF8.GetBytes(sb.ToString());
    }

    private static void AppendPair(StringBuilder sb, ref bool first, string name, object? value)
    {
        if (!first) sb.Append(',');
        first = false;
        sb.Append(JsonSerializer.Serialize(name)).Append(':').Append(ValueText(value));
    }

    /// <summary>Valore → testo JSON (numeri invarianti, date ISO, bool nudo, null nudo).</summary>
    private static string ValueText(object? value) => value switch
    {
        null => "null",
        bool b => b ? "true" : "false",
        string s => JsonSerializer.Serialize(s),
        char c => JsonSerializer.Serialize(c.ToString()),
        DateOnly d => "\"" + d.ToString("yyyy-MM-dd", CultureInfo.InvariantCulture) + "\"",
        DateTime dt => "\"" + dt.ToString("yyyy-MM-ddTHH:mm:ss", CultureInfo.InvariantCulture) + "\"",
        TimeSpan ts => "\"" + ts.ToString("c", CultureInfo.InvariantCulture) + "\"",
        decimal m => m.ToString(CultureInfo.InvariantCulture),
        double d => d.ToString("R", CultureInfo.InvariantCulture),
        float f => f.ToString("R", CultureInfo.InvariantCulture),
        sbyte or byte or short or ushort or int or uint or long or ulong =>
            Convert.ToString(value, CultureInfo.InvariantCulture) ?? "0",
        JsonElement el => el.GetRawText(),
        _ => JsonSerializer.Serialize(value.ToString()),
    };

    // ========================================================================
    // Lettura
    // ========================================================================

    /// <summary>
    /// Deserializza un record JSON lasciando i numeri come <c>double</c> (comportamento
    /// storico del PCodeVM: i confronti filtro/query lavorano su double) e le stringhe
    /// senza il padding dei campi a lunghezza fissa.
    /// </summary>
    public static Dictionary<string, object?> FromBytes(byte[] bytes)
    {
        var result = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
        try
        {
            using var doc = JsonDocument.Parse(Encoding.UTF8.GetString(bytes));
            if (doc.RootElement.ValueKind != JsonValueKind.Object) return result;
            foreach (var prop in doc.RootElement.EnumerateObject())
                result[prop.Name] = Unwrap(prop.Value);
        }
        catch (JsonException) { result["__raw__"] = bytes; }
        return result;
    }

    /// <summary>
    /// Deserializza un record JSON riportando ogni campo al tipo CLR dello schema
    /// (quello che gli struct UDT si aspettano: `long` per LONG, `decimal` per CURRENCY,
    /// `bool` per BIT, `DateOnly` per DATE, …). I campi assenti restano null.
    /// </summary>
    public static Dictionary<string, object?> FromBytes(byte[] bytes, Config.SpeedSchema schema)
    {
        var raw = FromBytes(bytes);
        var result = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
        foreach (var field in schema.Fields)
        {
            raw.TryGetValue(field.Name, out var value);
            result[field.Name] = Coerce(value, field.DataType);
        }
        return result;
    }

    /// <summary>Converte un valore JSON srotolato nel tipo CLR del campo.</summary>
    public static object? Coerce(object? value, DataType type)
    {
        if (value is null) return null;
        try
        {
            return type switch
            {
                StringType => value is string s ? s : Text(value),
                JsonType => value is string js ? js : JsonSerializer.Serialize(value),
                BitType => value is bool b ? b : Convert.ToBoolean(value, CultureInfo.InvariantCulture),
                ByteType => Convert.ToByte(Number(value)),
                SByteType => Convert.ToSByte(Number(value)),
                IntegerType => Convert.ToInt16(Number(value)),
                UIntegerType => Convert.ToUInt16(Number(value)),
                LongType => Convert.ToInt64(Number(value)),
                ULongType => Convert.ToUInt64(Number(value)),
                QuadType => Convert.ToInt64(Number(value)),
                UQuadType => Convert.ToUInt64(Number(value)),
                SingleType => Convert.ToSingle(Number(value)),
                DoubleType => Convert.ToDouble(Number(value)),
                CurrencyType => ToDecimal(value),
                DateType => value is DateOnly d ? d : DateOnly.Parse(Text(value), CultureInfo.InvariantCulture),
                DateTimeType => value is DateTime dt ? dt : DateTime.Parse(Text(value), CultureInfo.InvariantCulture),
                TimeSpanType => value is TimeSpan ts ? ts : TimeSpan.Parse(Text(value), CultureInfo.InvariantCulture),
                _ => value,
            };
        }
        catch (Exception) { return null; }
    }

    private static decimal ToDecimal(object value) => value switch
    {
        decimal m => m,
        // decimal dal testo: evita la perdita di precisione del passaggio via double.
        string s when decimal.TryParse(s, NumberStyles.Any, CultureInfo.InvariantCulture, out var dm) => dm,
        _ => Convert.ToDecimal(Number(value), CultureInfo.InvariantCulture),
    };

    private static double Number(object value) => value switch
    {
        double d => d,
        decimal m => (double)m,
        bool b => b ? 1 : 0,
        string s => double.TryParse(s, NumberStyles.Any, CultureInfo.InvariantCulture, out var p) ? p : 0,
        _ => Convert.ToDouble(value, CultureInfo.InvariantCulture),
    };

    private static string Text(object value) => value switch
    {
        string s => s,
        bool b => b ? "TRUE" : "FALSE",
        double d => d.ToString("R", CultureInfo.InvariantCulture),
        _ => Convert.ToString(value, CultureInfo.InvariantCulture) ?? "",
    };

    /// <summary>Valore JSON → oggetto CLR "grezzo" (numero = double, stringa = trimmata).</summary>
    public static object? FromJsonElement(JsonElement el) => Unwrap(el);

    private static object? Unwrap(JsonElement el)
    {
        switch (el.ValueKind)
        {
            // TrimEnd come RecordMarshaller (DBF/ISAM): i campi STRING*N arrivano già
            // riempiti di spazi dall'assegnazione BASIC, e un confronto contro un
            // letterale non riempito fallirebbe sempre senza normalizzare il padding.
            case JsonValueKind.String: return el.GetString()?.TrimEnd('\0', ' ');
            case JsonValueKind.Number: return el.GetDouble();
            case JsonValueKind.True: return true;
            case JsonValueKind.False: return false;
            case JsonValueKind.Null or JsonValueKind.Undefined: return null;
            case JsonValueKind.Object:
            {
                var d = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
                foreach (var p in el.EnumerateObject()) d[p.Name] = Unwrap(p.Value);
                return d;
            }
            case JsonValueKind.Array:
            {
                var list = new List<object?>();
                foreach (var item in el.EnumerateArray()) list.Add(Unwrap(item));
                return list;
            }
            default: return null;
        }
    }

    // ========================================================================
    // Chiavi (ordine della tabella)
    // ========================================================================

    /// <summary>
    /// Byte della chiave di un record SPEED: i numeri diventano una codifica
    /// order-preserving (big-endian con inversione per i negativi), il resto UTF-8.
    /// </summary>
    public static byte[] KeyBytes(object? value)
    {
        switch (value)
        {
            case null: return Array.Empty<byte>();
            case string s: return Encoding.UTF8.GetBytes(s);
            case bool b: return Encoding.UTF8.GetBytes(b ? "1" : "0");
            case sbyte or byte or short or ushort or int or uint or long or ulong or float or double or decimal:
                return SortableDouble(Convert.ToDouble(value, CultureInfo.InvariantCulture));
            default: return Encoding.UTF8.GetBytes(value.ToString() ?? "");
        }
    }

    /// <summary>
    /// Codifica order-preserving di un double: i byte little-endian di
    /// <see cref="BitConverter.GetBytes(double)"/> non conservano l'ordine numerico sotto
    /// confronto lessicografico, serve big-endian con inversione dei bit di segno.
    /// </summary>
    public static byte[] SortableDouble(double value)
    {
        var bits = BitConverter.DoubleToInt64Bits(value);
        bits = bits >= 0 ? bits ^ long.MinValue : ~bits;
        var bytes = BitConverter.GetBytes(bits);
        if (BitConverter.IsLittleEndian) Array.Reverse(bytes);
        return bytes;
    }

    /// <summary>Converte un dizionario generico (record letterale/istanza) in un dizionario indicizzato per nome.</summary>
    public static Dictionary<string, object?> FromDictionary(IDictionary? dict)
    {
        var result = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
        if (dict is null) return result;
        // `dict.Keys`/indexer invece di `foreach (DictionaryEntry kv in dict)`: il dizionario
        // del runtime BASIC (`Basic.Dictionary`) espone un proprio `DictionaryEntry` e il cast
        // esplicito al tipo di sistema fallisce con InvalidCastException.
        foreach (var key in dict.Keys) result[key?.ToString() ?? ""] = dict[key];
        return result;
    }
}
