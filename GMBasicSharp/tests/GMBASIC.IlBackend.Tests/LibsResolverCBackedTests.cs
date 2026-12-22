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

    private static void WriteEntry(ZipArchive zip, string name, string content)
    {
        var e = zip.CreateEntry(name);
        using var w = new StreamWriter(e.Open());
        w.Write(content);
    }
}
