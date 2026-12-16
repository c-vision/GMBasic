// FILE: CommonLib.FormatUtils.cs

using System.Collections.Generic;
using System.Globalization;
using System.Text;
using System.Text.RegularExpressions;

/* 
 * FormatUtils.cs: logica di business pura per la funzione FORMAT$ (formattazione numerica, data/ora, booleana)
 * 
 * FUNZIONI:
 * - FormatValue(value, format): formatta un valore secondo la sintassi BASIC
 * - ContainsDateTimeTokens(format): verifica se il formato contiene token di data/ora
 * - IsBooleanFormat(format): verifica se il formato è per valori booleani
 * - FormatNumeric(number, format): smista la formattazione numerica
 * - FormatNumericDirect(number, format): formatta un numero non scientifico
 * - FormatNumberWithMask(number, mask): applica una maschera numerica
 * - FormatScientificDirect(number, format): formatta in notazione scientifica
 * - FormatDateTime(dt, format, culture): formatta una data/ora
 * - GetNextDateTimeToken(format, start): estrae il prossimo token di data/ora
 * - FormatSingleDateTimeToken(dt, token, culture): formatta un singolo token di data/ora
 * - FormatBoolean(value, format): formatta un valore booleano
 */

namespace CommonLib;

/// <summary>
/// Logica di business pura per la funzione FORMAT$. Contiene metodi statici
/// per la formattazione di valori numerici, data/ora e booleani secondo la sintassi BASIC.
/// </summary>
public static class FormatUtils
{
    private static readonly CultureInfo DefaultCulture = CultureInfo.InvariantCulture;

    /// <summary>Cultura per i NOMI di giorni/mesi in FORMAT: invariante, cosi' l'output non dipende dalla macchina ed e'
    /// identico al runtime C (VM/C, C99Native) che non ha tabelle di locale.</summary>
    private static readonly CultureInfo DateNamesCulture = CultureInfo.InvariantCulture;

    /// <summary>
    /// Logica di business pura per formattare un valore qualsiasi secondo la sintassi BASIC.
    /// Smista la formattazione al gestore appropriato in base al tipo e al formato.
    /// </summary>
    public static string FormatValue(object? value, string format)
    {
        if (string.IsNullOrEmpty(format))
            return value?.ToString() ?? string.Empty;

        if (value is bool || (IsBooleanFormat(format) && !IsNumericSectionFormat(format)))
            return FormatBoolean(value, format);
            
        var hasNumericTokens = format.Any(c => "#0".Contains(c));   // come gmb_format.c: solo # e 0 rendono il formato numerico

        /* Data/ora: se la maschera è NUMERICA ('#'/'0') il valore si formatta come SERIALE,
         * come le gambe C (gmb_format: il ramo "custom numeric" precede i token data/ora).
         * Prima un DateTime prendeva SEMPRE il ramo data → `FORMAT(d, "0.000000")` dava
         * "0.000000" su IL mentre PCode/VM-C/C99 davano "46024.000000" (bug aperto
         * 2026-11-01, vedi Bugs/(open) - Variabile-Con-Suffisso-E-Precisione-SINGLE §3). */
        if (value is DateTime dt)
            return hasNumericTokens
                ? FormatNumeric(dt.ToOADate(), format)
                : FormatDateTime(dt, format, DateNamesCulture);
        if (value is DateOnly dateOnly)
        {
            var oaDate = dateOnly.ToDateTime(TimeOnly.MinValue).ToOADate();
            return hasNumericTokens
                ? FormatNumeric(oaDate, format)
                : FormatDateTime(dateOnly.ToDateTime(TimeOnly.MinValue), format, DateNamesCulture);
        }
        if (value is TimeOnly timeOnly)
            // TIME = frazione di giornata (0.xxx), come gmb_dt_timeserial delle gambe C.
            return hasNumericTokens
                ? FormatNumeric(timeOnly.ToTimeSpan().TotalDays, format)
                : FormatDateTime(DateTime.Today.Add(timeOnly.ToTimeSpan()), format, DateNamesCulture);
        if (value is TimeSpan ts)
            return hasNumericTokens
                ? FormatNumeric(ts.TotalDays, format)
                : FormatDateTime(DateTime.Today.Add(ts), format, DateNamesCulture);

        if (global::CommonLib.Numerics.IsNumeric(value))
        {
            var numValue = Convert.ToDouble(value, CultureInfo.InvariantCulture);

            if (!hasNumericTokens && ContainsDateTimeTokens(format))
            {
                if (numValue is >= -657434.0 and <= 2958465.99999999)
                {
                    try {
                        var oleDate = DateTime.FromOADate(numValue);
                        return FormatDateTime(oleDate, format, DateNamesCulture);
                    } catch { /* Fallback a formattazione numerica */ }
                }
            }
            return FormatNumeric(numValue, format);
        }

        if (value is string str)
        {
            if (ContainsDateTimeTokens(format) && DateTime.TryParse(str, CultureInfo.InvariantCulture, DateTimeStyles.None, out var parsedDate))
                return FormatDateTime(parsedDate, format, DateNamesCulture);
        }

        return value?.ToString() ?? string.Empty;
    }
    
    /// <summary>
    /// Determina se il formato contiene token di data/ora (es. d, m, y, h) al di fuori di stringhe letterali.
    /// </summary>
    public static bool ContainsDateTimeTokens(string format)
    {
        var inLiteral = false;
        var quoteChar = '\0';
        for (var i = 0; i < format.Length; i++)
        {
            var c = format[i];
            if (c == '\\') { i++; continue; }
            if (!inLiteral && c is '\'' or '"') { inLiteral = true; quoteChar = c; continue; }
            if (inLiteral) {
                if (c == quoteChar) {
                    if (i + 1 < format.Length && format[i + 1] == quoteChar) i++; else inLiteral = false;
                }
                continue;
            }
            if ("yMdHhmnst".Contains(c)) return true;   // token case-sensitive (M=mese, m=minuti), come gmb_format.c
        }
        return false;
    }

    /// <summary>
    /// Verifica se il formato è destinato a valori booleani.
    /// </summary>
    public static bool IsBooleanFormat(string format) => format.Contains(';');

    /// <summary>
    /// Smista la formattazione numerica: percentuale, scientifica o standard.
    /// </summary>
    public static string FormatNumeric(double number, string format)
    {
        /* Sezioni ';' di un formato custom NUMERICO (positiva;negativa;zero), .NET:
         * la POSITIVA/lo ZERO si applicano al valore così com'è, la NEGATIVA al valore
         * ASSOLUTO (il '-' non è automatico: "#,##0.00;(#,##0.00)" su -1.5 → "(1.50)";
         * "0.00;0.00" su -1.5 → "1.50"). Una sezione senza placeholder numerici è testo
         * letterale ("Yes;No", o la 3ª "*;*;ZERO"). Canone: gmb_format.c (stessa scelta e
         * stesso valore assoluto per la sezione negativa). */
        if (format.IndexOf(';') >= 0)
        {
            var secs = SplitSections(format);
            var idx = number > 0 ? 0
                    : number < 0 ? (secs.Count >= 2 ? 1 : 0)
                    : (secs.Count >= 3 ? 2 : 0);
            var sec = secs[idx];
            if (!HasNumericMask(sec)) return PlainFormatText(sec);
            var v = (number < 0 && idx == 1) ? Math.Abs(number) : number;
            return FormatNumeric(v, sec);
        }

        if (format.Contains('%'))
        {
            var percentValue = number * 100;
            var numFormat = format.Replace("%", "");
            return FormatNumeric(percentValue, numFormat) + "%";
        }

        /* SPECIFICATORE STANDARD (`N`,`C`,`E`,`G`,`P`,`F`,`D`,`X` con precisione opzionale):
         * una LETTERA seguita SOLO da cifre. Replica FEDELE di `gmb_fmt_standard`
         * (gmb_format.c) — le 4 gambe devono coincidere (canone: runtime C come unica
         * fonte, AGENTS §0bis). Vedi Bugs/(open) - FORMAT-Specificatori-Standard-Divergenti.
         * DEVE precedere il ramo custom: `N0`/`F0`/`P0` contengono la cifra `0` e senza
         * questo ramo finivano in FormatNumericDirect come letterale ("N0"). */
        if (IsStandardNumericSpec(format))
            return FormatStandardSpec(number, format);

        if (format.Contains("E+", StringComparison.OrdinalIgnoreCase) || format.Contains("E-", StringComparison.OrdinalIgnoreCase))
            return FormatScientificDirect(number, format);

        return FormatNumericDirect(number, format);
    }

    /// <summary>Vero per uno specificatore standard a una lettera (<c>N C E G P F D X</c>,
    /// maiuscole o minuscole) con precisione numerica opzionale. Forma accettata da .NET
    /// come specificatore standard, mai come formato custom. Mirror di
    /// <c>gmb_fmt_is_standard_spec</c> in gmb_format.c.</summary>
    private static bool IsStandardNumericSpec(string format)
    {
        if (string.IsNullOrEmpty(format)) return false;
        if (!"NnCcEeGgPpFfDdXx".Contains(format[0])) return false;
        for (var i = 1; i < format.Length; i++)
            if (!char.IsDigit(format[i])) return false;
        return true;
    }

    /// <summary>Replica fedele di <c>gmb_fmt_standard</c> (gmb_format.c): specificatori
    /// standard .NET con la semantica del runtime C (fonte unica condivisa dalle 4 gambe).
    /// G=glibc %g, F=%f (default 2), N=half-away + separatore migliaia, E=%E 2 cifre
    /// esponente (default 6), D=intero zero-pad, X=hex zero-pad, C="$"+fixed (default 2),
    /// P=fixed su value*100 + "%" (default 2). Arrotondamento half-away (gmb_fmt_round).</summary>
    private static string FormatStandardSpec(double value, string format)
    {
        var spec = format[0];
        var dec = -1;
        if (format.Length > 1) dec = int.Parse(format[1..], CultureInfo.InvariantCulture);
        switch (spec)
        {
            case 'G':
            case 'g':
                return CPrintfGeneral(value, dec);
            case 'F':
            case 'f':
                if (dec < 0) dec = 2;
                return CPrintfFixed(value, dec);
            case 'N':
            case 'n':
            {
                if (dec < 0) dec = 2;
                var r = HalfAwayRound(value, dec);
                var ip = (long)Math.Floor(Math.Abs(r));
                var ipb = GroupThousandsInt(ip.ToString(CultureInfo.InvariantCulture));
                var dp = Math.Abs(r) - Math.Floor(Math.Abs(r));
                var frac = (long)Math.Round(dp * Math.Pow(10.0, dec), MidpointRounding.AwayFromZero);
                var pow = (long)Math.Pow(10.0, dec);
                if (frac >= pow) { ip++; frac = 0; ipb = GroupThousandsInt(ip.ToString(CultureInfo.InvariantCulture)); }
                var sign = r < 0 ? "-" : "";
                return dec > 0
                    ? $"{sign}{ipb}.{frac.ToString(CultureInfo.InvariantCulture).PadLeft(dec, '0')}"
                    : $"{sign}{ipb}";
            }
            case 'E':
            case 'e':
                if (dec < 0) dec = 6;
                return CPrintfExponent(value, dec, spec);
            case 'D':
            case 'd':
            {
                var iv = (long)value;
                var neg = iv < 0;
                var s = Math.Abs(iv).ToString(CultureInfo.InvariantCulture);
                if (dec >= 0) s = s.PadLeft(dec, '0');
                return neg ? "-" + s : s;
            }
            case 'X':
            case 'x':
            {
                var s = ((long)value).ToString(spec == 'X' ? "X" : "x", CultureInfo.InvariantCulture);
                if (dec > 0 && dec > s.Length) s = s.PadLeft(dec, '0');
                return s;
            }
            case 'C':
            case 'c':
                if (dec < 0) dec = 2;
                return "$" + CPrintfFixed(value, dec);
            case 'P':
            case 'p':
                if (dec < 0) dec = 2;
                return CPrintfFixed(value * 100.0, dec) + "%";
        }
        return value.ToString(CultureInfo.InvariantCulture);
    }

    /// <summary>gmb_fmt_round: <c>floor(v*p + 0.5)/p</c> (half-away da zero sui positivi).</summary>
    private static double HalfAwayRound(double v, int dec)
    {
        var p = Math.Pow(10.0, dec);
        return Math.Floor(v * p + 0.5) / p;
    }

    /// <summary>Raggruppamento migliaia con ',' (gmb_fmt_intpart con use_sep).</summary>
    private static string GroupThousandsInt(string digits)
    {
        var sb = new StringBuilder();
        for (var i = 0; i < digits.Length; i++)
        {
            if (i > 0 && (digits.Length - i) % 3 == 0) sb.Append(',');
            sb.Append(digits[i]);
        }
        return sb.ToString();
    }

    /// <summary>glibc <c>%.{dec}f</c>: fixed con arrotondamento half-to-even (banchiere),
    /// come tipografico del C runtime. Il segno '-' è quello del valore.</summary>
    private static string CPrintfFixed(double value, int dec)
    {
        if (double.IsNaN(value)) return "nan";
        if (double.IsInfinity(value)) return value < 0 ? "-inf" : "inf";
        var rounded = RoundHalfEven(value, dec);
        var neg = rounded < 0 || (rounded == 0 && double.IsNegative(rounded));
        var absv = Math.Abs(rounded);
        var s = absv.ToString("F" + dec, CultureInfo.InvariantCulture);
        // ToString("F") già half-away in .NET: correggere i casi di parità non è banale;
        // l'arrotondamento half-even è applicato sopra in RoundHalfEven.
        return neg ? "-" + s : s;
    }

    /// <summary>Arrotonda a `dec` decimali con la regola half-to-even (glibc).</summary>
    private static double RoundHalfEven(double value, int dec)
    {
        // Moltiplica, arrotonda half-even, dividi — nella stessa aritmetica del C (double).
        var p = Math.Pow(10.0, dec);
        return Math.Round(value * p, MidpointRounding.ToEven) / p;
    }

    /// <summary>glibc <c>%g</c>/<c>%.{dec}g</c>: notazione compatta (rimuove zeri finali).</summary>
    private static string CPrintfGeneral(double value, int prec)
    {
        if (double.IsNaN(value)) return "nan";
        if (double.IsInfinity(value)) return value < 0 ? "-inf" : "inf";
        if (prec < 0) prec = 6;
        if (prec == 0) prec = 1;
        if (value == 0) return "0";
        var exp = (int)Math.Floor(Math.Log10(Math.Abs(value)));
        if (exp < -4 || exp >= prec)
            return CPrintfExponent(value, prec - 1, 'g');
        // %g fixed: il numero di decimali è prec - 1 - exp (cifre SIGNIFICATIVE totali).
        return CPrintfFixedTrimmed(value, prec - 1 - exp);
    }

    /// <summary>%g in notazione fixed: `%.{dec}f` con zeri finali rimossi (e '.' nudo).</summary>
    private static string CPrintfFixedTrimmed(double value, int dec)
    {
        if (dec < 0) dec = 0;
        var s = CPrintfFixed(value, dec).TrimEnd('0');
        // il '.' finale non è mai lasciato da %g
        if (s.EndsWith(".", StringComparison.Ordinal)) s = s[..^1];
        return s;
    }

    /// <summary>glibc <c>%.{dec}E</c> (o <c>%g</c> scientifico): mantissa + esponente a
    /// MINIMO 2 cifre, caso 'E' maiuscolo o 'e' minuscolo secondo `spec`.</summary>
    private static string CPrintfExponent(double value, int dec, char spec)
    {
        if (double.IsNaN(value)) return "nan";
        if (double.IsInfinity(value)) return value < 0 ? "-inf" : "inf";
        if (value == 0)
            return dec > 0
                ? "0" + "." + new string('0', dec) + (spec == 'E' ? "E+00" : "e+00")
                : "0" + (spec == 'E' ? "E+00" : "e+00");
        var exp = (int)Math.Floor(Math.Log10(Math.Abs(value)));
        var mantissa = value / Math.Pow(10.0, exp);
        // normalizza: l'arrotondamento della mantissa può portare a 10.0 → riaggiusta
        var m = HalfAwayRound(mantissa, dec);
        if (Math.Abs(m) >= 10.0) { m /= 10.0; exp++; }
        var neg = m < 0;
        var ms = Math.Abs(m).ToString("F" + dec, CultureInfo.InvariantCulture);
        var eSign = exp < 0 ? "-" : "+";
        var eAbs = Math.Abs(exp).ToString(CultureInfo.InvariantCulture).PadLeft(2, '0');
        var eb = (spec == 'E' ? "E" : "e") + eSign + eAbs;
        return (neg ? "-" : "") + ms + eb;
    }
    
    /// <summary>
    /// Formatta un numero standard (non scientifico) analizzando la stringa di formato completa.
    /// </summary>
    public static string FormatNumericDirect(double number, string format)
    {
        var finalResult = new StringBuilder();
        var numberPartFormatted = false;
        /* Il SEGNO NEGATIVO va all'INIZIO del risultato, davanti ai letterali della
         * maschera — non dentro la parte numerica. Canone: gmb_format.c (`if (neg &&
         * !has_minus) res[ins++] = '-'` prima di copiare la sezione) e .NET. Prima
         * FORMAT(-1234.5, "$#,##0.00") dava "$-1,234.50" (IL/PCode) contro "-$1,234.50"
         * (VM/C/C99/.NET). Fix 2026-12-12. */
        var valueIsNegative = number < 0;
        var i = 0;
        while (i < format.Length)
        {
            var c = format[i];
            if (c == '\\' && i + 1 < format.Length) { finalResult.Append(format[i + 1]); i += 2; continue; }
            if (c is '\'' or '"') {
                var quoteChar = c; i++; var literalStart = i;
                while (i < format.Length && format[i] != quoteChar) i++;
                finalResult.Append(format.AsSpan(literalStart, i - literalStart));
                if (i < format.Length) i++; continue;
            }
            if (!numberPartFormatted && "#0.,+-".Contains(c)) {
                var maskStartIndex = i;
                while (i < format.Length && "#0.,+-".Contains(format[i])) i++;
                var numericMask = format.Substring(maskStartIndex, i - maskStartIndex);
                /* magnitudine: il segno si decide qui fuori (i placeholder della maschera
                 * partono da Math.Abs, quindi passare |number| non cambia le cifre). */
                finalResult.Append(FormatNumberWithMask(Math.Abs(number), numericMask));
                numberPartFormatted = true; continue;
            }
            if (c != '%') finalResult.Append(c);
            i++;
        }
        /* Il SEGNO NEGATIVO va sempre preposto al risultato (davanti a TUTTI i letterali della
         * maschera, compresi '$' e un eventuale '+'/'-' letterale): canone .NET e
         * gmb_format.c (`if (neg) res[ins++] = '-'`). Prima FORMAT(-1234.5,"$#,##0.00")
         * dava "$-1,234.50" (IL/PCode) contro "-$1,234.50" (VM/C/C99/.NET). Fix 2026-12-12. */
        if (valueIsNegative) return "-" + finalResult.ToString().TrimStart();
        return finalResult.ToString();
    }
    
    /// <summary>
    /// Applica una maschera puramente numerica a un valore. Il SEGNO numerico NON è
    /// emesso qui: lo prepone il chiamante (FormatNumericDirect), così da metterlo davanti
    /// ai letterali della maschera (es. "$#,##0.00" → "-$1,234.50"). I caratteri '+', '-'
    /// iniziali/finali della maschera sono LETTERALI .NET (emessi in posizione, es.
    /// "+#,##0.00" → "+1,234.50"; "#,##0.00-" → "1,234.50-").
    /// </summary>
    public static string FormatNumberWithMask(double number, string mask)
    {
        /* separiamo i letterali '+'/'-' di testa e coda: in .NET sono caratteri letterali,
         * non il segno (che è sempre quello del valore, preposto dal chiamante). */
        var lead = new StringBuilder();
        var trail = new StringBuilder();
        var s = 0; var e = mask.Length;
        while (s < e && (mask[s] == '+' || mask[s] == '-')) { lead.Append(mask[s]); s++; }
        while (e > s && (mask[e - 1] == '+' || mask[e - 1] == '-')) { trail.Insert(0, mask[e - 1]); e--; }
        var core = mask[s..e];

        var useSeparators = core.Contains(',');
        var decimalPos = core.IndexOf('.');
        var integerMask = (decimalPos == -1 ? core : core[..decimalPos]).Replace(",", "");
        var decimalMask = decimalPos == -1 ? "" : core[(decimalPos + 1)..];
        /* Arrotondamento half-AWAY-from-zero (non banker's): canone .NET per un formato
         * custom (`(7.25).ToString("0.0")` → "7.3") e di gmb_format.c (`gmb_fmt_round`
         * = floor(v*p+0.5)/p). Prima `Math.Round` faceva half-to-EVEN → `FORMAT(7.25,"0.0")`
         * dava 7.2 su IL/PCode contro 7.3 su VM-C/C99Native. */
        var roundedNumber = Math.Round(Math.Abs(number), decimalMask.Length, MidpointRounding.AwayFromZero);
        var numberParts = roundedNumber.ToString("F" + decimalMask.Length, CultureInfo.InvariantCulture).Split('.');
        var integerDigits = numberParts[0];
        var decimalDigits = numberParts.Length > 1 ? numberParts[1] : "";
        /* PAD INTERO a MINIMA larghezza .NET: tanti zeri quanti i placeholder '0' della
         * parte intera, MAI spazi per i '#' opzionali. `FORMAT(1234,"00000")` → "01234",
         * `FORMAT(1234,"#,##0.00")` → "1,234.50". Prima i '#' non riempiti diventavano
         * spazi copiati letteralmente (`FORMAT(-1234.5,"#,##0.00-#")` → "1,234.5000"). */
        var zeroCount = integerMask.Count(ch => ch == '0');
        var paddedInteger = integerDigits.PadLeft(Math.Max(integerDigits.Length, zeroCount), '0');

        var integerResult = new StringBuilder(paddedInteger);
        var firstDigitIndex = integerResult.ToString().AsSpan().IndexOfAny("0123456789");

        if (useSeparators && firstDigitIndex != -1 && paddedInteger.Length > firstDigitIndex) {
            var integerPart = new StringBuilder(paddedInteger[firstDigitIndex..]);
            for (var i = integerPart.Length - 3; i > 0; i -= 3) integerPart.Insert(i, ',');
            integerResult = new StringBuilder(paddedInteger[..firstDigitIndex]).Append(integerPart);
        }

        var decimalResult = new StringBuilder();
        for (var i = 0; i < decimalMask.Length; i++) {
            if (i < decimalDigits.Length) decimalResult.Append(decimalDigits[i]);
            else if (decimalMask[i] == '0') decimalResult.Append('0');
        }
        if (decimalResult.Length > 0) integerResult.Append('.').Append(decimalResult);

        return lead + integerResult.ToString() + trail;
    }
    
    /// <summary>
    /// Formatta un numero in notazione scientifica secondo un pattern BASIC.
    /// </summary>
    public static string FormatScientificDirect(double number, string format)
    {
        var isNegative = number < 0;
        number = Math.Abs(number);
        var match = Regex.Match(format, @"([#0\.]+)[Ee]([+-])([0]+)", RegexOptions.IgnoreCase);
        if (!match.Success) return FormatNumericDirect(number * (isNegative ? -1 : 1), format);

        var mantissaMask = match.Groups[1].Value;
        var signSpecifier = match.Groups[2].Value;
        var exponentDigits = match.Groups[3].Value.Length;

        if (number == 0.0) {
            var zeroMantissa = FormatNumberWithMask(0, mantissaMask);
            var zeroExponent = new string('0', exponentDigits);
            return $"{zeroMantissa}E+{zeroExponent}";
        }

        var exponent = (int)Math.Floor(Math.Log10(number));
        var mantissa = number / Math.Pow(10, exponent);
        var formattedMantissa = FormatNumberWithMask(mantissa, mantissaMask);
        var exponentSign = exponent < 0 ? "-" : (signSpecifier == "+" ? "+" : "");
        var formattedExponent = Math.Abs(exponent).ToString().PadLeft(exponentDigits, '0');
        var result = $"{formattedMantissa}E{exponentSign}{formattedExponent}";

        return isNegative ? "-" + result : result;
    }

    /// <summary>
    /// Formatta una data/ora secondo i token specificati in un formato BASIC.
    /// </summary>
    public static string FormatDateTime(DateTime dt, string format, CultureInfo culture)
    {
        var result = new StringBuilder();
        var i = 0;
        while (i < format.Length) {
            var c = format[i];
            if (c == '\\' && i + 1 < format.Length) { result.Append(format[i + 1]); i += 2; continue; }
            if (c is '\'' or '"') {
                var quoteChar = c; i++;
                while (i < format.Length) {
                    if (format[i] == quoteChar) {
                        if (i + 1 < format.Length && format[i + 1] == quoteChar) { result.Append(quoteChar); i++; } 
                        else { break; }
                    } else { result.Append(format[i]); }
                    i++;
                }
                i++; continue;
            }
            if (string.Compare(format, i, "AM/PM", 0, 5, StringComparison.OrdinalIgnoreCase) == 0 && i + 5 <= format.Length)
            { result.Append(dt.Hour < 12 ? "AM" : "PM"); i += 5; continue; }
            var token = GetNextDateTimeToken(format, i);
            result.Append(FormatSingleDateTimeToken(dt, token, culture));
            i += token.Length;
        }
        return result.ToString();
    }

    /// <summary>
    /// Logica di business pura per estrarre il prossimo token di data/ora.
    /// </summary>
    public static string GetNextDateTimeToken(string format, int start)
    {
        // Token CASE-SENSITIVE (come gmb_format.c): una sequenza di caratteri IDENTICI. 'M' (mese) e 'm' (minuti) sono distinti.
        var firstChar = format[start];
        var len = 1;
        while (start + len < format.Length && format[start + len] == firstChar) len++;
        return format.Substring(start, len);
    }
    
    /// <summary>
    /// Logica di business pura per formattare un singolo token di data/ora.
    /// Canone (Strings/StringsFormat.bas): d/dd/ddd/dddd giorno, M/MM/MMM/MMMM mese, yy/yyyy anno, h/hh ora 12h,
    /// H/HH ora 24h, m/mm e n/nn minuti, s/ss secondi, t/tt designatore AM/PM. Altro = letterale.
    /// </summary>
    public static string FormatSingleDateTimeToken(DateTime dt, string token, CultureInfo culture)
    {
        var hour12 = dt.Hour % 12 == 0 ? 12 : dt.Hour % 12;
        var run = token.Length;
        switch (token[0]) {
            case 'd':
                if (run >= 4) return culture.DateTimeFormat.GetDayName(dt.DayOfWeek);
                if (run == 3) return culture.DateTimeFormat.GetAbbreviatedDayName(dt.DayOfWeek);
                return run == 2 ? dt.Day.ToString("00") : dt.Day.ToString();
            case 'M':
                if (run >= 4) return culture.DateTimeFormat.GetMonthName(dt.Month);
                if (run == 3) return culture.DateTimeFormat.GetAbbreviatedMonthName(dt.Month);
                return run == 2 ? dt.Month.ToString("00") : dt.Month.ToString();
            case 'y':
                if (run >= 4) return dt.Year.ToString("0000");
                return run >= 2 ? (dt.Year % 100).ToString("00") : (dt.Year % 10).ToString();
            case 'h': return run == 1 ? hour12.ToString() : hour12.ToString("00");
            case 'H': return run == 1 ? dt.Hour.ToString() : dt.Hour.ToString("00");
            case 'm':
            case 'n': return run == 1 ? dt.Minute.ToString() : dt.Minute.ToString("00");
            case 's': return run == 1 ? dt.Second.ToString() : dt.Second.ToString("00");
            case 't': return run >= 2 ? (dt.Hour < 12 ? "AM" : "PM") : (dt.Hour < 12 ? "A" : "P");
            default: return token;
        }
    }
    
    /// <summary>
    /// Formatta un valore booleano secondo la sintassi "True;False".
    /// </summary>
    public static string FormatBoolean(object? value, string format)
    {
        var boolValue = value is not null && Convert.ToDouble(value, CultureInfo.InvariantCulture) != 0;
        var parts = format.Split(';');
        // Gli spazi del formato vengono RISPETTATI (canone Strings/StringsFormat.bas, come gmb_format.c): niente Trim.
        return PlainFormatText(boolValue ? parts[0] : (parts.Length > 1 ? parts[1] : string.Empty));
    }

    /// <summary>Testo di una sezione non numerica: toglie gli apici (', ") e risolve l'escape '\x' — come gmb_fmt_plain in gmb_format.c.</summary>
    private static string PlainFormatText(string s)
    {
        var sb = new StringBuilder(s.Length);
        for (var i = 0; i < s.Length; i++) {
            var c = s[i];
            if (c == '\\' && i + 1 < s.Length) { sb.Append(s[++i]); continue; }
            if (c is '\'' or '"') continue;
            sb.Append(c);
        }
        return sb.ToString();
    }
    /// <summary>Sezioni di un formato separate da ';' (max 3, come .NET), rispettando
    /// string literal ("..."/'...') ed escape '\;'. Le sezioni oltre la terza sono ignorate,
    /// come gmb_fmt_split_sections in gmb_format.c.</summary>
    private static List<string> SplitSections(string format)
    {
        var parts = new List<string>(3);
        var sb = new StringBuilder();
        var inLiteral = false; var q = '\0';
        for (var i = 0; i < format.Length; i++)
        {
            var c = format[i];
            if (c == '\\' && i + 1 < format.Length) { sb.Append(c).Append(format[i + 1]); i++; continue; }
            if (!inLiteral && (c == '\'' || c == '"')) { inLiteral = true; q = c; sb.Append(c); continue; }
            if (inLiteral)
            {
                sb.Append(c);
                if (c == q)
                {
                    if (i + 1 < format.Length && format[i + 1] == q) { sb.Append(format[i + 1]); i++; }
                    else inLiteral = false;
                }
                continue;
            }
            if (c == ';')
            {
                if (parts.Count < 3) parts.Add(sb.ToString());
                sb.Clear();
                continue;
            }
            sb.Append(c);
        }
        if (parts.Count < 3) parts.Add(sb.ToString());
        return parts;
    }
    /// <summary>Vero se il formato ha ';' e almeno una sezione con placeholder numerici
    /// ('#', '0', '.', ',', '%' o scientifico) — cioè è un formato numerico a sezioni e NON
    /// un formato booleano/testuale ("Yes;No"). Mirror di gmb_fmt_has_num in gmb_format.c.</summary>
    private static bool IsNumericSectionFormat(string format)
    {
        if (format.IndexOf(';') < 0) return false;
        foreach (var sec in SplitSections(format))
            if (HasNumericMask(sec)) return true;
        return false;
    }
    /// <summary>Vero se la sezione contiene un placeholder numerico (fuori da literal/escape).</summary>
    private static bool HasNumericMask(string s)
    {
        var inLiteral = false; var q = '\0';
        for (var i = 0; i < s.Length; i++)
        {
            var c = s[i];
            if (c == '\\') { i++; continue; }
            if (!inLiteral && (c == '\'' || c == '"')) { inLiteral = true; q = c; continue; }
            if (inLiteral)
            {
                if (c == q) { if (i + 1 < s.Length && s[i + 1] == q) i++; else inLiteral = false; }
                continue;
            }
            if (c is '0' or '#' or '.' or ',' or '%') return true;
            if ((c == 'E' || c == 'e') && i + 1 < s.Length
                && (s[i + 1] is '+' or '-' || char.IsDigit(s[i + 1]))) return true;
        }
        return false;
    }
}
