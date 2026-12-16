// FILE: tests/GMBASIC.IlBackend.Tests/ProgramBundleCBackedTests.cs
// Verifica copy-if-newer / write-if-changed di ProgramBundle sul runtime C (gmb_fsabi_*).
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
        }
        finally { Directory.Delete(root, true); }
    }
}
