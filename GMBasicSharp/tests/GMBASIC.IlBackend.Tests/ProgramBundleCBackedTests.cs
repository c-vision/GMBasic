// FILE: tests/GMBASIC.IlBackend.Tests/ProgramBundleCBackedTests.cs
// Verifica copy-if-newer / write-if-changed di ProgramBundle sul runtime C (gmb_fsabi_*).
using System.Reflection;
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class ProgramBundleCBackedTests
{
    [Fact]
    public void CopyNextTo_WriteIfChanged_CopyIfNewer_Sul_C()
    {
        var root = Path.Combine(Path.GetTempPath(), "gmb_bundle_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            var app = Path.Combine(root, "app.settings.json");
            var main = Path.Combine(root, "Main.bas");
            var outDir = Path.Combine(root, "out");
            File.WriteAllText(main, "PRINT 1\n");
            File.WriteAllText(app, """{"importFolders":["locale"],"engine":{"temperature":0.5}}""");

            var first = ProgramBundle.CopyNextTo(outDir, main);
            var outSettings = Path.Combine(outDir, "app.settings.json");
            Assert.Contains(outSettings, first);
            Assert.True(File.Exists(outSettings));
            var merged = File.ReadAllText(outSettings);
            Assert.Contains("paths", merged);
            Assert.Contains("engine", merged);
            Assert.Contains("0.5", merged);
            Assert.DoesNotContain("importFolders", merged);

            var second = ProgramBundle.CopyNextTo(outDir, main);
            Assert.DoesNotContain(outSettings, second);
            Assert.DoesNotContain(second, p => p.StartsWith(Path.Combine(outDir, "Resources"), StringComparison.Ordinal));

            File.WriteAllText(app, """{"importFolders":["cambiato"],"engine":{"temperature":0.7}}""");
            var third = ProgramBundle.CopyNextTo(outDir, main);
            Assert.Contains(outSettings, third);
            Assert.Contains("0.7", File.ReadAllText(outSettings));

            var blocked = Path.Combine(root, "blocked-out");
            File.WriteAllText(blocked, "x");
            var badOut = Assert.Throws<IOException>(() => ProgramBundle.CopyNextTo(blocked, main));
            Assert.Equal($"Impossibile creare la cartella di output: {blocked}", badOut.Message);
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void Bundle_Config_E_Dichiarati_Sul_C()
    {
        var root = Path.Combine(Path.GetTempPath(), "gmb_bundle_cfgs_" + Guid.NewGuid().ToString("N"));
        var appDir = Path.Combine(root, "src");
        Directory.CreateDirectory(Path.Combine(appDir, "config"));
        try
        {
            var app = Path.Combine(appDir, "app.settings.json");
            File.WriteAllText(app,
                """{"config":["extra.json","missing.json"],"skills":["foo_missing_chain"]}""");
            File.WriteAllText(Path.Combine(appDir, "config", "extra.json"), "{\"own\":1}");
            var main = Path.Combine(appDir, "Main.bas");
            File.WriteAllText(main, "PRINT 1\n");
            var outDir = Path.Combine(root, "out");
            var log = new List<string>();
            var first = ProgramBundle.CopyNextTo(outDir, main, log.Add);
            var outCfg = Path.Combine(outDir, "config", "extra.json");
            Assert.Contains(outCfg, first);
            Assert.Equal("{\"own\":1}", File.ReadAllText(outCfg));
            Assert.Contains("[bundle] config 'missing.json' non trovato (né in app/config né in shared/settings)", log);
            Assert.Contains($"[bundle] skills 'foo_missing_chain' non trovato in {GmbiPaths.SkillsDir}: non copiato", log);

            var second = ProgramBundle.CopyNextTo(outDir, main, _ => { });
            Assert.DoesNotContain(second, p => p.EndsWith(Path.Combine("config", "extra.json")));

            var src = Path.Combine(root, "srcskills");
            Directory.CreateDirectory(Path.Combine(src, "foo_missing_chain"));
            File.WriteAllText(Path.Combine(src, "foo_missing_chain", "SKILL.md"), "contenuto");
            var method = typeof(ProgramBundle).GetMethod("CopyDeclared",
                BindingFlags.Static | BindingFlags.NonPublic)!;
            var written = new List<string>();
            var copiedLog = new List<string>();
            var n = (int)method.Invoke(null, new object?[]
            {
                app, "skills", src, outDir, "skills", written, (Action<string>)copiedLog.Add
            })!;
            Assert.Equal(1, n);
            var copied = Path.Combine(outDir, "skills", "foo_missing_chain", "SKILL.md");
            Assert.Contains(copied, written);
            Assert.Equal("contenuto", File.ReadAllText(copied));
            Assert.Empty(copiedLog);
            Assert.DoesNotContain(log, s => s.Contains("fixture"));
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void Bundle_Assets_E_Cervelli_Sul_C()
    {
        var root = Path.Combine(Path.GetTempPath(), "gmb_bundle_assets_" + Guid.NewGuid().ToString("N"));
        var appDir = Path.Combine(root, "src");
        Directory.CreateDirectory(appDir);
        try
        {
            var app = Path.Combine(appDir, "app.settings.json");
            File.WriteAllText(app, """{"brains":["locale"]}""");
            var main = Path.Combine(appDir, "Main.bas");
            File.WriteAllText(main, "PRINT 1\n");
            var outDir = Path.Combine(root, "out");
            var exePath = Path.Combine(outDir, "app-exe");
            var log = new List<string>();
            var written = ProgramBundle.CopyNextTo(outDir, main, log.Add, exePath);
            var index = Path.Combine(outDir, "brains.txt");
            Assert.True(File.Exists(index));
            Assert.Contains(index, written);
            var beside = exePath + ".brains.txt";
            Assert.True(File.Exists(beside));
            Assert.Contains(beside, written);
            Assert.Contains($"[bundle] indice cervelli -> {index}", log);
            var srcManifest = Path.Combine(GmbiPaths.SharedConfigDir, "brains-manifest.json");
            if (File.Exists(srcManifest))
            {
                Assert.True(File.Exists(Path.Combine(outDir, "settings", "brains-manifest.json")));
                Assert.Contains("[bundle] brains-manifest.json", log);
            }
            var resSrc = GmbiPaths.SharedResourcesDir;
            if (Directory.Exists(resSrc) && File.Exists(Path.Combine(resSrc, "font.ttf")))
                Assert.True(File.Exists(Path.Combine(outDir, "Resources", "font.ttf")));
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void CopyTree_And_TopFiles_Newer_Sul_C()
    {
        var root = Path.Combine(Path.GetTempPath(), "gmb_bundle_tree_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            var src = Path.Combine(root, "src");
            var sub = Path.Combine(src, "sub");
            Directory.CreateDirectory(sub);
            File.WriteAllText(Path.Combine(src, "a.txt"), "x");
            File.WriteAllText(Path.Combine(sub, "b.txt"), "y");
            var dst = Path.Combine(root, "dst");
            var type = typeof(ProgramBundle).Assembly.GetType("CommonLib.FileSystemUtilsNative")!;
            var tree = type.GetMethod("CopyTreeNewer", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
            var first = (string?)tree.Invoke(null, new object[] { src, dst });
            Assert.Contains(Path.Combine(dst, "a.txt"), first);
            Assert.Contains(Path.Combine(dst, "sub", "b.txt"), first);
            Assert.Equal("x", File.ReadAllText(Path.Combine(dst, "a.txt")));
            Assert.Equal("y", File.ReadAllText(Path.Combine(dst, "sub", "b.txt")));
            var second = (string?)tree.Invoke(null, new object[] { src, dst });
            Assert.Equal("", second);
            File.WriteAllText(Path.Combine(src, "a.txt"), "contenuto piu lungo");
            var third = (string?)tree.Invoke(null, new object[] { src, dst });
            Assert.Contains(Path.Combine(dst, "a.txt"), third);
            Assert.Equal("contenuto piu lungo", File.ReadAllText(Path.Combine(dst, "a.txt")));

            var dstTop = Path.Combine(root, "dstTop");
            var top = type.GetMethod("CopyTopFilesNewer", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
            var lines = (string?)top.Invoke(null, new object[] { src, dstTop });
            Assert.Contains(Path.Combine(dstTop, "a.txt"), lines);
            Assert.DoesNotContain("b.txt", lines);
            Assert.False(File.Exists(Path.Combine(dstTop, "sub", "b.txt")));
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void BuildRuntimeSettings_Merge_Jsonc_Sul_C()
    {
        var root = Path.Combine(Path.GetTempPath(), "gmb_bundle_rs_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            var sys = Path.Combine(root, "system.settings.json");
            var app = Path.Combine(root, "app.settings.json");
            File.WriteAllText(sys, """
                // commento di riga
                {
                  /* commento di blocco */
                  "paths": { "configDir": "cfg", "tempDir": "tmp", },
                  "consoleConfiguration": [ { "fontSize": 12 }, ],
                  "engine": { "temperature": 0.5, "model": "a" },
                  "ignored": 123,
                }
                """);
            File.WriteAllText(app, """
                {
                  "paths": { "tempDir": "tmp2" },
                  "engine": { "model": "b" },
                  "importFolders": ["locale"],
                }
                """);
            var merged = ProgramBundle.BuildRuntimeSettings(sys, app);
            Assert.NotNull(merged);
            Assert.Equal("cfg", (string?)merged!["paths"]!["configDir"]);
            Assert.Equal("tmp2", (string?)merged["paths"]!["tempDir"]);
            Assert.Equal(12, (int?)merged["consoleConfiguration"]![0]!["fontSize"]);
            Assert.Equal(0.5, (double?)merged["engine"]!["temperature"]);
            Assert.Equal("b", (string?)merged["engine"]!["model"]);
            Assert.Null(merged["ignored"]);
            Assert.Null(merged["importFolders"]);

            Assert.Null(ProgramBundle.BuildRuntimeSettings(Path.Combine(root, "missing1"), Path.Combine(root, "missing2")));
            var onlyApp = ProgramBundle.BuildRuntimeSettings(null, app);
            Assert.NotNull(onlyApp);
            Assert.Equal("tmp2", (string?)onlyApp!["paths"]!["tempDir"]);
            Assert.Null(onlyApp["engine"]!["temperature"]);
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void NativeBrains_E_NativeFixtures_Guardie_Sul_C()
    {
        var root = Path.Combine(Path.GetTempPath(), "gmb_bundle_brains_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            var app = Path.Combine(root, "app.settings.json");
            var index = Path.Combine(root, "brains.txt");
            File.WriteAllText(app, """{"brains":["locale"]}""");
            Assert.True(NativeBrains.EmitIndex(app, null, index));
            Assert.True(File.Exists(index));
            File.WriteAllText(app, """{"brains":[]}""");
            Assert.False(NativeBrains.EmitIndex(app, null, index));
            Assert.False(File.Exists(index));
            Assert.Equal(0, NativeFixtures.EnsureDeclared(null));
            Assert.Equal(0, NativeFixtures.EnsureDeclared(Path.Combine(root, "missing.json")));
            Assert.DoesNotContain(NativeBrains.List(), n => n.Contains('@'));
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void ReadStringArray_Jsonc_Sul_C()
    {
        var root = Path.Combine(Path.GetTempPath(), "gmb_bundle_arr_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            var app = Path.Combine(root, "app.settings.json");
            File.WriteAllText(app, """
                // commento
                {
                  "skills": ["board", "  spaced  ", 123, null,],
                  "config": [],
                  "other": "x",
                }
                """);
            var type = typeof(ProgramBundle).Assembly.GetType("CommonLib.ProgramBundleNative")!;
            var read = type.GetMethod("ReadStringArray", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
            var free = type.GetMethod("FreeStrings", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;

            string[] Invoke(string key, out int rc)
            {
                var args = new object?[] { app, key, null, 0 };
                rc = (int)read.Invoke(null, args)!;
                var ptr = (IntPtr)args[2]!;
                var count = (int)args[3]!;
                if (rc == 0 || ptr == IntPtr.Zero || count <= 0) return [];
                try
                {
                    var res = new string[count];
                    for (var i = 0; i < count; i++)
                    {
                        var p = System.Runtime.InteropServices.Marshal.ReadIntPtr(ptr, i * IntPtr.Size);
                        res[i] = p == IntPtr.Zero ? "" : System.Runtime.InteropServices.Marshal.PtrToStringUTF8(p) ?? "";
                    }
                    return res;
                }
                finally { free.Invoke(null, new object[] { ptr, count }); }
            }

            var skills = Invoke("skills", out var rc1);
            Assert.Equal(1, rc1);
            Assert.Equal(["board", "  spaced  "], skills);
            var config = Invoke("config", out var rc2);
            Assert.Equal(1, rc2);
            Assert.Empty(config);
            var missing = Invoke("missing", out var rc3);
            Assert.Equal(0, rc3);
            Assert.Empty(missing);

            var readManaged = typeof(ProgramBundle).GetMethod("ReadStringArray",
                BindingFlags.Static | BindingFlags.NonPublic)!;
            Assert.Empty((string[])readManaged.Invoke(null, new object?[] { "   ", "skills" })!);
            Assert.Empty((string[])readManaged.Invoke(null, new object?[] { null, "skills" })!);
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void BundleConfigNames_Providers_Dedup_Spazi_Sul_C()
    {
        var root = Path.Combine(Path.GetTempPath(), "gmb_bundle_cfg_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            var app = Path.Combine(root, "app.settings.json");
            File.WriteAllText(app, """{"config":["a.json","   ","providers.json","a.json","b.json"],"skills":["board","   ","board","web"]}""");
            var type = typeof(ProgramBundle).Assembly.GetType("CommonLib.ProgramBundleNative")!;
            var names = type.GetMethod("BundleConfigNames", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
            var declared = type.GetMethod("BundleDeclaredNames", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
            var free = type.GetMethod("FreeStrings", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;

            var args = new object?[] { app, null, 0 };
            Assert.Equal(1, (int)names.Invoke(null, args)!);
            var ptr = (IntPtr)args[1]!;
            var count = (int)args[2]!;
            var result = new string[count];
            try
            {
                for (var i = 0; i < count; i++)
                {
                    var p = System.Runtime.InteropServices.Marshal.ReadIntPtr(ptr, i * IntPtr.Size);
                    result[i] = System.Runtime.InteropServices.Marshal.PtrToStringUTF8(p) ?? "";
                }
            }
            finally { free.Invoke(null, new object?[] { ptr, count }); }
            Assert.Equal(["providers.json", "a.json", "b.json"], result);

            var dargs = new object?[] { app, "skills", null, 0 };
            Assert.Equal(1, (int)declared.Invoke(null, dargs)!);
            var dptr = (IntPtr)dargs[2]!;
            var dcount = (int)dargs[3]!;
            var dresult = new string[dcount];
            try
            {
                for (var i = 0; i < dcount; i++)
                {
                    var p = System.Runtime.InteropServices.Marshal.ReadIntPtr(dptr, i * IntPtr.Size);
                    dresult[i] = System.Runtime.InteropServices.Marshal.PtrToStringUTF8(p) ?? "";
                }
            }
            finally { free.Invoke(null, new object?[] { dptr, dcount }); }
            Assert.Equal(["board", "board", "web"], dresult);

            var noApp = new object?[] { Path.Combine(root, "missing.json"), null, 0 };
            Assert.Equal(1, (int)names.Invoke(null, noApp)!);
            Assert.Equal(1, (int)noApp[2]!);
            free.Invoke(null, new object?[] { (IntPtr)noApp[1]!, (int)noApp[2]! });
        }
        finally { Directory.Delete(root, true); }
    }
}
