// FILE: tests/GMBASIC.IlBackend.Tests/SettingsLoaderCBackedTests.cs
// Verifica discovery/percorsi di SettingsLoader sul runtime C (gmb_settingsabi_*).
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class SettingsLoaderCBackedTests
{
    private static string Tmp()
    {
        var d = Path.Combine(Path.GetTempPath(), "gmb_settings_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(d);
        return d;
    }

    [Fact]
    public void AppSettings_Risale_Le_Cartelle_Sul_C()
    {
        var root = Tmp();
        try
        {
            File.WriteAllText(Path.Combine(root, "app.settings.json"),
                """{"importFolders":["from-app"],"defaultNamespaces":["MIA"]}""");
            var deep = Path.Combine(root, "a", "b");
            Directory.CreateDirectory(deep);
            var entry = Path.Combine(deep, "Main.bas");
            File.WriteAllText(entry, "PRINT 1\n");

            var eff = SettingsLoader.Load(entry);
            Assert.Contains("from-app", eff.ImportFolders);
            Assert.Contains("MIA", eff.DefaultNamespaces);
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void SystemSettings_Locale_Ed_Explicit_Sul_C()
    {
        var root = Tmp();
        try
        {
            File.WriteAllText(Path.Combine(root, "system.settings.json"),
                """{"importFolders":["locale"],"defaultNamespaces":["LOCALE"],"compiler":{"cc":"clang","cflags":["-O1"]}}""");
            var fromRoot = SettingsLoader.LoadSystem(root);
            Assert.Equal(["locale"], fromRoot.ImportFolders);
            Assert.Equal(["LOCALE"], fromRoot.DefaultNamespaces);
            Assert.Equal("clang", fromRoot.Compiler?.Cc);
            Assert.Equal(["-O1"], fromRoot.Compiler?.CFlags);

            var other = Path.Combine(root, "other.settings.json");
            File.WriteAllText(other, """{"importFolders":["esplicito"]}""");
            var fromExplicit = SettingsLoader.LoadSystem(root, other);
            Assert.Equal(["esplicito"], fromExplicit.ImportFolders);

            var empty = Tmp();
            try
            {
                var defaults = SettingsLoader.LoadSystem(empty);
                Assert.Equal(["SYSTEM", "CONSOLE", "GRAPHICS", "MATH", "STRINGS", "DATETIME", "CONVERSIONS", "IO", "CONCURRENCY", "ARRAYS"],
                    defaults.DefaultNamespaces);
            }
            finally { Directory.Delete(empty, true); }
        }
        finally { Directory.Delete(root, true); }
    }
}
