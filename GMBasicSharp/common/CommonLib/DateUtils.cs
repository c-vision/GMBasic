// FILE: CommonLib.DateUtils.cs
// Utility data/ora (DATEADD/DATEDIFF/DATEVALUE/CTOD/DTOC/EOMONTH/ISOWEEK/...):
// aritmetica, parse, formattazione, clock e validazione vivono nel runtime C condiviso
// (`gmb_datetime.c`, via DateUtilsNative.cs, unica fonte delle 4 gambe). Qui restano
// l'API pubblica e la conversione tra OADate C e i tipi host DateTime/DateOnly/TimeOnly.

namespace CommonLib;

/// <summary>
/// Utility statiche per date/ora: delega ai kernel C condivisi (`gmb_dt_*`).
/// </summary>
public static class DateUtils
{
    /// <summary>Aggiunge un intervallo a una data ("d","h","n","s","m","y"/"yy"/"yyy"/"yyyy").</summary>
    public static DateTime CoreDateAdd(string interval, decimal number, DateTime date)
    {
        if (DateUtilsNative.DateAdd(interval, date.ToOADate(), (double)number, out var oa) == 0)
            throw new ArgumentException($"Invalid interval for DATEADD: '{interval}'.");
        return DateTime.FromOADate(oa);
    }

    /// <summary>Giorno della settimana (Sunday=1 .. Saturday=7).</summary>
    public static long CoreWeekday(DateTime dateValue)
        => DateUtilsNative.Weekday(dateValue.ToOADate());

    /// <summary>DOW(d) — numero del giorno della settimana (1 = domenica .. 7 = sabato).</summary>
    public static int CoreDow(DateTime d) => (int)DateUtilsNative.Weekday(d.ToOADate());

    /// <summary>CDOW(d) — nome inglese del giorno della settimana.</summary>
    public static string CoreCDow(DateTime d) => DateUtilsNative.Cdow(d.ToOADate());

    /// <summary>CMONTH(d) — nome inglese del mese.</summary>
    public static string CoreCMonth(DateTime d) => DateUtilsNative.Cmonth(d.ToOADate());

    /// <summary>DTOC(d) — data come stringa nel formato canonico (mm-dd-yyyy).</summary>
    public static string CoreDtoc(DateTime d) => DateUtilsNative.Dtoc(d.ToOADate());

    /// <summary>CTOD(s) — stringa data in seriale OADate; 0 se non valida.</summary>
    public static double CoreCtod(string s) => DateUtilsNative.CtOD(s);

    /// <summary>SECONDS() — secondi trascorsi dall'ultima mezzanotte.</summary>
    public static long CoreSeconds() => DateUtilsNative.Seconds();

    /// <summary>Ultimo giorno del mese dopo aver aggiunto un numero di mesi.</summary>
    public static DateOnly CoreEomonth(DateTime dateValue, int monthsToAdd)
        => DateOnly.FromDateTime(DateTime.FromOADate(DateUtilsNative.Eomonth(dateValue.ToOADate(), monthsToAdd)));

    /// <summary>Differenza tra due date secondo l'intervallo specificato.</summary>
    public static object CoreDateDiff(string interval, DateTime date1, DateTime date2)
    {
        var iv = interval.ToLowerInvariant();
        if (DateUtilsNative.DateDiff(iv, date1.ToOADate(), date2.ToOADate(), out var diff) == 0)
            throw new ArgumentException($"Invalid interval for DATEDIFF: '{interval}'.");
        return iv switch
        {
            "d" => TimeSpan.FromTicks((long)Math.Round(diff * TimeSpan.TicksPerDay)),
            "h" => TimeSpan.FromTicks((long)Math.Round(diff * TimeSpan.TicksPerHour)),
            "n" => TimeSpan.FromTicks((long)Math.Round(diff * TimeSpan.TicksPerMinute)),
            "s" => TimeSpan.FromTicks((long)Math.Round(diff * TimeSpan.TicksPerSecond)),
            _ => (long)Math.Truncate(diff),
        };
    }

    /// <summary>Costruisce una data da anno, mese e giorno (validazione nel runtime C).</summary>
    public static DateOnly CoreDateSerial(int year, int month, int day)
    {
        if (DateUtilsNative.DateSerial(year, month, day, out var oa) == 0)
            throw new ArgumentOutOfRangeException(nameof(day), "Date values out of range.");
        return DateOnly.FromDateTime(DateTime.FromOADate(oa));
    }

    /// <summary>Costruisce un orario da ore, minuti e secondi (validazione nel runtime C).</summary>
    public static TimeOnly CoreTimeSerial(int hour, int minute, int second)
    {
        if (DateUtilsNative.TimeSerial(hour, minute, second, out _) == 0)
            throw new ArgumentOutOfRangeException(nameof(second), "Time values out of range.");
        return new TimeOnly(hour, minute, second);
    }

    /// <summary>Parsa una data (cultura invariante) in DateOnly; errore se non valida.</summary>
    public static DateOnly CoreDateValue(string dateString)
    {
        if (DateUtilsNative.DateValue(dateString, out var oa) == 0)
            throw new FormatException($"String '{dateString}' was not recognized as a valid DateTime.");
        return DateOnly.FromDateTime(DateTime.FromOADate(oa));
    }

    /// <summary>Data/ora corrente (OADate UTC del runtime C).</summary>
    public static DateTime CoreNow() => DateTime.FromOADate(DateUtilsNative.Now());

    /// <summary>Data corrente locale (serial OADate del runtime C).</summary>
    public static DateOnly CoreToday() => DateOnly.FromDateTime(DateTime.FromOADate(DateUtilsNative.Today()));

    /// <summary>Ora corrente locale (frazione di giorno del runtime C).</summary>
    public static TimeOnly CoreTimeOnly() => TimeOnly.FromDateTime(DateTime.FromOADate(DateUtilsNative.TimeOfDay()));

    /// <summary>Ora corrente UTC come "HH:mm:ss".</summary>
    public static string CoreTimeString() => DateUtilsNative.TimeString();

    /// <summary>Data+ora corrente UTC come seriale OADate.</summary>
    public static double CoreTimeSerial() => DateUtilsNative.Now();

    /// <summary>Seriale del solo giorno corrente (UTC).</summary>
    public static double CoreDaySerial() => DateUtilsNative.DaySerial();

    /// <summary>Data corrente UTC "dd/MM/yyyy".</summary>
    public static string CoreDateString() => DateUtilsNative.DateString();

    /// <summary>Converte una data in "yyyyMMdd".</summary>
    public static string CoreDtos(DateTime dateValue) => DateUtilsNative.Dtos(dateValue.ToOADate());

    /// <summary>Converte "yyyyMMdd" (8 cifre) in DateOnly; DateOnly.MinValue se non valida.</summary>
    public static DateOnly CoreStod(string dateString)
    {
        if (DateUtilsNative.Stod(dateString, out var oa) == 0) return DateOnly.MinValue;
        return DateOnly.FromDateTime(DateTime.FromOADate(oa));
    }

    /// <summary>Ora corrente UTC "HH:mm:ss" (alias di CoreTimeString).</summary>
    public static string CoreTiString() => CoreTimeString();

    /// <summary>Numero di giorni nel mese della data indicata.</summary>
    public static int CoreDaysInMonth(DateTime dateValue)
        => (int)DateUtilsNative.DaysInMonth(dateValue.ToOADate());

    /// <summary>Vero se l'anno della data è bisestile.</summary>
    public static bool CoreIsLeapYear(DateTime dateValue)
        => DateUtilsNative.IsLeapYear(dateValue.ToOADate()) != 0;

    /// <summary>Primo giorno del mese della data indicata.</summary>
    public static DateOnly CoreFirstDayOfMonth(DateTime dateValue)
        => DateOnly.FromDateTime(DateTime.FromOADate(DateUtilsNative.FirstDayOfMonth(dateValue.ToOADate())));

    /// <summary>Numero ISO 8601 della settimana nell'anno (1-53).</summary>
    public static int CoreIsoWeekOfYear(DateTime dateValue)
        => (int)DateUtilsNative.IsoWeek(dateValue.ToOADate());

    /// <summary>Converte un Unix timestamp (secondi UTC) in DateOnly.</summary>
    public static DateOnly CoreDateFromUnixTimestamp(long unixTimestamp)
        => DateOnly.FromDateTime(DateTime.FromOADate(DateUtilsNative.DateFromUnix(unixTimestamp)));

    /// <summary>Converte una DateTime in Unix timestamp (secondi UTC).</summary>
    public static long CoreUnixTimestamp(DateTime dateValue)
        => (long)DateUtilsNative.Unix(dateValue.ToOADate(), 1);
}
