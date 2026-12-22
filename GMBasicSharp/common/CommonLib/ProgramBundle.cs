// ProgramBundle.cs — il pacchetto MINIMO che rende eseguibile un programma compilato su una
// macchina SENZA compilatore.
//
// PERCHÉ. Un `.bas` compilato viene distribuito da solo: chi lo riceve non ha GMBasic installato,
// non ha il repo, non ha `shared/settings/`. Se l'eseguibile non porta con sé i file che gli
// servono, si avvia e non sa né leggere i settings né disegnare un font.
//
// COSA COPIA (accanto all'eseguibile):
//   app.settings.json  ← MERGE fra i settings condivisi e l'`app.settings.json` del programma,
//                        ridotto alle sole sezioni che il RUNTIME legge (vedi RuntimeSections).
//                        L'app vince chiave per chiave sulle chiavi comuni.
//   Resources/*        ← font (font.ttf Cascadia, Sixtyfour) e sprite
//
// PERCHÉ NON SI DISTRIBUISCE `system.settings.json`. Quel file è il default GLOBALE del
// COMPILATORE e dell'app: contiene `compiler` (cc/cflags/ldflags), `importFolders`,
// `defaultNamespaces`, `libraryFolders`, `defaultProjectsFolder` — roba che serve a compilare,
// non a eseguire. Il compilato non deve portarsela dietro (e non deve poterla "ereditare" per
// sbaglio: se un domani cambiano i default, un binario vecchio non deve cambiare comportamento).
// Restano SOLO le sezioni che il runtime legge davvero: `paths`, `consoleConfiguration`, `engine`.
//
// COME LI TROVA IL RUNTIME: `pr_load` (C) e `GmbiPaths`/`GmbEnv` (C#) guardano la cartella
// dell'eseguibile per primi, quindi il programma distribuito usa i SUOI file.
//
// REGOLA: vale per OGNI modalità di compilazione — anche quella «senza librerie».

using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace CommonLib;

public static class ProgramBundle
{
    /// <summary>Le sole sezioni di settings lette a RUNTIME (verificate nel codice):
    /// `paths` (GmbiPaths / pr_load), `consoleConfiguration` (console/font: gmb_console.c,
    /// gmb_settings.c), `engine` (gmb_opts.c / GmbEnv). Tutto il resto è del compilatore.</summary>
    public static readonly string[] RuntimeSections = ["paths", "consoleConfiguration", "engine"];

    /// <summary>Scrive accanto all'eseguibile i settings minimi uniti e gli asset.
    /// Ritorna l'elenco dei file scritti/aggiornati (per il log del compilatore).</summary>
    public static IReadOnlyList<string> CopyNextTo(string outputDir, string basFile, Action<string>? log = null,
                                                   string? exePath = null)
    {
        var written = new List<string>();
        if (string.IsNullOrWhiteSpace(outputDir)) return written;
        if (!FileSystemUtilsNative.MkdirP(outputDir))
            throw new IOException($"Impossibile creare la cartella di output: {outputDir}");

        // app.settings.json DEL PROGRAMMA (serve ai settings minimi e ai cervelli dichiarati)
        string? appPath = null;
        try
        {
            var srcDir = Path.GetDirectoryName(Path.GetFullPath(basFile));
            if (!string.IsNullOrEmpty(srcDir)) appPath = Path.Combine(srcDir, "app.settings.json");
        }
        catch { /* percorso virtuale */ }

        // 1) Settings: shared/settings/system.settings.json ∩ (override) app.settings.json del
        //    programma → SOLO le sezioni di runtime, in un unico `app.settings.json`.
        try
        {
            var sysPath = Path.Combine(GmbiPaths.SharedConfigDir, "system.settings.json");
            var merged = BuildRuntimeSettings(sysPath, appPath);
            var dest = Path.Combine(outputDir, "app.settings.json");
            // Mai sovrascrivere l'ORIGINE (quando la cartella di output è quella del sorgente).
            if (merged != null && (appPath is null || !SamePath(dest, appPath)))
            {
                var json = merged.ToJsonString(new JsonSerializerOptions { WriteIndented = true });
                WriteIfChanged(dest, json, written, log);
            }
        }
        catch (Exception ex) { log?.Invoke($"[bundle] settings non generati: {ex.Message}"); }

        // 2) Resources/: font e sprite. Pochi file (688 KB), ma un eseguibile senza font non
        //    disegna nulla: si copia la cartella intera invece di indovinare cosa usa il programma.
        try
        {
            var resSrc = GmbiPaths.SharedResourcesDir;
            if (FileSystemUtilsNative.DirExists(resSrc))
            {
                var resDst = Path.Combine(outputDir, "Resources");
                AddCopiedLines(FileSystemUtilsNative.CopyTopFilesNewer(resSrc, resDst), written, log);
            }
        }
        catch { /* niente asset condivisi: si compila comunque */ }

        // 3) CERVELLI. Il manifest (metadati, pochi KB) va accanto all'eseguibile in
        //    `settings/brains-manifest.json`: `gmb_paths_brains_manifest` lo legge PRIMA di
        //    quello del checkout, quindi il programma distribuito sa cosa può scaricare.
        //    L'indice `<exe>.brains.txt` elenca i cervelli DICHIARATI dal programma
        //    (`"brains": ["nome[@versione]"]` nel suo app.settings.json): `gmbbrains`
        //    li porta in `<exe>/brains`, dove la risoluzione li trova senza rete.
        try
        {
            var manifestSrc = Path.Combine(GmbiPaths.SharedConfigDir, "brains-manifest.json");
            string? manifestDst = null;
            if (FileSystemUtilsNative.FileExists(manifestSrc))
            {
                var settingsDst = Path.Combine(outputDir, "settings");
                manifestDst = Path.Combine(settingsDst, "brains-manifest.json");
                CopyIfNewer(manifestSrc, manifestDst, written, log);
            }
            if (appPath is not null && FileSystemUtilsNative.FileExists(appPath))
            {
                var index = Path.Combine(outputDir, "brains.txt");
                if (NativeBrains.EmitIndex(appPath, manifestDst, index))
                {
                    written.Add(index);
                    log?.Invoke($"[bundle] indice cervelli -> {index}");
                    if (!string.IsNullOrEmpty(exePath))
                    {
                        var beside = exePath + ".brains.txt";
                        if (FileSystemUtilsNative.CopyFile(index, beside, true) == 0) written.Add(beside);
                    }
                }
            }
        }
        catch (Exception ex) { log?.Invoke($"[bundle] cervelli non indicizzati: {ex.Message}"); }

        // 4) FIXTURE dichiarate dal programma (`"fixtures": ["markets"]`): il COMPILATORE le
        //    assicura PRIMA di eseguire, sempre in `shared/samples/Fixtures/<nome>/` (manifest in
        //    shared/settings). Best-effort: senza rete il programma fallirà sulla fixture
        //    mancante, non qui.
        try
        {
            if (appPath is not null && FileSystemUtilsNative.FileExists(appPath))
            {
                var n = NativeFixtures.EnsureDeclared(appPath);
                if (n > 0) log?.Invoke($"[bundle] fixture scaricate: {n}");
            }
        }
        catch (Exception ex) { log?.Invoke($"[bundle] fixture non scaricate: {ex.Message}"); }

        // 5) SKILLS + PLUGINS dichiarati dal programma (`"skills": ["board"], "plugins":
        //    ["web-fetch"]` nel suo app.settings.json). Sono CONTENUTO (markdown + eventuale
        //    .bas del plugin): un eseguibile spedito senza di essi si avvia con l'agente privo
        //    di capacità — `AI.SKILLSLIST()` vuota, nessun tool. Si copiano dall'archivio
        //    configurato (`GmbiPaths.SkillsDir` / `PluginsDir`, nel monorepo `shared/skills`,
        //    `shared/plugins`) in `<outputDir>/skills` e `<outputDir>/plugins`, che è
        //    esattamente dove il runtime li cerca (`<root>/skills`, `pr_shared_or_root`).
        //    NIENTE copia implicita dell'archivio INTERO: 161 skill sono prompt, non servono
        //    tutte e dichiararle è una scelta del programma (stesso schema di `"fixtures"`).
        try
        {
            var n = 0;
            n += CopyDeclared(ReadDeclaredNames(appPath, "skills"), GmbiPaths.SkillsDir, outputDir, "skills", written, log);
            n += CopyDeclared(ReadDeclaredNames(appPath, "plugins"), GmbiPaths.PluginsDir, outputDir, "plugins", written, log);
            if (n > 0) log?.Invoke($"[bundle] skills/plugins dichiarati: {n} file");
        }
        catch (Exception ex) { log?.Invoke($"[bundle] skills/plugins non copiati: {ex.Message}"); }

        // 6) CONFIG del programma (`<out>/config/`): qui il compilato trova i file che legge a
        //    RUNTIME e che non può rigenerare da sé. Due sorgenti, in quest'ordine:
        //      a) `<cartella del programma>/config/<nome>` — config PROPRIA dell'app (vince);
        //      b) `shared/settings/<nome>` — SEED del compilatore.
        //    `providers.json` è SEMPRE spedito (1,4 KB): `AI.PROVIDERS()` e le operazioni sui
        //    provider lo leggono, e senza né file né seed la gamba C# rispondeva con un'eccezione.
        //    Gli altri si DICHIARANO (`"config": ["mcp.json"]`): un file che il programma non usa
        //    non si distribuisce — e un `mcp.json`/`ai.json` di sviluppo conterrebbe i percorsi
        //    della macchina che ha compilato.
        try
        {
            var cfgDst = Path.Combine(outputDir, "config");
            var appCfgSrc = appPath is not null ? Path.Combine(Path.GetDirectoryName(appPath) ?? "", "config") : null;
            var wanted = ReadConfigNames(appPath);
            foreach (var name in wanted)
            {
                string? src = null;
                if (appCfgSrc is not null)
                {
                    var own = Path.Combine(appCfgSrc, name);
                    if (FileSystemUtilsNative.FileExists(own)) src = own;
                }
                if (src is null)
                {
                    var seed = Path.Combine(GmbiPaths.SharedConfigDir, name);
                    if (FileSystemUtilsNative.FileExists(seed)) src = seed;
                }
                if (src is null)
                {
                    if (name != "providers.json") log?.Invoke($"[bundle] config '{name}' non trovato (né in app/config né in shared/settings)");
                    continue;
                }
                CopyIfNewer(src, Path.Combine(cfgDst, name), written, null);
            }
        }
        catch (Exception ex) { log?.Invoke($"[bundle] config non copiata: {ex.Message}"); }

        return written;
    }

    /// <summary>Copia in <c>&lt;outputDir&gt;/&lt;kind&gt;/&lt;nome&gt;</c> le cartelle elencate
    /// dalla chiave <paramref name="key"/> dell'<c>app.settings.json</c> (<c>"skills": ["board"]</c>).
    /// Solo i DICHIARATI: l'archivio intero non si distribuisce. Ritorna i file copiati; una voce
    /// assente dall'archivio è un warning, non un errore (il programma gira lo stesso).</summary>
    private static int CopyDeclared(IReadOnlyList<string> names, string srcRoot, string outputDir,
                                    string kind, List<string> written, Action<string>? log)
    {
        var n = 0;
        foreach (var name in names)
        {
            var src = Path.Combine(srcRoot, name);
            if (!FileSystemUtilsNative.DirExists(src))
            {
                log?.Invoke($"[bundle] {kind} '{name}' non trovato in {srcRoot}: non copiato");
                continue;
            }
            var dstRoot = Path.Combine(outputDir, kind, name);
            n += AddCopiedLines(FileSystemUtilsNative.CopyTreeNewer(src, dstRoot), written, null);
        }
        return n;
    }

    private static int AddCopiedLines(string? lines, List<string> written, Action<string>? log)
    {
        if (string.IsNullOrEmpty(lines)) return 0;
        var n = 0;
        foreach (var line in lines.Split('\n', StringSplitOptions.RemoveEmptyEntries))
        {
            written.Add(line);
            log?.Invoke($"[bundle] {Path.GetFileName(line)}");
            n++;
        }
        return n;
    }

    /// <summary>Unisce le sezioni di RUNTIME di `system` e `app` (l'app vince chiave per chiave).
    /// null se non esiste nessuno dei due file. Merge JSONC nel runtime C
    /// (`gmb_settingsabi_build_runtime_settings`); qui resta solo la conversione in JsonObject.</summary>
    public static JsonObject? BuildRuntimeSettings(string? systemPath, string? appPath)
    {
        var p = ProgramBundleNative.BuildRuntimeSettings(systemPath, appPath);
        if (p == IntPtr.Zero) return null;
        try
        {
            var json = Marshal.PtrToStringUTF8(p);
            return json is null ? null : JsonNode.Parse(json) as JsonObject;
        }
        finally { ProgramBundleNative.Free(p); }
    }

    private static string[] ReadStringArray(string? path, string key)
    {
        if (ProgramBundleNative.ReadStringArray(path, key, out var ptr, out var count) == 0
            || ptr == IntPtr.Zero || count <= 0)
        {
            if (ptr != IntPtr.Zero) ProgramBundleNative.FreeStrings(ptr, count > 0 ? count : 0);
            return [];
        }
        try { return DecodeNativeStrings(ptr, count); }
        finally { ProgramBundleNative.FreeStrings(ptr, count); }
    }

    private static string[] ReadDeclaredNames(string? appPath, string key)
    {
        if (ProgramBundleNative.BundleDeclaredNames(appPath, key, out var ptr, out var count) == 0
            || ptr == IntPtr.Zero || count <= 0)
        {
            if (ptr != IntPtr.Zero) ProgramBundleNative.FreeStrings(ptr, count > 0 ? count : 0);
            return [];
        }
        try { return DecodeNativeStrings(ptr, count); }
        finally { ProgramBundleNative.FreeStrings(ptr, count); }
    }

    private static string[] ReadConfigNames(string? appPath)
    {
        if (ProgramBundleNative.BundleConfigNames(appPath, out var ptr, out var count) == 0
            || ptr == IntPtr.Zero || count <= 0)
        {
            if (ptr != IntPtr.Zero) ProgramBundleNative.FreeStrings(ptr, count > 0 ? count : 0);
            return ["providers.json"];
        }
        try { return DecodeNativeStrings(ptr, count); }
        finally { ProgramBundleNative.FreeStrings(ptr, count); }
    }

    private static string[] DecodeNativeStrings(IntPtr ptr, int count)
    {
        var result = new string[count];
        for (var i = 0; i < count; i++)
        {
            var p = Marshal.ReadIntPtr(ptr, i * IntPtr.Size);
            result[i] = p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
        }
        return result;
    }

    private static bool SamePath(string a, string b)
        => FileSystemUtilsNative.SamePath(a, b);

    private static void WriteIfChanged(string dst, string content, List<string> written, Action<string>? log)
    {
        try
        {
            var rc = FileSystemUtilsNative.WriteIfChanged(dst, System.Text.Encoding.UTF8.GetBytes(content));
            if (rc < 0) { log?.Invoke($"[bundle] non scritto {dst}"); return; }
            if (rc == 0) return;
            written.Add(dst);
            log?.Invoke($"[bundle] {Path.GetFileName(dst)}");
        }
        catch (Exception ex) { log?.Invoke($"[bundle] non scritto {dst}: {ex.Message}"); }
    }

    private static void CopyIfNewer(string src, string dst, List<string> written, Action<string>? log)
    {
        try
        {
            var rc = FileSystemUtilsNative.CopyIfNewer(src, dst);
            if (rc < 0) { log?.Invoke($"[bundle] non copiato {src}"); return; }
            if (rc == 0) return;
            written.Add(dst);
            log?.Invoke($"[bundle] {Path.GetFileName(dst)}");
        }
        catch (Exception ex) { log?.Invoke($"[bundle] non copiato {src}: {ex.Message}"); }
    }
}
