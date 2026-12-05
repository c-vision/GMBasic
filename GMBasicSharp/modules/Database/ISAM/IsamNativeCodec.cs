// FILE: Basic.ISAM.IsamNativeCodec
using System.Globalization;

namespace Basic.ISAM;

/// <summary>
/// Conversione valori CLR ↔ testo CSV del motore ISAM C e definizione dello schema nel
/// formato testuale del motore (<c>"Type|indici|campi"</c>).
///
/// Il contratto del testo è quello del motore C (vedi <c>native/gmb_db_c/src/isam/RecordMarshaller.c</c>):
/// stringhe quotate con <c>"</c> raddoppiato; numeri interi come interi; DOUBLE/SINGLE come
/// <c>%g</c> (6 cifre significative, come <c>gmb_csv_value</c> e <c>vm_val_csv</c>); BIT
/// <c>1</c>/<c>0</c>; DATE/DATETIME/TIME/TIMESPAN come <c>Ticks</c> (i64, come il marshaller
/// gestito); CURRENCY come decimale (il C lo scala ×10^4); JSON come testo.
///
/// Lato lettura il C restituisce già il testo canonico (<c>gmb_db_isam_read</c>: testi
/// trimmés, CURRENCY con 4 decimali, double con round-trip <c>%.15g/%.17g</c>), quindi qui
/// si converte solo verso il tipo CLR del campo UDT.
/// </summary>
internal static class IsamNativeCodec
{
    private static readonly CultureInfo Inv = CultureInfo.InvariantCulture;

    // ── valore CLR → testo per il CSV di INSERT/PUT ────────────────────────────

    internal static string ToCsv(object? value, DataType type)
    {
        if (value is null || value is DBNull) return "";
        switch (type)
        {
            case StringType:
            case JsonType:
                return Quote(Convert.ToString(value, Inv) ?? "");
            case BitType:
                return Convert.ToBoolean(value, Inv) ? "1" : "0";
            case DateType:
                return DateTicks(value).ToString(Inv);
            case DateTimeType:
                return DateTimeTicks(value).ToString(Inv);
            case TimeType:
                return value is TimeOnly t ? t.Ticks.ToString(Inv) : Convert.ToInt64(value, Inv).ToString(Inv);
            case TimeSpanType:
                return value is TimeSpan ts ? ts.Ticks.ToString(Inv) : Convert.ToInt64(value, Inv).ToString(Inv);
            case CurrencyType:
                return Convert.ToDecimal(value, Inv).ToString("0.####", Inv);
            case SingleType:
            case DoubleType:
                // Parità con gmb_csv_value/vm_val_csv (%g): il valore letto resta quello
                // scritto dalle altre gambe per gli stessi input.
                return Convert.ToDouble(value, Inv).ToString("G6", Inv);
            case ByteType:
            case SByteType:
            case IntegerType:
            case UIntegerType:
            case LongType:
            case ULongType:
            case QuadType:
            case UQuadType:
                return Convert.ToInt64(value, Inv).ToString(Inv);
            default:
                return Quote(Convert.ToString(value, Inv) ?? "");
        }
    }

    private static long DateTicks(object value) => value switch
    {
        DateOnly d => d.ToDateTime(TimeOnly.MinValue).Ticks,
        DateTime dt => dt.Date.Ticks,
        _ => Convert.ToInt64(value, Inv),
    };

    private static long DateTimeTicks(object value) => value switch
    {
        DateTime dt => dt.Ticks,
        DateOnly d => d.ToDateTime(TimeOnly.MinValue).Ticks,
        _ => Convert.ToInt64(value, Inv),
    };

    /// <summary>Stringa CSV: sempre quotata, con <c>"</c> raddoppiato (stessa regola di
    /// <c>gmb_csv_value</c>: i campi possono contenere virgole e virgolette).</summary>
    private static string Quote(string s) => "\"" + s.Replace("\"", "\"\"") + "\"";

    // ── testo letto dal motore C → valore CLR del campo UDT ────────────────────

    internal static object? FromText(string text, DataType type)
    {
        try
        {
            switch (type)
            {
                case StringType:
                case JsonType:
                    return text;
                case BitType:
                    return long.TryParse(text, NumberStyles.Integer, Inv, out var b) ? b != 0 : false;
                case ByteType:
                    return byte.TryParse(text, NumberStyles.Integer, Inv, out var u8) ? u8 : (byte)0;
                case SByteType:
                    return sbyte.TryParse(text, NumberStyles.Integer, Inv, out var i8) ? i8 : (sbyte)0;
                case IntegerType:
                    return short.TryParse(text, NumberStyles.Integer, Inv, out var i16) ? i16 : (short)0;
                case UIntegerType:
                    return ushort.TryParse(text, NumberStyles.Integer, Inv, out var u16) ? u16 : (ushort)0;
                case LongType:
                    return int.TryParse(text, NumberStyles.Integer, Inv, out var i32) ? i32 : 0;
                case ULongType:
                    return uint.TryParse(text, NumberStyles.Integer, Inv, out var u32) ? u32 : 0u;
                case QuadType:
                    return long.TryParse(text, NumberStyles.Integer, Inv, out var i64) ? i64 : 0L;
                case UQuadType:
                    return long.TryParse(text, NumberStyles.Integer, Inv, out var s64) ? unchecked((ulong)s64) : 0UL;
                case SingleType:
                    return float.TryParse(text, NumberStyles.Float, Inv, out var f) ? f : 0f;
                case DoubleType:
                    return double.TryParse(text, NumberStyles.Float, Inv, out var d) ? d : 0d;
                case CurrencyType:
                    return decimal.TryParse(text, NumberStyles.Float, Inv, out var m) ? m : 0m;
                case DateType:
                    return long.TryParse(text, NumberStyles.Integer, Inv, out var dtk)
                        ? DateOnly.FromDateTime(new DateTime(dtk)) : DateOnly.MinValue;
                case DateTimeType:
                    return long.TryParse(text, NumberStyles.Integer, Inv, out var dt2)
                        ? new DateTime(dt2) : DateTime.MinValue;
                case TimeType:
                    return long.TryParse(text, NumberStyles.Integer, Inv, out var tk)
                        ? new TimeOnly(tk) : TimeOnly.MinValue;
                case TimeSpanType:
                    return long.TryParse(text, NumberStyles.Integer, Inv, out var sk)
                        ? new TimeSpan(sk) : TimeSpan.Zero;
                default:
                    return text;
            }
        }
        catch
        {
            return text;
        }
    }

    // ── chiave di SEEK: valore CLR → testo che il motore C ri-encoda ───────────
    // gmb_db_isam_seek(h, testo) applica la STESSA codifica dell'insert (numeri come
    // double sortable, testi in UTF-8 maiuscolo): qui serve solo una rappresentazione
    // testuale che rilegga lo stesso valore (round-trip), NON la serializzazione byte.

    internal static string KeyText(object? value)
    {
        if (value is null) return "";
        return value switch
        {
            string s => s,
            bool b => b ? "1" : "0",
            byte or sbyte or short or ushort or int or uint or long or ulong
                => Convert.ToString(value, Inv) ?? "",
            float f => f.ToString("R", Inv),
            double d => d.ToString("R", Inv),
            decimal m => m.ToString(Inv),
            DateOnly d => d.ToDateTime(TimeOnly.MinValue).Ticks.ToString(Inv),
            DateTime dt => dt.Ticks.ToString(Inv),
            TimeOnly t => t.Ticks.ToString(Inv),
            TimeSpan ts => ts.Ticks.ToString(Inv),
            _ => Convert.ToString(value, Inv) ?? "",
        };
    }

    // ── schema: Config.IsamSchema → definizione testuale del motore C ──────────
    // Formato (gmb_isam.c isam_parse_schema): "<TypeName>|<indici>|<campo:codice:len,...>".
    // Il primo indice è la PRIMARY KEY, TUTTI gli altri sono indici secondari.

    internal static string SchemaDefinition(Config.IsamSchema schema)
    {
        var idx = new List<string>();
        if (!string.IsNullOrEmpty(schema.PrimaryKey.Name)) idx.Add(schema.PrimaryKey.Name);
        foreach (var sk in schema.SecondaryKeys)
            if (!string.IsNullOrEmpty(sk.Name) && !idx.Any(x => string.Equals(x, sk.Name, StringComparison.OrdinalIgnoreCase)))
                idx.Add(sk.Name);

        var fields = new System.Text.StringBuilder();
        for (var i = 0; i < schema.Fields.Count; i++)
        {
            var f = schema.Fields[i];
            var (code, len) = Code(f);
            if (i > 0) fields.Append(',');
            fields.Append(f.Name).Append(':').Append(code).Append(':').Append(len);
            if (f.Name.Contains(':') || f.Name.Contains('|'))

                throw new InvalidOperationException($"Nome campo ISAM non rappresentabile: '{f.Name}'");
        }

        var name = schema.TypeName ?? "Rec";
        if (name.Contains('|')) throw new InvalidOperationException($"TypeName ISAM non rappresentabile: '{name}'");
        return name + "|" + string.Join(",", idx) + "|" + fields;
    }

    /// <summary>Codice e lunghezza del campo nel formato del motore C. I codici estesi
    /// (Q/U/G/H/K/E/T/W/Z/X) sono stati aggiunti al parser C insieme a questa migrazione:
    /// prima ogni tipo non elencato collassava su 'N' (LongType, 4 byte) e troncava
    /// QUAD/ULONG/DATETIME/TIME/TIMESPAN/BYTE già in creazione schema.</summary>
    private static (char Code, int Len) Code(Config.IsamFieldSchema f) => f.DataType switch
    {
        StringType => ('C', f.Length > 0 ? f.Length : 64),
        JsonType => ('J', 8),
        DoubleType => ('F', 18),
        SingleType => ('S', 18),
        LongType => ('N', 18),
        IntegerType => ('H', 2),
        UIntegerType => ('K', 2),
        ULongType => ('G', 18),
        QuadType => ('Q', 18),
        UQuadType => ('U', 18),
        ByteType => ('Z', 1),
        SByteType => ('X', 1),
        BitType => ('L', 1),
        DateType => ('D', 8),
        DateTimeType => ('E', 8),
        TimeType => ('T', 8),
        TimeSpanType => ('W', 8),
        CurrencyType => ('Y', 16),
        _ => ('C', f.Length > 0 ? f.Length : 64),
    };
}
