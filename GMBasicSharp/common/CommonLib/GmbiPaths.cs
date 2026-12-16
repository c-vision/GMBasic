// FILE: CommonLib.GmbiPaths.cs
// Facciata C-backed: la risoluzione dei percorsi dati GMBASIC vive nel runtime C condiviso
// (`gmb_paths.c` + `gmb_paths_host_abi.c`), via `GmbiPathsNative.cs`. Qui restano l'API
// pubblica C#, il modello `PathSettings` (letto raw dal C) e i piccoli join host.

namespace CommonLib;

/// <summary>Risolutore unico dei percorsi dati di GMBASIC (mondo C#), sul runtime C.</summary>
public static class GmbiPaths
{
    private static void Init() => GmbiPathsNative.EnsureHost();

    internal static void OverrideConfigDirForTests(string configDir)
    {
        GmbiPathsNative.OverrideConfigDir(configDir);
    }

    internal static void ResetConfigDirOverrideForTests()
    {
        GmbiPathsNative.ResetConfigDirOverride();
    }

    public static string HomeRoot { get { Init(); return GmbiPathsNative.HomeRoot(); } }

    public static string RepoRoot { get { Init(); return GmbiPathsNative.RepoRoot(); } }
    public static string SettingsFile { get { Init(); return GmbiPathsNative.SettingsFile(); } }
    public static PathSettings Paths
    {
        get
        {
            Init();
            return new PathSettings
            {
                ConfigDir = GmbiPathsNative.Raw("configDir"),
                SkillsDir = GmbiPathsNative.Raw("skillsDir"),
                PluginsDir = GmbiPathsNative.Raw("pluginsDir"),
                LogsDir = GmbiPathsNative.Raw("logsDir"),
                RagDir = GmbiPathsNative.Raw("ragDir"),
                GraphsDir = GmbiPathsNative.Raw("graphsDir"),
                BrainsDir = GmbiPathsNative.Raw("brainsDir"),
                BrainsExportsDir = GmbiPathsNative.Raw("brainsExportsDir"),
                LibsDir = GmbiPathsNative.Raw("libsDir"),
                PackagesDir = GmbiPathsNative.Raw("packagesDir"),
                TempDir = GmbiPathsNative.Raw("tempDir"),
                AbiDir = GmbiPathsNative.Raw("abiDir"),
                LibsCacheDir = GmbiPathsNative.Raw("libsCacheDir"),
            };
        }
    }

    public static string ConfigDir { get { Init(); return GmbiPathsNative.ConfigDir(); } }
    public static string SkillsDir { get { Init(); return GmbiPathsNative.SkillsDir(); } }
    public static string PluginsDir { get { Init(); return GmbiPathsNative.PluginsDir(); } }
    public static string LogsDir { get { Init(); return GmbiPathsNative.LogsDir(); } }
    public static string RagDir { get { Init(); return GmbiPathsNative.RagDir(); } }
    public static string GraphsDir { get { Init(); return GmbiPathsNative.GraphsDir(); } }
    public static string BrainsDir { get { Init(); return GmbiPathsNative.BrainsDir(); } }
    public static string BrainsExportsDir { get { Init(); return GmbiPathsNative.BrainsExportsDir(); } }
    public static string LibsDir { get { Init(); return GmbiPathsNative.LibsDir(); } }
    public static string LibsCacheRoot { get { Init(); return GmbiPathsNative.LibsCacheRoot(); } }
    public static string LibsCacheDir(string rid) => Path.Combine(LibsCacheRoot, rid);
    public static string PackagesDir { get { Init(); return GmbiPathsNative.PackagesDir(); } }
    public static string? AbiDir { get { Init(); return GmbiPathsNative.AbiDir(); } }
    public static string RepoLibsDir { get { Init(); return GmbiPathsNative.RepoLibsDir(RepoRoot); } }
    public static string SharedConfigDir { get { Init(); return GmbiPathsNative.SharedConfigDir(RepoRoot); } }
    public static string SharedSamplesRoot { get { Init(); return GmbiPathsNative.SharedSamplesRoot(RepoRoot); } }
    public static string SharedResourcesDir { get { Init(); return GmbiPathsNative.SharedResourcesDir(RepoRoot); } }

    public static string MlDir(string rid) => ComponentDir("ml", rid);
    public static string ChromiumDir(string rid) => ComponentDir("chromium", rid);
    public static string ObscuraDir(string rid) => ComponentDir("obscura", rid);
    public static string OcrDir(string rid) => ComponentDir("ocr", rid);
    private static string ComponentDir(string comp, string rid)
    {
        Init();
        return GmbiPathsNative.ComponentDir(comp, rid);
    }

    public static string TempDir { get { Init(); return GmbiPathsNative.TempDir(); } }

    public static string AiConfigFile => Path.Combine(ConfigDir, "ai.json");
    public static string ProvidersFile { get { Init(); return GmbiPathsNative.ProvidersFile(); } }
    public static string McpFile { get { Init(); return GmbiPathsNative.McpFile(); } }
    public static string IdeSettingsFile => Path.Combine(ConfigDir, "ide.settings.json");
    public static string VaultsDbFile { get { Init(); return GmbiPathsNative.VaultsDbFile(); } }
    public static string BrainDbFile { get { Init(); return GmbiPathsNative.BrainDbFile(); } }
    public static string BrainsJsonFile { get { Init(); return GmbiPathsNative.BrainsJsonFile(); } }
    public static string RecursiveMasDir { get { Init(); return GmbiPathsNative.RecursiveMasDir(); } }

    public static string SkillsMarketplacesDir { get { Init(); return GmbiPathsNative.SkillsMarketplacesDir(); } }
    public static string PluginsMarketplacesDir { get { Init(); return GmbiPathsNative.PluginsMarketplacesDir(); } }
    public static string KvSwapDir { get { Init(); return GmbiPathsNative.KvSwapDir(); } }

    public static void ResetCache() => GmbiPathsNative.ResetCache();

    public static string LocalPackagesDir { get { Init(); return GmbiPathsNative.LocalPackagesDir(); } }

    public static IReadOnlyList<string> PackagesSearchPath()
    {
        var local = LocalPackagesDir;
        var cache = PackagesDir;
        return string.Equals(Path.GetFullPath(local), Path.GetFullPath(cache), StringComparison.OrdinalIgnoreCase)
            ? new[] { cache }
            : new[] { local, cache };
    }

    public static string DiscoverRepoRoot() => GmbiPathsNative.DiscoverRepoRoot();
    public static bool IsSourceCheckout(string root) => GmbiPathsNative.IsSourceCheckout(root);
    public static string PackagesDirFor(string root, string? configured) => GmbiPathsNative.PackagesDirFor(root, configured);
    public static string LocateSettingsFile(string root) => GmbiPathsNative.LocateSettingsFile(root);
    public static string Expand(string path) => path is null ? path! : GmbiPathsNative.Expand(path);
}
