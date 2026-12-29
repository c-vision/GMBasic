// FILE: CommonLib.ConversionUtils.cs
// Conversioni BASIC VAL / CSTR$ / HEX$ / OCT$ / BIN$ e formattazione scalare PRINT/GFX:
// il calcolo vive nel runtime C condiviso (`gmb_conv_abi.c` sopra `gmb_parse_num`,
// `gmb_str_basic`, `gmb_str_hex/oct/bin`, `gmb_exp_upper`; DateTime via `gmb_format.c`).
// Qui restano l'API pubblica, il dispatch di tipo C# e la visita dei grafi .NET per
// AppendFormattedValue/AppendFormattedGfxValue (dove i tipi host decimal/float restano
// adattati in managed).

using System.Globalization;
using System.Text;

namespace CommonLib;

/// <summary>
/// Utility per conversioni tra tipi BASIC e stringhe numeriche.
/// </summary>
public static class ConversionUtils
{
    private static CultureInfo Inv => CultureInfo.InvariantCulture;

    /// <summary>Estrae un valore numerico dall'inizio di una stringa (VAL).</summary>
    public static double Val(string? source) => ConversionNative.Val(source);

    /// <summary>Converte un valore in stringa con formattazione BASIC (CSTR$).</summary>
    public static string CStr(object? value)
    {
        if (value is System.Collections.IDictionary errDict && errDict.Contains("__err__"))
        {
            var number = Convert.ToString(errDict["Number"], Inv) ?? string.Empty;
            var hasLine = errDict["LineNumber"] is { } el
                && Convert.ToDouble(el, Inv) > 0.0;
            var line = hasLine ? Convert.ToString(errDict["LineNumber"], Inv) ?? string.Empty : string.Empty;
            var desc = errDict["Description"]?.ToString() ?? string.Empty;
            return ConversionNative.CStrErr(number, line, hasLine, desc);
        }

        switch (value)
        {
            case float f:
                if (f == 0.0f) f = 0.0f;
                return ConversionNative.TextWrap(f.ToString(Inv), f, false);
            case double d:
                return ConversionNative.CStrDouble(d);
            case decimal dec:
                return ConversionNative.TextWrap(dec.ToString(Inv), (double)dec, false);
            case bool b:
                return ConversionNative.BoolText(b);
            case string s:
                return s;
            case sbyte or short or int or long:
                return ConversionNative.CStrInt(Convert.ToInt64(value, Inv));
            case byte or ushort or uint or ulong:
                return ConversionNative.CStrUlong(Convert.ToUInt64(value, Inv));
        }

        var result = value?.ToString() ?? string.Empty;
        if (value is IConvertible && !value.GetType().IsEnum)
        {
            try { return ConversionNative.TextWrap(result, Convert.ToDouble(value, Inv), false); }
            catch { /* non numerico: nessuno spazio */ }
        }
        return result;
    }

    /// <summary>Converte un intero in stringa esadecimale (HEX$).</summary>
    public static string Hex(long value) => ConversionNative.Hex(value);

    /// <summary>Converte un intero in stringa ottale (OCT$).</summary>
    public static string Oct(long value) => ConversionNative.Oct(value);

    /// <summary>Converte un intero in stringa binaria (BIN$).</summary>
    public static string Bin(long value) => ConversionNative.Bin(value);

    /// <summary>Converte un argomento generico in un intero Int32.</summary>
    public static int ToInteger(object? arg) => Convert.ToInt32(arg);

    /// <summary>Adatta una stringa a una lunghezza fissa, troncandola o aggiungendo spazi.</summary>
    public static string PadOrTruncate(string value, int length)
    {
        var result = StringUtilsNative.PadOrTruncate(value, length, out var status);
        if (status != 0) throw new ArgumentOutOfRangeException(nameof(length));
        return result;
    }

    /// <summary>Formatta un valore per output BASIC appendendolo a uno StringBuilder.</summary>
    public static void AppendFormattedValue(StringBuilder sb, object? value)
    {
        switch (value)
        {
            case string s: sb.Append(s); break;
            case float f: sb.Append(ConversionNative.FmtPrint(f, isSingle: true)); break;
            case double d: sb.Append(ConversionNative.FmtPrint(d, isSingle: false)); break;
            case decimal dec:
                sb.Append(ConversionNative.TextWrap(dec.ToString("G", Inv), (double)dec, true));
                break;
            case bool b: sb.Append(ConversionNative.BoolText(b)); break;
            case char ch: sb.Append(ch); break;
            case sbyte or short or int or long:
                sb.Append(ConversionNative.FmtPrintInt(Convert.ToInt64(value, Inv)));
                break;
            case byte or ushort or uint or ulong:
                sb.Append(ConversionNative.FmtPrintUlong(Convert.ToUInt64(value, Inv)));
                break;
            case Array arr:
                sb.Append(ConversionNative.Delimiter(0));
                for (var i = 0; i < arr.Length; i++)
                {
                    if (i > 0) sb.Append(ConversionNative.Delimiter(4));
                    AppendFormattedValue(sb, arr.GetValue(i));
                }
                sb.Append(ConversionNative.Delimiter(1));
                break;
            case System.Collections.IDictionary dict:
                sb.Append(ConversionNative.Delimiter(2));
                var first = true;
                foreach (System.Collections.DictionaryEntry de in dict)
                {
                    if (!first) sb.Append(ConversionNative.Delimiter(4));
                    first = false;
                    AppendFormattedValue(sb, de.Key);
                    sb.Append(ConversionNative.Delimiter(5));
                    AppendFormattedValue(sb, de.Value);
                }
                sb.Append(ConversionNative.Delimiter(3));
                break;
            case System.Collections.IEnumerable enumerable:
                sb.Append(ConversionNative.Delimiter(0));
                var firstItem = true;
                foreach (var item in enumerable)
                {
                    if (!firstItem) sb.Append(ConversionNative.Delimiter(4));
                    firstItem = false;
                    AppendFormattedValue(sb, item);
                }
                sb.Append(ConversionNative.Delimiter(1));
                break;
            case IConvertible conv:
                if (conv is DateTime) { sb.Append(conv.ToString()); break; }
                sb.Append(ConversionNative.TextWrap(conv.ToString(Inv),
                    Convert.ToDouble(conv, Inv), true));
                break;
            default:
                if (value is not null) sb.Append(value);
                break;
        }
    }

    /// <summary>Formatta un valore per output grafico appendendolo a uno StringBuilder.</summary>
    public static void AppendFormattedGfxValue(StringBuilder sb, object? value)
    {
        switch (value)
        {
            case string s: sb.Append(s); break;
            case float f: sb.Append(ConversionNative.FmtGfx(f, isSingle: true)); break;
            case double d: sb.Append(ConversionNative.FmtGfx(d, isSingle: false)); break;
            case decimal dec: sb.Append(dec.ToString("G", Inv)); break;
            case bool b: sb.Append(ConversionNative.BoolText(b)); break;
            case DateTime dt:
                sb.Append(FormatNative.Value(dt.ToOADate(), "yyyy-MM-dd HH:mm:ss", FormatNative.KindDate));
                break;
            case DateOnly dateOnly:
                sb.Append(FormatNative.DateYmd(dateOnly.Year, dateOnly.Month, dateOnly.Day, "yyyy-MM-dd"));
                break;
            case TimeOnly timeOnly:
                sb.Append(FormatNative.TimeValue(timeOnly.ToTimeSpan().TotalDays, "HH:mm:ss"));
                break;
            case TimeSpan ts: sb.Append(ts.ToString()); break;
            case IConvertible conv: sb.Append(conv.ToString(Inv)); break;
            default:
                if (value is not null) sb.Append(value);
                break;
        }
    }
}
