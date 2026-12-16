// FILE: CommonLib.SecurityValidation.cs
// Core di validazione condiviso: delega a `gmb_validation_*` del runtime C
// (`gmb_validation.c`), sorgente unica con VM/C e C99Native (§0bis).

namespace CommonLib;

/// <summary>
/// Core di validazione condiviso — regole semplici e deterministiche (required, email, URL,
/// carta di credito Luhn, lunghezza). Le implementazioni vivono nel runtime C condiviso.
/// </summary>
public static class SecurityValidation
{
    /// <summary>Stringa non vuota (dopo trim).</summary>
    public static bool IsRequired(string? value) => SecurityValidationNative.Required(value) != 0;

    /// <summary>Email minimale: una '@', testo prima e dopo, un '.' dopo la '@', niente spazi.</summary>
    public static bool IsEmail(string? value) => SecurityValidationNative.Email(value) != 0;

    /// <summary>URL http(s): inizia con http:// o https://, contiene '.', niente spazi.</summary>
    public static bool IsUrl(string? value) => SecurityValidationNative.Url(value) != 0;

    /// <summary>Carta di credito (Luhn) su cifre; accetta spazi/'-' come separatori.</summary>
    public static bool IsCreditCard(string? value) => SecurityValidationNative.CreditCard(value) != 0;

    /// <summary>Lunghezza della stringa compresa in [min, max] (max &lt; 0 = senza limite alto).</summary>
    public static bool IsLengthBetween(string? value, int min, int max)
        => SecurityValidationNative.Length(value, min, max) != 0;
}
