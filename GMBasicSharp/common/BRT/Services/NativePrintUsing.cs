// FILE: Basic.Runtime.NativePrintUsing.cs
// PRINT USING: formattatore a CAMPI del runtime condiviso
// (native/gmb_runtime_c/src/gmb_print_using.c), raggiunto via P/Invoke.
// La libreria `gmb_print_using` è la build "pura" dello stesso sorgente (§0bis): espone il
// formattatore e il suo messaggio d'errore, non l'innesto gmb_print_using_stmt (che lavora sui
// gmb_val_t della static). Così IL e PCodeVM CONSUMANO le regole (###, .##, ',', +/-, $$, **,
// &, !, \...\, _) invece di tenerne una copia in C#, e C99Native/VM/C restano sulla stessa
// funzione. Un formato non rappresentabile è un ERRORE con il messaggio del motore, mai una
// stampa senza formato.
// La lib si risolve con il resolver dell'assembly BRT (CGfxNative → GmbBoot.ResolveDllImport),
// quindi non serve registrare un resolver qui.
using System;
using System.Runtime.InteropServices;
using System.Text;

namespace Basic.Runtime;

public static class NativePrintUsing
{
    private const string Lib = "gmb_print_using";

    // Specchio di `gmb_using_value_t` (include/gmb_print_using.h): is_string + numero o stringa.
    [StructLayout(LayoutKind.Sequential)]
    private struct UsingValue
    {
        public int IsString;
        public double Num;
        [MarshalAs(UnmanagedType.LPStr)] public string? Str;
    }

    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int gmb_print_using_format(string format, UsingValue[] values, int n,
                                                     [Out] byte[] output, int cap);

    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr gmb_print_using_error();

    /// <summary>Formatta con le regole del motore. <c>null</c> = errore (motivo in
    /// <paramref name="error"/>), altrimenti il testo formattato.</summary>
    public static string? Format(string format, int[] kinds, string?[] strings, double[] numbers,
                                 out string error)
    {
        error = "";
        format ??= "";
        int n = kinds.Length;
        var values = new UsingValue[n];
        // Capienza come `gmb_print_using_stmt`: formato + 32 byte per valore numerico + il testo
        // delle stringhe (in byte, quindi ×4 al massimo per l'UTF-8).
        int cap = format.Length * 4 + 2;
        for (int i = 0; i < n; i++)
        {
            if (kinds[i] == 1)
            {
                var s = strings[i] ?? "";
                values[i].IsString = 1;
                values[i].Num = 0;
                values[i].Str = s;
                cap += s.Length * 4;
            }
            else
            {
                values[i].IsString = 0;
                values[i].Num = numbers[i];
                values[i].Str = null;
            }
            cap += 32;
        }
        var buf = new byte[cap];
        int len;
        try
        {
            len = gmb_print_using_format(format, values, n, buf, cap);
        }
        catch (DllNotFoundException)
        {
            error = "libreria gmb_print_using non disponibile";
            return null;
        }
        catch (EntryPointNotFoundException)
        {
            error = "gmb_print_using_format non esportata dalla libreria";
            return null;
        }
        if (len < 0)
        {
            var p = gmb_print_using_error();
            var msg = p == IntPtr.Zero ? "" : Marshal.PtrToStringAnsi(p) ?? "";
            error = string.IsNullOrEmpty(msg) ? "formato o valori non validi" : msg;
            return null;
        }
        return Encoding.UTF8.GetString(buf, 0, Math.Min(len, buf.Length));
    }
}
