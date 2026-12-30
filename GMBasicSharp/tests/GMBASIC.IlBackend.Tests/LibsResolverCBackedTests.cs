// FILE: tests/GMBASIC.IlBackend.Tests/LibsResolverCBackedTests.cs
// Verifica estrazione entry ZIP e alias linker di LibsResolver sul runtime C (gmb_libs_*).
using System.IO.Compression;
using System.Reflection;
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class LibsResolverCBackedTests
{
    private static string Tmp()
    {
        var d = Path.Combine(Path.GetTempPath(), "gmb_libs_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(d);
        return d;
    }

    [Fact]
    public void ExtractEntry_PreferExtractRoot_Sul_C()
    {
        var root = Tmp();
        try
        {
            var archive = Path.Combine(root, "bundle.zip");
            using (var zip = ZipFile.Open(archive, ZipArchiveMode.Create))
            {
                WriteEntry(zip, "other/libfoo.so", "sbagliato");
                WriteEntry(zip, "pkg/sub/libfoo.so", "contenuto-giusto");
            }
            var dest = Path.Combine(root, "out.so");
            var nativeType = typeof(LibsResolver).Assembly.GetType("CommonLib.LibsResolverNative")!;
            var extract = nativeType.GetMethod("ExtractEntry", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
            var rc = (int)extract.Invoke(null, new object[] { archive, "libfoo.so", "sub", dest })!;
            Assert.Equal(1, rc);
            Assert.Equal("contenuto-giusto", File.ReadAllText(dest));

            var missing = (int)extract.Invoke(null, new object[] { archive, "nope.so", "", dest })!;
            Assert.Equal(0, missing);
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void EnsureAlias_Crea_Symlink_Relativo_Sul_C()
    {
        var root = Tmp();
        try
        {
            var file = Path.Combine(root, "libzstd.1.5.7.dylib");
            File.WriteAllText(file, "x");
            var ensure = typeof(LibsResolver).GetMethod("EnsureLinkerAlias", BindingFlags.Static | BindingFlags.NonPublic)!;
            ensure.Invoke(null, new object[] { file });
            var alias = Path.Combine(root, "libzstd.dylib");
            Assert.True(File.Exists(alias));
            var info = new FileInfo(alias);
            Assert.Equal("libzstd.1.5.7.dylib", info.LinkTarget);

            var plain = Path.Combine(root, "libplain.so");
            File.WriteAllText(plain, "y");
            ensure.Invoke(null, new object[] { plain });
            Assert.False(File.Exists(Path.Combine(root, "libplain.so.so")));
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void Rid_Delega_A_GmbBoot_C()
    {
        Assert.NotEmpty(LibsResolver.Rid());
        Assert.Equal(GmbBoot.Rid(), LibsResolver.Rid());
    }

    [Fact]
    public void GmbBoot_Framework_E_ErrorText_Sul_C()
    {
        Assert.True(GmbBoot.EnsureLoaded());
        var t = typeof(GmbBoot);
        var framework = t.GetField("_framework", BindingFlags.Static | BindingFlags.NonPublic)!.GetValue(null)!;
        var invoke = framework.GetType().GetMethod("Invoke")!;
        var buf = new byte[512];
        Assert.Equal(0, (int)invoke.Invoke(framework,
            new object?[] { "bad/name.dylib", buf, (nuint)buf.Length })!);
        var cErr = t.GetMethod("CErrorText", BindingFlags.Static | BindingFlags.NonPublic)!;
        Assert.Equal("framework 'X' trovato in /p ma non caricabile: boom",
            (string)cErr.Invoke(null, new object?[] { 3, "X", "/p", "boom" })!);
        Assert.Equal("'X' trovata in /p ma non caricabile: boom",
            (string)cErr.Invoke(null, new object?[] { 4, "X", "/p", "boom" })!);
        Assert.Equal("libgmb_boot non disponibile: impossibile scaricare le librerie",
            (string)cErr.Invoke(null, new object?[] { 5, null, null, null })!);
    }

    [Fact]
    public void ImportLegacy_Copia_Dal_Checkout_Sul_C()
    {
        var root = Tmp();
        try
        {
            var rid = "rid-" + Guid.NewGuid().ToString("N");
            var appBase = Path.Combine(root, "app");
            var name = "legacy-" + Guid.NewGuid().ToString("N") + ".dat";
            var srcDir = Path.Combine(appBase, "libs", rid, "tessdata");
            Directory.CreateDirectory(srcDir);
            File.WriteAllText(Path.Combine(srcDir, name), "dal-checkout");

            var destDir = Path.Combine(root, "cache", rid);
            Directory.CreateDirectory(destDir);
            var dest = Path.Combine(destDir, name);

            var dirs = LibsResolver.LegacyDirs(rid).ToArray();
            Assert.Equal(3, dirs.Length);
            Assert.Equal(Path.Combine(GmbiPaths.LibsDir, rid), dirs[0]);
            Assert.Equal(GmbiPaths.RepoLibsDir, dirs[1]);
            Assert.Equal(Path.Combine(FileSystemUtils.CoreAppPath(), "libs", rid), dirs[2]);

            var nativeType = typeof(LibsResolver).Assembly.GetType("CommonLib.LibsResolverNative")!;
            var import = nativeType.GetMethod("ImportLegacy",
                BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
            var ok = ((int Status, string Source, string Tried))import.Invoke(null,
                new object[] { rid, name, dest, appBase })!;
            Assert.Equal(1, ok.Status);
            Assert.Equal("dal-checkout", File.ReadAllText(dest));
            Assert.Contains(name, ok.Source);
            Assert.Equal("", ok.Tried);

            var missing = "missing-" + Guid.NewGuid().ToString("N") + ".dat";
            var nf = ((int Status, string Source, string Tried))import.Invoke(null,
                new object[] { rid, missing, Path.Combine(destDir, missing), appBase })!;
            Assert.Equal(0, nf.Status);
            Assert.Equal("", nf.Source);
            Assert.Contains(Path.Combine(appBase, "libs", rid), nf.Tried);
            Assert.Equal(3, nf.Tried.Split(" · ").Length);
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void CachePath_E_Stato_File_Sul_C()
    {
        var root = Tmp();
        try
        {
            var rid = "rid-" + Guid.NewGuid().ToString("N");
            var expectedDir = Path.Combine(LibsResolver.CacheRoot, rid);
            Assert.Equal(expectedDir, LibsResolver.CacheDir(rid));
            Assert.Equal(expectedDir, GmbiPaths.LibsCacheDir(rid));

            var name = "sub/file-" + Guid.NewGuid().ToString("N") + ".bin";
            var nativeType = typeof(LibsResolver).Assembly.GetType("CommonLib.LibsResolverNative")!;
            var cachePath = nativeType.GetMethod("CachePath",
                BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
            var got = (string?)cachePath.Invoke(null, new object[] { rid, name });
            Assert.Equal(Path.Combine(expectedDir, "sub", Path.GetFileName(name)), got);

            var fileStatus = nativeType.GetMethod("FileStatus",
                BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
            var file = Path.Combine(root, "status.bin");
            Assert.Equal(1, (int)fileStatus.Invoke(null, new object?[] { file, null })!);
            File.WriteAllText(file, "abc");
            Assert.Equal(0, (int)fileStatus.Invoke(null,
                new object?[] { file, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" })!);
            Assert.Equal(2, (int)fileStatus.Invoke(null, new object?[] { file, "0000" })!);

            var manifest = new LibsManifest("test", null, new Dictionary<string, LibsRid>
            {
                [rid] = new LibsRid(null, new Dictionary<string, LibsManifestFile>
                {
                    [name] = new LibsManifestFile("dev", null, null, 10),
                }),
            });
            var states = LibsResolver.Status(manifest, rid);
            Assert.Single(states);
            Assert.Equal(LibsFileStatus.Missing, states[0].Status);
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void Manifest_E_Download_Path_Sul_C()
    {
        Assert.Equal(Path.Combine(GmbiPaths.SharedConfigDir, "libs-manifest.json"),
            LibsResolver.LocalManifestPath);
        Assert.Equal(Path.Combine(AppContext.BaseDirectory, "config", "libs-manifest.json"),
            LibsResolver.ShippedManifestPath);

        var nativeType = typeof(LibsResolver).Assembly.GetType("CommonLib.LibsResolverNative")!;
        var manifestCache = nativeType.GetMethod("ManifestCachePath",
            BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        var downloadsDir = nativeType.GetMethod("DownloadsDir",
            BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        var root = LibsResolver.CacheRoot;
        Assert.Equal(Path.Combine(root, ".manifest.json"),
            (string)manifestCache.Invoke(null, null)!);
        var downloads = Path.Combine(root, ".downloads");
        Assert.Equal(downloads, (string)downloadsDir.Invoke(null, null)!);

        var archive = nativeType.GetMethod("DownloadArchivePath",
            BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        Assert.Equal(Path.Combine(downloads, "grp.zip"),
            (string)archive.Invoke(null, new object?[] { "grp", null })!);
        Assert.Equal(Path.Combine(downloads, "custom.tar.gz"),
            (string)archive.Invoke(null, new object?[] { "grp", "custom.tar.gz" })!);
    }

    [Fact]
    public void FormatSize_Sul_C()
    {
        var nativeType = typeof(LibsResolver).Assembly.GetType("CommonLib.LibsResolverNative")!;
        var fmt = nativeType.GetMethod("FormatSize",
            BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        string Call(long bytes, string? sep)
            => (string)fmt.Invoke(null, new object?[] { bytes, sep })!;
        Assert.Equal("512 B", Call(512, "."));
        Assert.Equal("2 KB", Call(2048, "."));
        Assert.Equal("1.5 MB", Call(1572864, "."));
        Assert.Equal("1,5 MB", Call(1572864, ","));
        Assert.Equal("1.5 MB", Call(1572864, null));
    }

    [Fact]
    public void MessageText_Errori_Log_Sul_C()
    {
        var nativeType = typeof(LibsResolver).Assembly.GetType("CommonLib.LibsResolverNative")!;
        var msg = nativeType.GetMethod("MessageText",
            BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        string Call(int kind, int n = 0, int n2 = 0, string? a = null, string? b = null,
            string? c = null, string? d = null)
            => (string)msg.Invoke(null, new object?[] { kind, n, n2, a, b, c, d })!;
        Assert.Equal("indice non valido: https://x", Call(1, a: "https://x"));
        Assert.Equal("RID 'osx-arm64' assente nell'indice (version 3)",
            Call(5, a: "osx-arm64", b: "3"));
        Assert.Equal("sha256 dell'archivio 'lib.zip' NON valido dopo 3 tentativi " +
            "(asset appena ripubblicato? la CDN può servire i byte vecchi: riprova tra 1-2 minuti)",
            Call(17, n: 3, a: "lib.zip"));
        Assert.Equal("[libs] scarico il gruppo 'runtime' (10 B) — https://u  (tentativo 2/3)",
            Call(26, 2, 3, "runtime", "10 B", "https://u"));
        Assert.Equal("[libs]   40% (4 B/10 B)", Call(27, 40, 0, "4 B", "10 B"));
    }

    [Fact]
    public void ManifestCandidates_Ordine_Sul_C()
    {
        var nativeType = typeof(LibsResolver).Assembly.GetType("CommonLib.LibsResolverNative")!;
        var method = nativeType.GetMethod("ManifestCandidates",
            BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        var got = (string[])method.Invoke(null,
            new object?[] { GmbiPaths.SharedConfigDir, AppContext.BaseDirectory })!;
        Assert.Equal(3, got.Length);
        Assert.Equal(LibsResolver.LocalManifestPath, got[0]);
        Assert.Equal(LibsResolver.ShippedManifestPath, got[1]);
        Assert.Equal(Path.Combine(LibsResolver.CacheRoot, ".manifest.json"), got[2]);
    }

    [Fact]
    public void BaseGroups_Dal_Manifest_Sul_C()
    {
        var nativeType = typeof(LibsResolver).Assembly.GetType("CommonLib.LibsResolverNative")!;
        var baseGroups = nativeType.GetMethod("BaseGroups",
            BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        string[] Call(params string[] groups)
            => (string[])baseGroups.Invoke(null, new object?[] { groups })!;

        Assert.Equal(["support", "core", "engine"], Call("core", "engine", "support"));
        Assert.Equal(["runtime"], Call("runtime", "core"));
        Assert.Equal(["runtime", "ffi"], Call("RUNTIME", "Ffi", "core"));
        Assert.Equal(["support", "core", "engine", "ffi"], Call("support", "ffi"));
    }

    [Fact]
    public void Distinct_E_Partition_Missing_Sul_C()
    {
        var nativeType = typeof(LibsResolver).Assembly.GetType("CommonLib.LibsResolverNative")!;
        var distinct = nativeType.GetMethod("DistinctNames",
            BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        var unique = (string[])distinct.Invoke(null,
            new object?[] { new[] { "b.so", "a.so", "b.so", "c.so", "a.so" } })!;
        Assert.Equal(["b.so", "a.so", "c.so"], unique);

        var partition = nativeType.GetMethod("PartitionMissing",
            BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        var res = ((string[] Groups, int[] DirectCounts, int[] ArchivedCounts, string[] OrderedNames))
            partition.Invoke(null, new object?[]
            {
                new[] { "a1.so", "d1.so", "a2.so", "b1.so", "b2.so" },
                new[] { "CORE", "dev", "core", "CORE", "dev" },
                new[] { 1, 0, 0, 0, 1 },
            })!;
        Assert.Equal(["CORE", "dev"], res.Groups);
        Assert.Equal([1, 1], res.DirectCounts);
        Assert.Equal([2, 1], res.ArchivedCounts);
        Assert.Equal(["a1.so", "a2.so", "b1.so", "b2.so", "d1.so"], res.OrderedNames);
    }

    [Fact]
    public void MissingFiles_Preserva_Ordine_Sul_C()
    {
        var rid = "rid-" + Guid.NewGuid().ToString("N");
        var cacheDir = LibsResolver.CacheDir(rid);
        try
        {
            Directory.CreateDirectory(cacheDir);
            File.WriteAllText(Path.Combine(cacheDir, "a.bin"), "abc");
            File.WriteAllText(Path.Combine(cacheDir, "b.bin"), "bad");
            const string shaAbc = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
            var nativeType = typeof(LibsResolver).Assembly.GetType("CommonLib.LibsResolverNative")!;
            var method = nativeType.GetMethod("MissingFiles",
                BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
            var got = (string[])method.Invoke(null, new object?[]
            {
                rid,
                new[] { "z.bin", "a.bin", "b.bin", "y.bin" },
                new string?[] { null, shaAbc, "0000", null },
            })!;
            Assert.Equal(["z.bin", "b.bin", "y.bin"], got);
        }
        finally { if (Directory.Exists(cacheDir)) Directory.Delete(cacheDir, true); }
    }

    [Fact]
    public void Status_Ordinato_E_Filtrato_Sul_C()
    {
        var rid = "rid-" + Guid.NewGuid().ToString("N");
        var cacheDir = LibsResolver.CacheDir(rid);
        try
        {
            Directory.CreateDirectory(cacheDir);
            File.WriteAllText(Path.Combine(cacheDir, "a.bin"), "abc");
            File.WriteAllText(Path.Combine(cacheDir, "b.bin"), "bad");
            const string shaAbc = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
            var manifest = new LibsManifest("test", null, new Dictionary<string, LibsRid>
            {
                [rid] = new LibsRid(null, new Dictionary<string, LibsManifestFile>
                {
                    ["z.bin"] = new LibsManifestFile("dev", null, null, 10),
                    ["b.bin"] = new LibsManifestFile("core", null, "0000", 3),
                    ["a.bin"] = new LibsManifestFile("core", null, shaAbc, 3),
                }),
            });

            var states = LibsResolver.Status(manifest, rid);
            Assert.Equal(["a.bin", "b.bin", "z.bin"], states.Select(s => s.Name).ToArray());
            Assert.Equal(LibsFileStatus.Cached, states[0].Status);
            Assert.Equal(LibsFileStatus.BadSha, states[1].Status);
            Assert.Equal(LibsFileStatus.Missing, states[2].Status);

            var nativeType = typeof(LibsResolver).Assembly.GetType("CommonLib.LibsResolverNative")!;
            var scan = nativeType.GetMethod("ScanStatus",
                BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
            var filtered = ((string[] Names, int[] Statuses))scan.Invoke(null, new object?[]
            {
                rid,
                new[] { "z.bin", "b.bin", "a.bin" },
                new[] { "dev", "core", "core" },
                new string?[] { null, "0000", shaAbc },
                new[] { "CORE" },
            })!;
            Assert.Equal(["a.bin", "b.bin"], filtered.Names);
            Assert.Equal([0, 2], filtered.Statuses);

            var none = ((string[] Names, int[] Statuses))scan.Invoke(null, new object?[]
            {
                rid,
                new[] { "a.bin" },
                new[] { "core" },
                new string?[] { shaAbc },
                Array.Empty<string>(),
            })!;
            Assert.Empty(none.Names);
            Assert.Empty(none.Statuses);
        }
        finally { if (Directory.Exists(cacheDir)) Directory.Delete(cacheDir, true); }
    }

    [Fact]
    public void GroupFiles_E_Groups_Sul_C()
    {
        var rid = "rid-" + Guid.NewGuid().ToString("N");
        var manifest = new LibsManifest("test", null, new Dictionary<string, LibsRid>
        {
            [rid] = new LibsRid(
                new Dictionary<string, LibsGroup>
                {
                    ["core"] = new LibsGroup("files", "v1", null),
                    ["dev"] = new LibsGroup(null, null, null),
                },
                new Dictionary<string, LibsManifestFile>
                {
                    ["a.so"] = new LibsManifestFile("core", null, null, 5),
                    ["b.so"] = new LibsManifestFile("CORE", null, null, 3),
                    ["z.so"] = new LibsManifestFile("Core", null, null, 10),
                    ["d.bin"] = new LibsManifestFile("dev", null, null, 7),
                })
        });

        Assert.Equal(["a.so", "b.so", "z.so"],
            LibsResolver.GroupFiles(manifest, rid, "CORE").ToArray());
        Assert.Empty(LibsResolver.GroupFiles(manifest, rid, "missing"));

        var groups = LibsResolver.Groups(manifest, rid);
        Assert.Equal(2, groups.Count);
        Assert.Equal(("core", 3, 18L, "files", (string?)"v1"), groups[0]);
        Assert.Equal(("dev", 1, 7L, "github-release", (string?)null), groups[1]);
    }

    private static void WriteEntry(ZipArchive zip, string name, string content)
    {
        var e = zip.CreateEntry(name);
        using var w = new StreamWriter(e.Open());
        w.Write(content);
    }
}
