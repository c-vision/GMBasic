// FILE: tests/GMBASIC.IlBackend.Tests/FirstUseBootstrapCBackedTests.cs
// Verifica la ricerca gmbadmin e il marker di primo uso sul runtime C (gmb_first_use_* in libgmb_boot).
using System.Reflection;
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class FirstUseBootstrapCBackedTests
{
    private static string? FindAdminIn(string appBase, string? pathEnv)
    {
        var m = typeof(FirstUseBootstrap).GetMethod("FindAdminIn",
            BindingFlags.Static | BindingFlags.NonPublic)!;
        return (string?)m.Invoke(null, new object?[] { appBase, pathEnv });
    }

    [Fact]
    public void FindAdmin_Layout_Relativi_E_Path_Sul_C()
    {
        var root = Path.Combine(Path.GetTempPath(), "gmb_first_use_" + Guid.NewGuid().ToString("N"));
        try
        {
            // layout "." accanto alla base
            var baseDir = Path.Combine(root, "app");
            Directory.CreateDirectory(baseDir);
            var direct = Path.Combine(baseDir, "gmbadmin");
            File.WriteAllText(direct, "");
            Assert.Equal(Path.GetFullPath(direct), Path.GetFullPath(FindAdminIn(baseDir, "")!));

            // layout "bin" e risalita: prima `.` non esiste, vince `bin`
            var nestedBase = Path.Combine(root, "deploy");
            Directory.CreateDirectory(Path.Combine(nestedBase, "bin"));
            var viaBin = Path.Combine(nestedBase, "bin", "gmbadmin");
            File.WriteAllText(viaBin, "");
            Assert.Equal(Path.GetFullPath(viaBin), Path.GetFullPath(FindAdminIn(nestedBase, "")!));

            // layout "../gmbadmin" (albero sorgente)
            var child = Path.Combine(root, "src", "child");
            Directory.CreateDirectory(Path.Combine(root, "src", "gmbadmin"));
            Directory.CreateDirectory(child);
            var viaParent = Path.Combine(root, "src", "gmbadmin", "gmbadmin");
            File.WriteAllText(viaParent, "");
            Assert.Equal(Path.GetFullPath(viaParent), Path.GetFullPath(FindAdminIn(child, "")!));

            // PATH quando nessun layout relativo matcha
            var pathDir = Path.Combine(root, "pathbin");
            Directory.CreateDirectory(pathDir);
            var viaPath = Path.Combine(pathDir, "gmbadmin");
            File.WriteAllText(viaPath, "");
            var emptyBase = Path.Combine(root, "empty");
            Directory.CreateDirectory(emptyBase);
            var pathEnv = string.Join(Path.PathSeparator, new[] { "", Path.Combine(root, "no-such"), pathDir });
            Assert.Equal(Path.GetFullPath(viaPath), Path.GetFullPath(FindAdminIn(emptyBase, pathEnv)!));

            Assert.Null(FindAdminIn(emptyBase, ""));
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void Args_E_Warning_FirstUse_Sul_C()
    {
        var nativeType = typeof(FirstUseBootstrap).Assembly.GetType("CommonLib.FirstUseBootstrapNative")!;
        var flags = BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public;
        var skip = nativeType.GetMethod("SkipBootstrap", flags)!;
        Assert.True((bool)skip.Invoke(null, new object?[] { new[] { "a", "--no-bootstrap" } })!);
        Assert.False((bool)skip.Invoke(null, new object?[] { new[] { "a", "--no-bootstrap=1" } })!);
        Assert.False((bool)skip.Invoke(null, new object?[] { Array.Empty<string>() })!);

        var missing = (string?)nativeType.GetMethod("AdminMissingWarning", flags)!.Invoke(null, null);
        Assert.Contains("[first-use] gmbadmin non trovato", missing);
        var failed = (string?)nativeType.GetMethod("ExecFailedWarning", flags)!
            .Invoke(null, new object?[] { "boom" });
        Assert.Equal("[first-use] non eseguito: boom — `gmb libs ensure` per il rimedio.", failed);
    }

    [Fact]
    public void Marker_Present_E_Skip_NoBootstrap_Sul_C()
    {
        var m = typeof(FirstUseBootstrap).GetMethod("MarkerPresent",
            BindingFlags.Static | BindingFlags.NonPublic)!;
        var actual = (bool)m.Invoke(null, null)!;
        var cacheRoot = GmbiPaths.LibsCacheRoot;
        var root = Path.GetDirectoryName(cacheRoot.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar)) ?? "";
        var expected = root.Length > 0 && Directory.Exists(root)
            && Directory.EnumerateFileSystemEntries(root, ".first-use-*").Any();
        Assert.Equal(expected, actual);

        // --no-bootstrap: nessuna azione (nessun processo avviato)
        FirstUseBootstrap.EnsureAtFirstUse(["--no-bootstrap"]);
    }
}
