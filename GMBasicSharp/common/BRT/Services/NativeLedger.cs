// FILE: Basic.Runtime.NativeLedger
//
// Unica porta P/Invoke del motore LEDGER verso il runtime C (`gmb_db`, motore
// native/gmb_db_c/src/ledger/, lo STESSO che usano VM/C e C99Native).
//
// PERCHÉ ESISTE (2026-11-29): il motore LEDGER gestito (`Basic.Ledger.LedgerManager`,
// modules/Database/Ledger/) è stato deprecato. IL e PCode non hanno più una copia C# del
// motore: chiamano le funzioni `gmb_db_ledger_*` della SHARED `libgmb_db` (C# → C, direzione
// unica ammessa). Così il journal, l'indice `.idx`, l'ID di transazione, il cursore, il
// bilanciamento e il formato JSON delle uscite hanno UNA sola implementazione per tutte e
// quattro le gambe (prima IL/PCode divergevano dai C per costruzione).
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;

namespace Basic.Runtime;

/// <summary>Ponte P/Invoke al motore LEDGER C (<c>gmb_db_ledger_*</c> in <c>libgmb_db</c>).</summary>
public static class NativeLedger
{
    /// <summary>Nome del modulo per <see cref="DllImportAttribute"/>: risolto da
    /// <see cref="CommonLib.GmbBoot"/> (cache <c>~/.gmbasic/libs/&lt;rid&gt;</c> o
    /// <c>&lt;monorepo&gt;/build/libs/&lt;rid&gt;</c>).</summary>
    private const string Lib = "gmb_db";

    static NativeLedger()
    {
        // Il resolver è per-assembly e può essere impostato una sola volta (vedi NativeDb):
        // se un altro tipo del assembly lo ha già installato, si usa quello (identico).
        try { NativeLibrary.SetDllImportResolver(typeof(NativeLedger).Assembly, Resolve); }
        catch (InvalidOperationException) { }
    }

    private static IntPtr Resolve(string name, System.Reflection.Assembly assembly, DllImportSearchPath? search)
        => CommonLib.GmbBoot.ResolveDllImport(name);

    private static int _init; /* 0 = sconosciuto, 1 = ok, -1 = assente */

    /// <summary>True se la dylib del motore è caricabile in questo processo.</summary>
    public static bool Available
    {
        get
        {
            if (_init != 0) return _init > 0;
            try { _ = CVersion(); _init = 1; }
            catch (DllNotFoundException) { _init = -1; }
            catch (EntryPointNotFoundException) { _init = -1; }
            return _init > 0;
        }
    }

    // ========================================================================
    // P/Invoke grezzo
    // ========================================================================

    [DllImport(Lib, EntryPoint = "gmb_db_version", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CVersion();

    [DllImport(Lib, EntryPoint = "gmb_db_current_ledger", CallingConvention = CallingConvention.Cdecl)]
    private static extern long CCurrent();

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_open", CallingConvention = CallingConvention.Cdecl)]
    private static extern long COpen([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_close", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CClose(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_add_csv", CallingConvention = CallingConvention.Cdecl)]
    private static extern long CAddCsv(long h,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string dateYmd,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string desc,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string accountsCsv,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string amountsCsv);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_edit", CallingConvention = CallingConvention.Cdecl)]
    private static extern long CEdit(long h, long txId,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string dateYmd,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string desc,
        IntPtr[] accounts, double[] amounts, int n);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_count", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCount(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_get_json", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGetJson(long h, long txId, StringBuilder buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_go_top", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGoTop(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_go_bottom", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGoBottom(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_go", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGo(long h, long txId);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_skip", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSkip(long h, int n);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_eof", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CEof(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_bof", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CBof(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_recno", CallingConvention = CallingConvention.Cdecl)]
    private static extern long CRecno(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_found", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFound(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_delete", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CDelete(long h, long txId);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_save", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSave(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_pack", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CPack(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_validate", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CValidate(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_accounts", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAccounts(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string root,
        StringBuilder buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_balance", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CBalance(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string query,
        StringBuilder buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_register", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRegister(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string query,
        StringBuilder buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_budget", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CBudget(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string account,
        double amount, [MarshalAs(UnmanagedType.LPUTF8Str)] string period);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_variance", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CVariance(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string account,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string period, out double variance);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_plot", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CPlot(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string query,
        byte[] labels, double[] amounts, int max, out int nOut);

    [DllImport(Lib, EntryPoint = "gmb_db_ledger_import", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CImport(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string csvPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string mappingRules);

    // ========================================================================
    // Helper
    // ========================================================================

    /// <summary>Handle valido: se il chiamante passa 0 (handle non propagato dal bytecode)
    /// si usa il ledger CORRENTE, come fanno le funzioni senza handle delle gambe C.</summary>
    public static long Resolve(long handle)
        => handle > 0 ? handle : (Available ? CCurrent() : 0);

    private const int StrCap = 16384;   /* stessa dimensione usata dai wrapper `_str` del C */

    private static string ReadBuffer(Func<StringBuilder, int, int> call)
    {
        var sb = new StringBuilder(StrCap);
        try { call(sb, sb.Capacity); } catch { return "[]"; }
        var s = sb.ToString();
        return string.IsNullOrEmpty(s) ? "[]" : s;
    }

    // ========================================================================
    // API di alto livello (usata da DatabaseService, PCode e test)
    // ========================================================================

    /// <summary>Apre (o riapre) un journal LEDGER. Ritorna l'handle del motore C
    /// (&lt;= 0 = errore). Carica l'indice <c>.idx</c> se presente, altrimenti lo ricostruisce
    /// dal journal — semantica del motore C, identica alle gambe VM/C e C99Native.</summary>
    public static long Open(string path)
    {
        if (!Available)
            throw new DllNotFoundException(
                "LEDGER: libgmb_db non trovata. Costruisci la SHARED del motore DB " +
                "(cmake --build GMBasic/native/gmb_vm_c/build --target gmb_db_shared) e copia " +
                "libgmb_db.dylib in <monorepo>/build/libs/<rid>/ o ~/.gmbasic/libs/<rid>/.");
        try { return COpen(path); } catch (Exception ex) { LastOpenError = ex.Message; return -1; }
    }

    /// <summary>Errore dell'ultima <see cref="Open"/> (null se riuscita).</summary>
    public static string? LastOpenError { get; private set; }

    public static void Close(long handle)
    {
        var h = Resolve(handle);
        if (h > 0) { try { CClose(h); } catch { } }
    }

    /// <summary>Aggiunge una transazione. Gli account/importi vengono serializzati in CSV
    /// (virgola = separatore del motore C, con quoting per i valori che contengono virgole).</summary>
    public static long Add(long handle, string dateYmd, string desc,
        IReadOnlyList<string> accounts, IReadOnlyList<double> amounts)
    {
        var h = Resolve(handle);
        if (h <= 0 || accounts.Count == 0 || accounts.Count != amounts.Count) return 0;
        try { return CAddCsv(h, dateYmd, desc, Csv(accounts), Csv(amounts)); }
        catch { return 0; }
    }

    /// <summary>Variante CSV (separatore ';' — formato storico del servizio C#).</summary>
    public static long AddCsv(long handle, string dateYmd, string desc,
        string accountsCsv, string amountsCsv)
    {
        var accounts = SplitSemicolon(accountsCsv);
        var amounts = SplitSemicolon(amountsCsv)
            .Select(s => double.TryParse(s, NumberStyles.Float, CultureInfo.InvariantCulture, out var v) ? v : 0.0)
            .ToArray();
        return Add(handle, dateYmd, desc, accounts, amounts);
    }

    /// <summary>Modifica una transazione (delete + re-add bilanciato, stessa semantica di
    /// <c>gmb_db_ledger_edit</c>). Ritorna il nuovo ID o 0.
    /// ATTENZIONE: `gmb_db_ledger_edit` prende ARRAY di stringhe/importi (non CSV), quindi le
    /// stringhe vengono marshallate in memoria non gestita e liberate subito dopo la chiamata.</summary>
    public static long Edit(long handle, long txId, string dateYmd, string desc,
        IReadOnlyList<string> accounts, IReadOnlyList<double> amounts)
    {
        var h = Resolve(handle);
        if (h <= 0 || txId <= 0 || accounts.Count == 0 || accounts.Count != amounts.Count) return 0;
        var ptrs = new IntPtr[accounts.Count];
        try
        {
            for (var i = 0; i < accounts.Count; i++) ptrs[i] = Marshal.StringToCoTaskMemUTF8(accounts[i] ?? "");
            return CEdit(h, txId, dateYmd, desc, ptrs, amounts.ToArray(), accounts.Count);
        }
        catch { return 0; }
        finally
        {
            foreach (var p in ptrs) if (p != IntPtr.Zero) Marshal.FreeCoTaskMem(p);
        }
    }

    public static long EditCsv(long handle, long txId, string dateYmd, string desc,
        string accountsCsv, string amountsCsv)
    {
        var accounts = SplitSemicolon(accountsCsv);
        var amounts = SplitSemicolon(amountsCsv)
            .Select(s => double.TryParse(s, NumberStyles.Float, CultureInfo.InvariantCulture, out var v) ? v : 0.0)
            .ToArray();
        return Edit(handle, txId, dateYmd, desc, accounts, amounts);
    }

    public static int Count(long handle)
    {
        var h = Resolve(handle);
        if (h <= 0) return 0;
        try { return CCount(h); } catch { return 0; }
    }

    /// <summary>Movimenti di una transazione come oggetti (stessi campi/tipi del vecchio
    /// motore C#: TransactionId long, Date string, Status string, Amount double, ...).</summary>
    public static List<Dictionary<string, object?>> GetEntries(long handle, long txId)
        => ParseEntries(GetJson(handle, txId));

    public static string GetJson(long handle, long txId)
    {
        var h = Resolve(handle);
        if (h <= 0 || txId <= 0) return "[]";
        var sb = new StringBuilder(65536);   /* gmb_db_ledger_get_val usa la stessa dimensione */
        try { CGetJson(h, txId, sb, sb.Capacity); } catch { return "[]"; }
        var s = sb.ToString();
        return string.IsNullOrEmpty(s) ? "[]" : s;
    }

    public static void GoTop(long handle) { var h = Resolve(handle); if (h > 0) { try { CGoTop(h); } catch { } } }
    public static void GoBottom(long handle) { var h = Resolve(handle); if (h > 0) { try { CGoBottom(h); } catch { } } }
    public static void Go(long handle, long txId) { var h = Resolve(handle); if (h > 0) { try { CGo(h, txId); } catch { } } }
    public static void Skip(long handle, int n) { var h = Resolve(handle); if (h > 0) { try { CSkip(h, n); } catch { } } }

    public static bool Eof(long handle) { var h = Resolve(handle); return h > 0 && SafeBool(() => CEof(h)); }
    public static bool Bof(long handle) { var h = Resolve(handle); return h > 0 && SafeBool(() => CBof(h)); }
    public static bool Found(long handle) { var h = Resolve(handle); return h > 0 && SafeBool(() => CFound(h)); }

    public static long Recno(long handle)
    {
        var h = Resolve(handle);
        if (h <= 0) return 0;
        try { return CRecno(h); } catch { return 0; }
    }

    public static bool Delete(long handle, long txId)
    {
        var h = Resolve(handle);
        if (h <= 0) return false;
        try { return CDelete(h, txId) == 0; } catch { return false; }
    }

    public static bool Save(long handle)
    {
        var h = Resolve(handle);
        if (h <= 0) return false;
        return Try(() => CSave(h));
    }

    public static bool Pack(long handle)
    {
        var h = Resolve(handle);
        if (h <= 0) return false;
        return Try(() => CPack(h));
    }

    public static bool Validate(long handle)
    {
        var h = Resolve(handle);
        if (h <= 0) return false;
        try { return CValidate(h) == 1; } catch { return false; }
    }

    /// <summary>True se <paramref name="handle"/> è un handle LEDGER aperto nel motore C.
    /// Serve ai token CONDIVISI (Count/Lastrec/Bof/Eof) per distinguere un handle di ledger da
    /// un'area DBF/ISAM: `gmb_db_ledger_validate` ritorna GMB_DB_ERR (-1) su handle invalido.</summary>
    public static bool IsOpen(long handle)
    {
        if (handle <= 0 || !Available) return false;
        try { return CValidate(handle) >= 0; } catch { return false; }
    }

    public static void Budget(long handle, string account, double amount, string period)
    {
        var h = Resolve(handle);
        if (h <= 0) return;
        try { CBudget(h, account, amount, period); } catch { }
    }

    public static double Variance(long handle, string account, string period)
    {
        var h = Resolve(handle);
        if (h <= 0) return 0.0;
        try { return CVariance(h, account, period, out var v) == 0 ? v : 0.0; }
        catch { return 0.0; }
    }

    /// <summary>Numero di punti del grafico (PLOT ritorna Integer su tutte le gambe).</summary>
    public static int PlotCount(long handle, string query)
    {
        var h = Resolve(handle);
        if (h <= 0) return 0;
        try
        {
            var labels = new byte[64 * 128];   /* GMB_DB_LEDGER_NAME = 128 */
            var amounts = new double[64];
            return CPlot(h, query ?? "", labels, amounts, 64, out var n) == 0 ? n : 0;
        }
        catch { return 0; }
    }

    public static int Import(long handle, string csvPath, string mappingRules)
    {
        var h = Resolve(handle);
        if (h <= 0) return 0;
        try { return CImport(h, csvPath, mappingRules); } catch { return 0; }
    }

    /// <summary>Conti come JSON array di stringhe.</summary>
    public static string AccountsJson(long handle, string root)
    {
        var h = Resolve(handle);
        if (h <= 0) return "[]";
        return ReadBuffer((sb, cap) => CAccounts(h, root ?? "", sb, cap));
    }

    public static string[] Accounts(long handle, string? root)
    {
        var json = AccountsJson(handle, root ?? "");
        return ParseStringArray(json);
    }

    /// <summary>Saldo per conto: [{"Account":..,"TotalAmount":..}] (parità C#).</summary>
    public static string BalanceJson(long handle, string query)
    {
        var h = Resolve(handle);
        if (h <= 0) return "[]";
        return ReadBuffer((sb, cap) => CBalance(h, query ?? "", sb, cap));
    }

    /// <summary>Registro movimenti (stessi campi dei GET).</summary>
    public static string RegisterJson(long handle, string query)
    {
        var h = Resolve(handle);
        if (h <= 0) return "[]";
        return ReadBuffer((sb, cap) => CRegister(h, query ?? "", sb, cap));
    }

    public static List<Dictionary<string, object?>> BalanceObjects(long handle, string query)
        => ParseBalance(BalanceJson(handle, query));

    public static List<Dictionary<string, object?>> RegisterObjects(long handle, string query)
        => ParseEntries(RegisterJson(handle, query));

    // ========================================================================
    // JSON → oggetti .NET (stessi tipi del vecchio motore C#: nessuna divergenza)
    // ========================================================================

    /// <summary>Movimento LEDGER → dizionario con i campi storici del servizio C#.</summary>
    public static List<Dictionary<string, object?>> ParseEntries(string json)
    {
        var list = new List<Dictionary<string, object?>>();
        try
        {
            using var doc = JsonDocument.Parse(string.IsNullOrWhiteSpace(json) ? "[]" : json);
            if (doc.RootElement.ValueKind != JsonValueKind.Array) return list;
            foreach (var el in doc.RootElement.EnumerateArray())
            {
                if (el.ValueKind != JsonValueKind.Object) continue;
                list.Add(new Dictionary<string, object?>(StringComparer.Ordinal)
                {
                    ["TransactionId"] = AsLong(el, "TransactionId"),
                    ["Date"] = AsString(el, "Date") ?? "",
                    ["Status"] = AsString(el, "Status") ?? " ",
                    ["Description"] = AsString(el, "Description") ?? "",
                    ["Account"] = AsString(el, "Account") ?? "",
                    ["Amount"] = AsDouble(el, "Amount"),
                    ["Comment"] = AsString(el, "Comment"),
                    ["AmountIsExplicit"] = AsBool(el, "AmountIsExplicit"),
                });
            }
        }
        catch { }
        return list;
    }

    private static List<Dictionary<string, object?>> ParseBalance(string json)
    {
        var list = new List<Dictionary<string, object?>>();
        try
        {
            using var doc = JsonDocument.Parse(string.IsNullOrWhiteSpace(json) ? "[]" : json);
            if (doc.RootElement.ValueKind != JsonValueKind.Array) return list;
            foreach (var el in doc.RootElement.EnumerateArray())
            {
                if (el.ValueKind != JsonValueKind.Object) continue;
                list.Add(new Dictionary<string, object?>(StringComparer.Ordinal)
                {
                    ["Account"] = AsString(el, "Account") ?? "",
                    ["TotalAmount"] = AsDouble(el, "TotalAmount"),
                });
            }
        }
        catch { }
        return list;
    }

    private static string[] ParseStringArray(string json)
    {
        try
        {
            using var doc = JsonDocument.Parse(string.IsNullOrWhiteSpace(json) ? "[]" : json);
            if (doc.RootElement.ValueKind != JsonValueKind.Array) return [];
            var res = new List<string>();
            foreach (var el in doc.RootElement.EnumerateArray())
                if (el.ValueKind == JsonValueKind.String) res.Add(el.GetString() ?? "");
            return [.. res];
        }
        catch { return []; }
    }

    private static string? AsString(JsonElement obj, string name)
        => obj.TryGetProperty(name, out var v) && v.ValueKind == JsonValueKind.String ? v.GetString() : null;

    private static double AsDouble(JsonElement obj, string name)
        => obj.TryGetProperty(name, out var v) && v.ValueKind == JsonValueKind.Number && v.TryGetDouble(out var d) ? d : 0.0;

    private static long AsLong(JsonElement obj, string name)
        => obj.TryGetProperty(name, out var v) && v.ValueKind == JsonValueKind.Number && v.TryGetInt64(out var n) ? n : 0L;

    private static bool AsBool(JsonElement obj, string name)
        => obj.TryGetProperty(name, out var v) && v.ValueKind == JsonValueKind.True;

    // ========================================================================
    // Serializzazione CSV per il motore C (separatore ',', valori quotati)
    // ========================================================================

    private static string Csv(IReadOnlyList<string> values)
        => string.Join(",", values.Select(QuoteIfNeeded));

    private static string Csv(IReadOnlyList<double> values)
        => string.Join(",", values.Select(v => v.ToString("R", CultureInfo.InvariantCulture)));

    private static string QuoteIfNeeded(string s)
    {
        s ??= "";
        if (s.IndexOf(',') < 0 && s.IndexOf('"') < 0) return s;
        return "\"" + s.Replace("\"", "\"\"") + "\"";
    }

    private static string[] SplitSemicolon(string csv)
        => string.IsNullOrEmpty(csv) ? [] : csv.Split(';', StringSplitOptions.RemoveEmptyEntries);

    private static bool SafeBool(Func<int> call)
    {
        try { return call() == 1; } catch { return false; }
    }

    private static bool Try(Func<int> call)
    {
        try { return call() == 0; } catch { return false; }
    }
}
