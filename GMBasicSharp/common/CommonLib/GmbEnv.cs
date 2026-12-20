using System;
using System.IO;
using System.Runtime.InteropServices;

namespace Basic.Providers;

/// <summary>Ponte env→registro per il lato C# (parità `gmb_opt_env` lato C).
/// Per i parametri di FUNZIONAMENTO: legge il registro opzioni (se impostato via
/// `AI SET OPTION`) e, in mancanza, ricade sulla variabile d'ambiente. La diagnostica
/// resta `Environment.GetEnvironmentVariable`. Se la lib nativa non è caricata,
/// ricade sull'env senza errore.</summary>
public static class GmbEnv
{
    private const string LibName = "gmb_ai_llm";

    // `gmb_opt_env` è esportato da libgmb_ai_llm (link -u). La lib MLX non lo espone.
    [DllImport(LibName, CharSet = CharSet.Ansi)]
    private static extern IntPtr gmb_opt_env(string name);

    public static string? Get(string name)
    {
        try
        {
            var p = gmb_opt_env(name ?? "");
            if (p != IntPtr.Zero)
            {
                var v = Marshal.PtrToStringUTF8(p);
                if (v != null) return v;
            }
        }
        catch
        {
            /* lib non caricata: fallback settings/env */
        }
        if (TrySettings(name, out var s)) return s;
        return Environment.GetEnvironmentVariable(name);
    }

    // Lettura del SOLO registro (`gmb_opt_get`), senza la ricaduta sull'ambiente: la usa
    // `AI LIST OPTIONS`, che elenca le OPZIONI impostate (`AI SET OPTION` o sezione `engine`)
    // e non i valori che l'harness esporta nel processo. Se la lib nativa non è caricata,
    // ritorna null (il chiamante stampa `(vuoto)`).
    [DllImport(LibName, CharSet = CharSet.Ansi)]
    private static extern int gmb_opt_get(string name, byte[] outBuf, int cap);

    // Scrittura nel registro del runtime C (`gmb_opt_set`). Serve alle gambe managed per le
    // opzioni che il RUNTIME C legge a ogni disegno (namespace `ui.*` di accessibilità): il
    // registro dell'engine (`llm_ai_mlx_opt_set`, dove scrive `MlxOptions`) è un ALTRO registro
    // e il codice C che colora non lo vede.
    [DllImport(LibName, CharSet = CharSet.Ansi)]
    private static extern int gmb_opt_set(string name, string value);

    public static string? GetRegistry(string name)
    {
        try
        {
            var buf = new byte[512];
            if (gmb_opt_get(name ?? "", buf, buf.Length) != 0) return null;
            int n = 0; while (n < buf.Length && buf[n] != 0) n++;
            return System.Text.Encoding.UTF8.GetString(buf, 0, n);
        }
        catch
        {
            /* lib non caricata: nessun valore */
            return null;
        }
    }

    /// <summary>Scrive una voce nel registro opzioni del runtime C. Ritorna true se la
    /// libreria nativa è caricata e il set è riuscito. Usata dall'inoltro di `ui.*`
    /// in IL/PCodeVM, dove il registro dell'engine e quello C sono separati.</summary>
    public static bool SetRegistry(string name, string value)
    {
        try { return gmb_opt_set(name ?? "", value ?? "") == 0; }
        catch
        {
            /* lib non caricata: nessuna scrittura */
            return false;
        }
    }

    /* Lettura INDIPENDENTE dei settings condivisi (stessa gerarchia del C, senza dipendere
     * dalla lib nativa): sezione `engine` di system.settings.json (dir eseguibile) poi
     * app.settings.json (CWD), con l'app che sovrascrive. Parsing e navigazione JSONC
     * (commenti inclusi) sono del runtime C (`gmb_ini_read_value`): qui resta solo l'ordine
     * di precedenza tra i 4 file. */
    private const string NoKeySentinel = "\u0001__GMB_NO_KEY__\u0001";

    private static bool TrySettings(string name, out string value)
    {
        value = "";
        if (string.IsNullOrEmpty(name)) return false;
        var files = new[]
        {
            Path.Combine(AppContext.BaseDirectory, "app.settings.json"), // override accanto all'eseguibile (vince)
            "app.settings.json",                                         // override applicazione (CWD)
            "system.settings.json",                                      // copia locale (dir app)
            Path.Combine(AppContext.BaseDirectory, "system.settings.json") // dir eseguibile
        };
        foreach (var file in files)
        {
            try
            {
                if (!CommonLib.FileSystemUtilsNative.FileExists(file)) continue;
                var p = CommonLib.FileReadWriteNative.ReadValue(file, "engine", name, NoKeySentinel);
                if (p == IntPtr.Zero) continue;
                string v;
                try { v = Marshal.PtrToStringUTF8(p) ?? NoKeySentinel; }
                finally { CommonLib.FileReadWriteNative.Free(p); }
                if (!string.Equals(v, NoKeySentinel, StringComparison.Ordinal)) { value = v; return true; }
            }
            catch { /* file malformato: si prosegue col successivo */ }
        }
        return false;
    }
}
