// FILE: CommonLib.GmbiPathsNative.cs
// Bridge P/Invoke a gmb_paths_* e gmb_paths_host_* del runtime C condiviso
// (`gmb_paths.c`, `gmb_paths_host_abi.c`): risoluzione percorsi del host C#.

using System;
using System.Runtime.InteropServices;
using System.Text;

namespace CommonLib;

internal static class GmbiPathsNative
{
    private const string Lib = "gmb_runtime_core";

    static GmbiPathsNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(GmbiPathsNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    private static string Utf8(byte[] buf)
    {
        var len = Array.IndexOf(buf, (byte)0);
        if (len < 0) len = buf.Length;
        return Encoding.UTF8.GetString(buf, 0, len);
    }

    private static string Read(Func<byte[], nuint, int> call, int size = 4096)
    {
        var buf = new byte[size];
        call(buf, (nuint)buf.Length);
        return Utf8(buf);
    }

    // ---- hook host + reset ----
    [DllImport(Lib, EntryPoint = "gmb_paths_host_set_root", CallingConvention = CallingConvention.Cdecl)]
    private static extern void HostSetRoot([MarshalAs(UnmanagedType.LPUTF8Str)] string root);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_set_base", CallingConvention = CallingConvention.Cdecl)]
    private static extern void HostSetBase([MarshalAs(UnmanagedType.LPUTF8Str)] string baseDir);

    [DllImport(Lib, EntryPoint = "gmb_paths_reset_cache", CallingConvention = CallingConvention.Cdecl)]
    private static extern void ResetCacheRaw();

    [DllImport(Lib, EntryPoint = "gmb_paths_test_override", CallingConvention = CallingConvention.Cdecl)]
    private static extern void TestOverride([MarshalAs(UnmanagedType.LPUTF8Str)] string? key,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? dir);

    [DllImport(Lib, EntryPoint = "gmb_paths_raw", CallingConvention = CallingConvention.Cdecl)]
    private static extern int Raw([MarshalAs(UnmanagedType.LPUTF8Str)] string key, byte[] buf, nuint cap);

    // ---- host API ----
    [DllImport(Lib, EntryPoint = "gmb_paths_host_discover_root", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostDiscoverRoot([MarshalAs(UnmanagedType.LPUTF8Str)] string start, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_is_source_checkout", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostIsSourceCheckout([MarshalAs(UnmanagedType.LPUTF8Str)] string root);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_locate_settings", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostLocateSettings([MarshalAs(UnmanagedType.LPUTF8Str)] string root,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string appBase, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_repo_libs_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostRepoLibsDir([MarshalAs(UnmanagedType.LPUTF8Str)] string root, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_shared_config_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostSharedConfigDir([MarshalAs(UnmanagedType.LPUTF8Str)] string root,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string appBase, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_shared_samples_root", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostSharedSamplesRoot([MarshalAs(UnmanagedType.LPUTF8Str)] string root, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_shared_resources_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostSharedResourcesDir([MarshalAs(UnmanagedType.LPUTF8Str)] string root,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string appBase, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_packages_dir_for", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostPackagesDirFor([MarshalAs(UnmanagedType.LPUTF8Str)] string root,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? configured, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_packages_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostPackagesDir(byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_local_packages_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostLocalPackagesDir([MarshalAs(UnmanagedType.LPUTF8Str)] string appBase, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_packages_search", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostPackagesSearch(byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_libs_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostLibsDir(byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_libs_cache_dir_for", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostLibsCacheDirFor([MarshalAs(UnmanagedType.LPUTF8Str)] string rid,
        byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_abi_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostAbiDir(byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_component_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostComponentDir([MarshalAs(UnmanagedType.LPUTF8Str)] string comp,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string rid, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_expand", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostExpand([MarshalAs(UnmanagedType.LPUTF8Str)] string path, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_paths_host_home_root", CallingConvention = CallingConvention.Cdecl)]
    private static extern int HostHomeRoot(byte[] buf, nuint cap);

    // ---- gmb_paths_* (path del runtime) ----
    [DllImport(Lib, EntryPoint = "gmb_paths_repo_root", CallingConvention = CallingConvention.Cdecl)]
    private static extern int P_repo_root(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_settings_file", CallingConvention = CallingConvention.Cdecl)]
    private static extern int P_settings_file(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_config_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_config_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_skills_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_skills_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_plugins_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_plugins_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_logs_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_logs_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_rag_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_rag_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_graphs_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_graphs_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_brains_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_brains_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_brains_exports_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_brains_exports_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_libs_cache_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_libs_cache_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_temp_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_temp_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_skills_marketplaces_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_skills_marketplaces_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_plugins_marketplaces_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_plugins_marketplaces_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_kvswap_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_kvswap_dir(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_vaults_db", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_vaults_db(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_brain_db", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_brain_db(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_brains_json", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_brains_json(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_providers_json", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_providers_json(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_mcp_json", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_mcp_json(byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_paths_recursivemas_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern void P_recursivemas_dir(byte[] buf, nuint cap);

    private static readonly object HostLock = new();
    private static bool _hostReady;
    private static string? _appBase;

    internal static void EnsureHost()
    {
        if (_hostReady) return;
        lock (HostLock)
        {
            if (_hostReady) return;
            var baseDir = AppContext.BaseDirectory;
            _appBase = baseDir;
            HostSetBase(baseDir);
            var root = Read((b, c) => HostDiscoverRoot(baseDir, b, c));
            HostSetRoot(root);
            _hostReady = true;
        }
    }

    private static string AppBase => _appBase ?? AppContext.BaseDirectory;

    internal static void ResetCache()
    {
        EnsureHost();
        ResetCacheRaw();
    }

    internal static void OverrideConfigDir(string dir)
    {
        EnsureHost();
        TestOverride("configDir", dir);
        ResetCacheRaw();
    }

    internal static void ResetConfigDirOverride()
    {
        EnsureHost();
        TestOverride("configDir", null);
        ResetCacheRaw();
    }

    internal static string? Raw(string key)
    {
        var buf = new byte[4096];
        return Raw(key, buf, (nuint)buf.Length) != 0 ? Utf8(buf) : null;
    }

    internal static string HomeRoot() => Read((b, c) => HostHomeRoot(b, c));
    internal static string RepoRoot() => Read((b, c) => P_repo_root(b, c));
    internal static string SettingsFile() => Read((b, c) => P_settings_file(b, c));
    internal static string ConfigDir() => Read((b, c) => { P_config_dir(b, c); return 0; });
    internal static string SkillsDir() => Read((b, c) => { P_skills_dir(b, c); return 0; });
    internal static string PluginsDir() => Read((b, c) => { P_plugins_dir(b, c); return 0; });
    internal static string LogsDir() => Read((b, c) => { P_logs_dir(b, c); return 0; });
    internal static string RagDir() => Read((b, c) => { P_rag_dir(b, c); return 0; });
    internal static string GraphsDir() => Read((b, c) => { P_graphs_dir(b, c); return 0; });
    internal static string BrainsDir() => Read((b, c) => { P_brains_dir(b, c); return 0; });
    internal static string BrainsExportsDir() => Read((b, c) => { P_brains_exports_dir(b, c); return 0; });
    internal static string LibsCacheRoot() => Read((b, c) => { P_libs_cache_dir(b, c); return 0; });
    internal static string TempDir() => Read((b, c) => { P_temp_dir(b, c); return 0; });
    internal static string SkillsMarketplacesDir() => Read((b, c) => { P_skills_marketplaces_dir(b, c); return 0; });
    internal static string PluginsMarketplacesDir() => Read((b, c) => { P_plugins_marketplaces_dir(b, c); return 0; });
    internal static string KvSwapDir() => Read((b, c) => { P_kvswap_dir(b, c); return 0; });
    internal static string VaultsDbFile() => Read((b, c) => { P_vaults_db(b, c); return 0; });
    internal static string BrainDbFile() => Read((b, c) => { P_brain_db(b, c); return 0; });
    internal static string BrainsJsonFile() => Read((b, c) => { P_brains_json(b, c); return 0; });
    internal static string ProvidersFile() => Read((b, c) => { P_providers_json(b, c); return 0; });
    internal static string McpFile() => Read((b, c) => { P_mcp_json(b, c); return 0; });
    internal static string RecursiveMasDir() => Read((b, c) => { P_recursivemas_dir(b, c); return 0; });

    internal static string LibsDir() => Read((b, c) => { HostLibsDir(b, c); return 0; });
    internal static string LibsCacheDirFor(string rid) => Read((b, c) => { HostLibsCacheDirFor(rid, b, c); return 0; });
    internal static string PackagesDir() => Read((b, c) => { HostPackagesDir(b, c); return 0; });
    internal static string LocalPackagesDir() => Read((b, c) => { HostLocalPackagesDir(AppBase, b, c); return 0; });
    internal static string PackagesSearchRaw() => Read((b, c) => { HostPackagesSearch(b, c); return 0; }, 8192);
    internal static string? AbiDir()
    {
        var buf = new byte[4096];
        return HostAbiDir(buf, (nuint)buf.Length) != 0 ? Utf8(buf) : null;
    }
    internal static string ComponentDir(string comp, string rid)
        => Read((b, c) => { HostComponentDir(comp, rid, b, c); return 0; });
    internal static string RepoLibsDir(string root) => Read((b, c) => { HostRepoLibsDir(root, b, c); return 0; });
    internal static string SharedConfigDir(string root) => Read((b, c) => { HostSharedConfigDir(root, AppBase, b, c); return 0; });
    internal static string SharedSamplesRoot(string root) => Read((b, c) => { HostSharedSamplesRoot(root, b, c); return 0; });
    internal static string SharedResourcesDir(string root) => Read((b, c) => { HostSharedResourcesDir(root, AppBase, b, c); return 0; });
    internal static string DiscoverRepoRoot() => Read((b, c) => HostDiscoverRoot(AppBase, b, c));
    internal static bool IsSourceCheckout(string root) => HostIsSourceCheckout(root) != 0;
    internal static string PackagesDirFor(string root, string? configured)
        => Read((b, c) => { HostPackagesDirFor(root, configured, b, c); return 0; });
    internal static string LocateSettingsFile(string root)
        => Read((b, c) => { HostLocateSettings(root, AppBase, b, c); return 0; });
    internal static string Expand(string path) => Read((b, c) => { HostExpand(path, b, c); return 0; });
}
