// FILE: tests/GMBASIC.IlBackend.Tests/SettingsLoaderCBackedTests.cs
// Verifica discovery/percorsi di SettingsLoader sul runtime C (gmb_settingsabi_*).
using CommonLib;
using CommonLib.Screens;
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

    [Fact]
    public void Merge_Risolve_Palette_Sul_C()
    {
        var inline = new byte[][] { [1, 2, 3], [4, 5, 6] };
        var name = "PAL_TEST_" + Guid.NewGuid().ToString("N");
        var sys = new SystemSettings
        {
            ConsoleConfiguration =
            [
                new ScreenConfig { PaletteName = "VGA16" },
                new ScreenConfig { PaletteName = name, PaletteData = inline },
                new ScreenConfig { PaletteName = "PAL_MISSING_XYZ" },
                new ScreenConfig { PaletteData = inline },
                new ScreenConfig(),
            ]
        };
        var eff = SettingsLoader.Merge(sys, null);
        var vga = PaletteManager.GetPalette("VGA16");
        var console = PaletteManager.GetPalette("Console");

        Assert.Equal(vga.Length, eff.ConsoleConfiguration[0].ResolvedPalette.Length);
        Assert.Equal(vga[0], eff.ConsoleConfiguration[0].ResolvedPalette[0]);

        Assert.Equal(inline.Length, eff.ConsoleConfiguration[1].ResolvedPalette.Length);
        Assert.Equal(inline[1], eff.ConsoleConfiguration[1].ResolvedPalette[1]);
        Assert.True(PaletteManager.TryGetPalette(name, out var registered));
        Assert.Equal(inline.Length, registered!.Length);

        Assert.Equal(console.Length, eff.ConsoleConfiguration[2].ResolvedPalette.Length);
        Assert.Equal(inline[1], eff.ConsoleConfiguration[3].ResolvedPalette[1]);
        Assert.Equal(console.Length, eff.ConsoleConfiguration[4].ResolvedPalette.Length);

        var sys2 = new SystemSettings
        {
            ConsoleConfiguration = [new ScreenConfig { PaletteName = "   ", PaletteData = inline }]
        };
        var eff2 = SettingsLoader.Merge(sys2, null);
        Assert.Equal(vga.Length, eff2.ConsoleConfiguration[0].ResolvedPalette.Length);
    }

    [Fact]
    public void Warning_Formattati_Sul_C()
    {
        var nativeType = typeof(SettingsLoader).Assembly.GetType("CommonLib.SettingsLoaderNative")!;
        string? Call(string method, params object?[] args)
            => (string?)nativeType.GetMethod(method,
                System.Reflection.BindingFlags.Static | System.Reflection.BindingFlags.NonPublic
                | System.Reflection.BindingFlags.Public)!.Invoke(null, args);

        Assert.Equal(
            "AVVISO: Impossibile leggere o parsare 'system.settings.json'. Verranno usate le impostazioni predefinite. Errore: boom",
            Call("SystemReadWarning", "boom"));
        Assert.Equal(
            "ERRORE: Impossibile leggere o parsare 'app.settings.json'. Il file verrà ignorato. Errore: boom",
            Call("AppReadWarning", "boom"));
        Assert.Equal("[AVVISO] Palette 'MISS' non registrata. Usata Console.",
            Call("PaletteConverterWarning", 0, "MISS"));
        Assert.Equal("[AVVISO] Formato palette inline non valido. Usata Console.",
            Call("PaletteConverterWarning", 1, null));
    }

    [Fact]
    public void Merge_Palette_Custom_Registrate_Sul_C()
    {
        var good = "PAL_CUSTOM_" + Guid.NewGuid().ToString("N");
        var data = new byte[][] { [10, 20, 30], [40, 50, 60], [70, 80, 90] };
        var sys = new SystemSettings
        {
            ConsoleConfiguration = [new ScreenConfig { PaletteName = good }]
        };
        var app = new AppSettings
        {
            CustomPalettes = new Dictionary<string, byte[][]>
            {
                [good] = data,
                ["   "] = data,
            }
        };
        var eff = SettingsLoader.Merge(sys, app);
        Assert.Equal(3, eff.ConsoleConfiguration[0].ResolvedPalette.Length);
        Assert.Equal(data[1], eff.ConsoleConfiguration[0].ResolvedPalette[1]);
        Assert.Equal(data[2], eff.ConsoleConfiguration[0].ResolvedPalette[2]);
        Assert.True(PaletteManager.TryGetPalette(good, out var registered));
        Assert.Equal(data[2], registered![2]);
    }

    [Fact]
    public void Merge_Liste_Distinct_Sul_C()
    {
        var sys = new SystemSettings
        {
            DefaultNamespaces = ["SYS", "SYS", "DUP"],
            ImportFolders = ["a", "a", "c"],
            LibraryFolders = ["L", "L"]
        };
        var app = new AppSettings
        {
            DefaultNamespaces = ["APP", "DUP", "APP"],
            ImportFolders = ["b", "a"],
            ImportFiles = ["x", "x", "y", "y"],
            LibraryFolders = ["M", "M", "L"]
        };
        var eff = SettingsLoader.Merge(sys, app);

        Assert.Equal(["SYS", "DUP", "APP", "DUP"], eff.DefaultNamespaces);
        Assert.Equal(["a", "c", "b", "a"], eff.ImportFolders);
        Assert.Equal(["x", "y"], eff.ImportFiles);
        Assert.Equal(["L", "M", "L"], eff.LibraryFolders);
    }
}
