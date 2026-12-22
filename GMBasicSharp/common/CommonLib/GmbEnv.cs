using System;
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
    // Lettura dal registro engine/ambiente (gmb_opt_env); in mancanza, il runtime C risolve
    // settings `engine` + ambiente (`gmb_opt_resolve_after_env`). La lib MLX non lo espone.
    [DllImport(LibName, CharSet = CharSet.Ansi)]
    private static extern IntPtr gmb_opt_env(string name);

    private const string RuntimeLibName = "gmb_runtime_core";

    [DllImport(RuntimeLibName, EntryPoint = "gmb_opt_resolve_after_env", CallingConvention = CallingConvention.Cdecl)]
    private static extern int gmb_opt_resolve_after_env([MarshalAs(UnmanagedType.LPUTF8Str)] string? name,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? baseDir, byte[] outBuf, int cap);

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
        try
        {
            var buf = new byte[4096];
            if (gmb_opt_resolve_after_env(name ?? "", AppContext.BaseDirectory, buf, buf.Length) != 0)
            {
                var n = Array.IndexOf(buf, (byte)0);
                if (n < 0) n = buf.Length;
                return System.Text.Encoding.UTF8.GetString(buf, 0, n);
            }
        }
        catch
        {
            /* lib non caricata: fallback ambiente */
        }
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

    /* Lettura INDIPENDENTE dei settings condivisi: sezione `engine` di app.settings.json
     * (dir eseguibile) → app (CWD) → system (CWD) → system (dir eseguibile). Ordine di
     * precedenza, chiave vuota, ricerca e sentinella vivono nel runtime C
     * (`gmb_opt_settings_lookup`): qui solo il buffer. */
}
