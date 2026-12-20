// FILE: CommonLib.SettingsLoader.cs

using System.Text.Json;
using System.Text.Json.Serialization;
using CommonLib.Screens;

/*
 * SettingsLoader.cs — caricamento e fusione di `system.settings.json` + `app.settings.json`
 * (EffectiveSettings), NEL PROGETTO `CommonLib` così che sia disponibile a TUTTI i pipeline
 * che compilano BASIC: l'Orchestrator (Executor) e i pipeline ISOLATI di `Basic.Pipeline`
 * (pagine BSP, EVAL). Prima questa logica esisteva solo in `Basic.SettingsManager`
 * (progetto Executor): i pipeline isolati non potevano caricarla e compilavano con
 * `ImportFolders = []`, quindi una pagina .bsp non poteva importare NESSUNA libreria
 * BASIC (`IMPORT DASHBOARD` → "Nessuna funzione pubblica ..."). Bug reale trovato
 * verificando `shared/webapp` end-to-end.
 *
 * La logica è UNA: `Basic.SettingsManager.LoadSettings` delega qui (stessa semantica,
 * nessuna copia divergente).
 */

namespace CommonLib;

/// <summary>Caricatore unico delle impostazioni effettive (system + app) per un progetto.</summary>
public static class SettingsLoader
{
    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        PropertyNameCaseInsensitive = true,
        ReadCommentHandling = JsonCommentHandling.Skip,
        AllowTrailingCommas = true,
        Converters = { new JsonStringEnumConverter(JsonNamingPolicy.CamelCase) }
    };

    /// <summary>
    /// Carica le impostazioni per un progetto, fondendo `system.settings` con `app.settings`.
    /// Se il percorso è un FILE viene usata la sua cartella (i chiamanti passano spesso la entry).
    /// </summary>
    public static EffectiveSettings Load(string projectRootDirectory, string? systemSettingsPath = null)
    {
        var projectDir = SettingsLoaderNative.ProjectDir(projectRootDirectory);
        var systemSettings = LoadSystem(projectDir, systemSettingsPath);
        var appSettings = LoadApp(SettingsLoaderNative.FindApp(projectDir));
        return Merge(systemSettings, appSettings);
    }

    /// <summary>Carica `system.settings.json` (esplicito → copia locale → dir dell'eseguibile).</summary>
    public static SystemSettings LoadSystem(string projectRootDirectory, string? explicitPath = null)
    {
        var systemSettingsPath = SettingsLoaderNative.LocateSystem(projectRootDirectory, explicitPath,
            FileSystemUtils.CoreAppPath());
        if (string.IsNullOrEmpty(systemSettingsPath))
            return new SystemSettings();

        try
        {
            var json = File.ReadAllText(systemSettingsPath);
            return JsonSerializer.Deserialize<SystemSettings>(json, JsonOptions) ?? new SystemSettings();
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine(
                $"AVVISO: Impossibile leggere o parsare 'system.settings.json'. Verranno usate le impostazioni predefinite. Errore: {ex.Message}");
            return new SystemSettings();
        }
    }

    /// <summary>Carica `app.settings.json` (null se assente o illeggibile).</summary>
    public static AppSettings? LoadApp(string filePath)
    {
        if (!FileSystemUtilsNative.FileExists(filePath)) return null;
        try
        {
            var json = File.ReadAllText(filePath);
            return JsonSerializer.Deserialize<AppSettings>(json, JsonOptions);
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine(
                $"ERRORE: Impossibile leggere o parsare 'app.settings.json'. Il file verrà ignorato. Errore: {ex.Message}");
            return null;
        }
    }

    private static byte[][] PaletteFromFlat(IntPtr ptr, int count)
    {
        if (ptr == IntPtr.Zero || count <= 0) return [];
        try
        {
            var flat = new byte[count * 3];
            System.Runtime.InteropServices.Marshal.Copy(ptr, flat, 0, flat.Length);
            var result = new byte[count][];
            for (var i = 0; i < count; i++)
                result[i] = [flat[i * 3], flat[i * 3 + 1], flat[i * 3 + 2]];
            return result;
        }
        finally { SettingsLoaderNative.Free(ptr); }
    }

    /// <summary>Merge con `app.settings` che ha la precedenza; risolve le palette in due passate.</summary>
    public static EffectiveSettings Merge(SystemSettings system, AppSettings? app)
    {
        // PASSATA 1: palette custom dichiarate in app.settings.
        if (app?.CustomPalettes != null)
        {
            foreach (var (name, data) in app.CustomPalettes)
            {
                try { PaletteManager.RegisterPalette(name, data); }
                catch (Exception ex)
                {
                    Console.Error.WriteLine($"[AVVISO] Impossibile registrare la palette custom '{name}': {ex.Message}");
                }
            }
        }

        // PASSATA 2: risoluzione delle palette per ogni configurazione console (policy nel C).
        var consoleConfigsToProcess = app?.ConsoleConfiguration ?? system.ConsoleConfiguration;
        var resolvedConsoleConfigs = new List<ScreenConfig>();
        foreach (var config in consoleConfigsToProcess)
        {
            byte[][] finalPalette;
            var inline = config.PaletteData;
            int inlineCount = 0;
            byte[]? inlineFlat = null;
            if (inline is not null)
            {
                inlineCount = inline.Length;
                inlineFlat = new byte[inlineCount * 3];
                for (var i = 0; i < inlineCount; i++)
                {
                    var c = inline[i];
                    if (c is null || c.Length == 0) continue;
                    inlineFlat[i * 3] = c[0];
                    inlineFlat[i * 3 + 1] = c.Length > 1 ? c[1] : (byte)0;
                    inlineFlat[i * 3 + 2] = c.Length > 2 ? c[2] : (byte)0;
                }
            }
            var status = SettingsLoaderNative.ResolvePalette(config.PaletteName, inline is not null ? 1 : 0,
                inlineFlat, inlineCount, out var rgbPtr, out var rgbCount);
            if (status == 2)
                Console.Error.WriteLine(
                    $"[AVVISO] Impossibile registrare la palette inline '{config.PaletteName}'. Verrà usata una palette di default.");
            else if (status == 3)
                Console.Error.WriteLine(
                    $"[AVVISO] Palette '{config.PaletteName}' non trovata. Verrà usata Console.");
            if (status is 0 or 4)
            {
                SettingsLoaderNative.Free(rgbPtr);
                finalPalette = inline ?? [];
            }
            else
            {
                finalPalette = PaletteFromFlat(rgbPtr, rgbCount);
            }
            resolvedConsoleConfigs.Add(config with { ResolvedPalette = finalPalette });
        }

        // I flag del compilatore si SOSTITUISCONO (mai accodati): fusione per-chiave in Resolve.
        var compiler = CompilerSettings.Resolve(system.Compiler, app?.Compiler);

        if (app == null)
        {
            return new EffectiveSettings
            {
                DefaultNamespaces = system.DefaultNamespaces.AsReadOnly(),
                ImportFolders = system.ImportFolders.AsReadOnly(),
                ImportFiles = new List<string>().AsReadOnly(),
                ConsoleConfiguration = resolvedConsoleConfigs.AsReadOnly(),
                LibraryFolders = system.LibraryFolders.AsReadOnly(),
                DefaultProjectsFolder = system.DefaultProjectsFolder,
                Compiler = compiler
            };
        }

        return new EffectiveSettings
        {
            DefaultNamespaces = [.. SettingsLoaderNative.DistinctList(system.DefaultNamespaces),
                                 .. SettingsLoaderNative.DistinctList(app.DefaultNamespaces)],
            ImportFolders = [.. SettingsLoaderNative.DistinctList(system.ImportFolders),
                             .. SettingsLoaderNative.DistinctList(app.ImportFolders)],
            ImportFiles = SettingsLoaderNative.DistinctList(app.ImportFiles),
            ConsoleConfiguration = resolvedConsoleConfigs.AsReadOnly(),
            LibraryFolders = [.. SettingsLoaderNative.DistinctList(system.LibraryFolders),
                              .. SettingsLoaderNative.DistinctList(app.LibraryFolders)],
            DefaultProjectsFolder = system.DefaultProjectsFolder,
            Compiler = compiler
        };
    }
}
