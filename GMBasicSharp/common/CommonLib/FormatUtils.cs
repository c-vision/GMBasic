// FILE: CommonLib.FormatUtils.cs
// API pubblica di FORMAT$ sul kernel C condiviso (`gmb_format.c` via FormatNative.cs):
// qui resta solo lo smistamento per tipo dei valori C# (bool/DateTime/DateOnly/TimeOnly/
// TimeSpan/numerici/stringa); maschere numeriche, token data/ora, sezioni e specificatori
// standard vivono nel runtime C (fonte unica delle 4 gambe).

using System.Globalization;

namespace CommonLib;

/// <summary>
/// Logica di business per FORMAT$. Delega la formattazione al runtime C condiviso
/// (`gmb_fmt_value`); qui solo il dispatch sul tipo del valore.
/// </summary>
public static class FormatUtils
{
    /// <summary>Formatta un valore qualsiasi secondo la sintassi BASIC.</summary>
    public static string FormatValue(object? value, string format)
    {
        if (string.IsNullOrEmpty(format))
            return value?.ToString() ?? string.Empty;

        switch (value)
        {
            case bool b:
                return FormatNative.Value(b ? 1.0 : 0.0, format, FormatNative.KindBool);

            case DateTime dt:
                return FormatNative.Value(dt.ToOADate(), format, FormatNative.KindDate);

            case DateOnly dateOnly:
                return FormatNative.Value(dateOnly.ToDateTime(TimeOnly.MinValue).ToOADate(),
                    format, FormatNative.KindDate);

            case TimeOnly timeOnly:
            {
                var ts = timeOnly.ToTimeSpan();
                return HasNumericTokens(format)
                    ? FormatNative.Value(ts.TotalDays, format, FormatNative.KindNum)
                    : FormatNative.Value(DateTime.Today.Add(ts).ToOADate(), format, FormatNative.KindDate);
            }

            case TimeSpan ts:
                return HasNumericTokens(format)
                    ? FormatNative.Value(ts.TotalDays, format, FormatNative.KindNum)
                    : FormatNative.Value(DateTime.Today.Add(ts).ToOADate(), format, FormatNative.KindDate);

            case string str:
                return FormatNative.Value(0.0, format, FormatNative.KindStr, str);
        }

        if (Numerics.IsNumeric(value))
        {
            var numValue = Convert.ToDouble(value, CultureInfo.InvariantCulture);
            return FormatNative.Value(numValue, format, FormatNative.KindNum);
        }

        return value?.ToString() ?? string.Empty;
    }

    private static bool HasNumericTokens(string format)
        => format.AsSpan().IndexOfAny('#', '0') >= 0;

    /// <summary>Vero se il formato contiene token di data/ora fuori da literal/escape.</summary>
    public static bool ContainsDateTimeTokens(string format)
        => FormatNative.ContainsDateTimeTokens(format);

    /// <summary>Vero se il formato è destinato a valori booleani (contiene ';').</summary>
    public static bool IsBooleanFormat(string format)
        => FormatNative.IsBooleanFormat(format);

    /// <summary>Formatta un numero secondo la maschera BASIC (runtime C).</summary>
    public static string FormatNumeric(double number, string format)
        => FormatNative.Value(number, format, FormatNative.KindNum);

    /// <summary>Formatta un numero con la maschera diretta (runtime C).</summary>
    public static string FormatNumericDirect(double number, string format)
        => FormatNative.Value(number, format, FormatNative.KindNum);

    /// <summary>Applica una maschera numerica (runtime C); il segno lo gestisce il chiamante.</summary>
    public static string FormatNumberWithMask(double number, string mask)
        => FormatNative.Value(Math.Abs(number), mask, FormatNative.KindNum);

    /// <summary>Formatta un numero in notazione scientifica secondo il pattern (runtime C).</summary>
    public static string FormatScientificDirect(double number, string format)
        => FormatNative.Value(number, format, FormatNative.KindNum);

    /// <summary>Formatta una data/ora secondo i token BASIC (nomi in cultura invariante).</summary>
    public static string FormatDateTime(DateTime dt, string format, CultureInfo culture)
        => FormatNative.Value(dt.ToOADate(), format, FormatNative.KindDate);

    /// <summary>Estrae il prossimo token di data/ora (sequenza di caratteri identici).</summary>
    public static string GetNextDateTimeToken(string format, int start)
        => FormatNative.NextDateTimeToken(format, start);

    /// <summary>Formatta un singolo token di data/ora (runtime C, cultura invariante).</summary>
    public static string FormatSingleDateTimeToken(DateTime dt, string token, CultureInfo culture)
        => FormatNative.Value(dt.ToOADate(), token, FormatNative.KindDate);

    /// <summary>Formatta un valore booleano secondo la sintassi "True;False".</summary>
    public static string FormatBoolean(object? value, string format)
    {
        var boolValue = value is not null && Convert.ToDouble(value, CultureInfo.InvariantCulture) != 0;
        return FormatNative.Value(boolValue ? 1.0 : 0.0, format, FormatNative.KindBool);
    }
}
