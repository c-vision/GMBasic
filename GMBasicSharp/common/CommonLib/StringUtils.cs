// FILE: CommonLib.StringUtils.cs
// Utility di manipolazione stringhe BASIC (LEFT/RIGHT/MID/INSTR/STR/TITLE/...):
// i kernel vivono nel runtime C condiviso (`gmb_strings.c`, via ABI piatta
// `gmb_string_abi.c` e StringUtilsNative.cs); qui resta solo l'API pubblica e
// l'adattamento di tipi C# (decimal/char).

using System.Globalization;

namespace CommonLib;

/// <summary>
/// Utility per la manipolazione di stringhe in stile BASIC. Tutti i metodi delegando
/// ai kernel C condivisi (`gmb_str_*`), unica fonte per le 4 gambe.
/// </summary>
public static class StringUtils
{
    /// <summary>Estrae i primi N caratteri da sinistra (LEFT$). N = CARATTERI (code point).</summary>
    public static string Left(string? source, int length)
        => StringUtilsNative.Left(source ?? string.Empty, length);

    /// <summary>Numero di CARATTERI (code point Unicode) della stringa (LEN).</summary>
    public static int CharCount(string? source)
        => checked((int)StringUtilsNative.Chars(source ?? string.Empty));

    /// <summary>Numero di BYTE della codifica UTF-8 (LENB).</summary>
    public static int ByteCount(string? source)
        => checked((int)StringUtilsNative.Bytes(source ?? string.Empty));

    /// <summary>Estrae gli ultimi N caratteri da destra (RIGHT$). N = CARATTERI.</summary>
    public static string Right(string? source, int length)
        => StringUtilsNative.Right(source ?? string.Empty, length);

    /// <summary>Estrae una sottostringa a partire da una posizione (MID$). Indici in CARATTERI, 1-based.</summary>
    public static string Mid(string? source, int start, int? length)
        => StringUtilsNative.Mid(source ?? string.Empty, start, length);

    /// <summary>Converte un valore numerico in stringa (STR$). Aggiunge spazio per i positivi.</summary>
    public static string Str(IConvertible value)
    {
        switch (value)
        {
            case double d:
                return StringUtilsNative.StrBasic(d, isSingle: false);
            case float f:
                return StringUtilsNative.StrBasic(f, isSingle: true);
            case decimal dec:
                return ConversionNative.TextWrap(dec.ToString(CultureInfo.InvariantCulture), (double)dec, false);
            case sbyte or short or int or long:
                return ConversionNative.CStrInt(Convert.ToInt64(value, CultureInfo.InvariantCulture));
            case byte or ushort or uint or ulong:
                return ConversionNative.CStrUlong(Convert.ToUInt64(value, CultureInfo.InvariantCulture));
            default:
            {
                var strValue = value.ToString(CultureInfo.InvariantCulture);
                var numeric = Convert.ToDouble(value, CultureInfo.InvariantCulture);
                return ConversionNative.TextWrap(strValue, numeric, false);
            }
        }
    }

    /// <summary>Converte un codice ASCII in carattere (CHR$).</summary>
    public static string Chr(int charCode) => StringUtilsNative.Chr(charCode);

    /// <summary>Cerca una sottostringa in una stringa (INSTR). Posizione 1-based, 0 se non trovata.</summary>
    public static long Instr(string? source, string? substring, int start)
        => StringUtilsNative.Instr(source ?? string.Empty, substring ?? string.Empty, start);

    /// <summary>Converte in Title Case (prima lettera di ogni parola maiuscola).</summary>
    public static string Title(string? source)
        => StringUtilsNative.Title(source ?? string.Empty);

    /// <summary>Converte in Sentence case (prima lettera della frase maiuscola, resto minuscolo).</summary>
    public static string Sentence(string? source)
        => StringUtilsNative.Sentence(source ?? string.Empty);

    /// <summary>Ripete un carattere N volte.</summary>
    public static string Duplicate(int count, char character)
        => StringUtilsNative.DupCp(count, character);

    /// <summary>Ripete N volte il PRIMO CARATTERE della stringa (DUP con argomento stringa).</summary>
    public static string DuplicateFirst(int count, string? value)
        => StringUtilsNative.DupFirst(count, value ?? string.Empty);

    /// <summary>Ripete una stringa N volte con separatore opzionale.</summary>
    public static string Repeat(string? source, int count, string? separator)
        => StringUtilsNative.Repeat(source ?? string.Empty, count, separator);

    /// <summary>Converte in PascalCase (ogni parola con iniziale maiuscola, senza spazi).</summary>
    public static string Pascal(string? source)
        => StringUtilsNative.Pascal(source ?? string.Empty);

    /// <summary>Converte in camelCase (prima parola minuscola, successive maiuscole).</summary>
    public static string Camel(string? source)
        => StringUtilsNative.Camel(source ?? string.Empty);

    /// <summary>Word wrap con allineamento (0=sinistra, 1=destra, 2=giustificato).</summary>
    public static string Wrap(string? text, int width, int alignment)
        => StringUtilsNative.Wrap(text ?? string.Empty, width, alignment);

    /// <summary>Conta le occorrenze non sovrapposte di una sottostringa in una stringa.</summary>
    public static long Count(string? source, string? value)
        => StringUtilsNative.Count(source ?? string.Empty, value ?? string.Empty);

    /// <summary>Centra un testo in un campo di larghezza fissa con carattere di padding (PADC$).</summary>
    public static string PadCenter(string? text, int totalWidth, char padChar)
        => StringUtilsNative.Padc(text ?? string.Empty, totalWidth, padChar.ToString());
}
