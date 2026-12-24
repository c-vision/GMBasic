// FILE: tests/GMBASIC.IlBackend.Tests/GmbiPathsCBackedTests.cs
// Verifica GmbiPaths sul runtime C condiviso (gmb_paths_* / gmb_paths_host_*).
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class GmbiPathsCBackedTests
{
    [Fact]
    public void Percorsi_E_Expand_Sul_C()
    {
        var home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        Assert.Equal(Path.Combine(home, ".gmbasic"), GmbiPaths.HomeRoot);
        Assert.Equal(home, GmbiPaths.Expand("~"));
        Assert.Equal(Path.Combine(home, "esempio"), GmbiPaths.Expand("~/esempio"));
        Assert.Equal("/tmp/assoluto", GmbiPaths.Expand("/tmp/assoluto"));
        Assert.True(GmbiPaths.IsSourceCheckout(GmbiPaths.RepoRoot));
        Assert.EndsWith("system.settings.json", GmbiPaths.SettingsFile);
        Assert.True(Directory.Exists(GmbiPaths.SharedConfigDir));
        Assert.True(Directory.Exists(GmbiPaths.RepoLibsDir));
        Assert.NotNull(GmbiPaths.PackagesDir);
        Assert.NotNull(GmbiPaths.LibsDir);
        Assert.Equal(Path.Combine(GmbiPaths.ConfigDir, "ai.json"), GmbiPaths.AiConfigFile);
        Assert.Equal(Path.Combine(GmbiPaths.ConfigDir, "ide.settings.json"), GmbiPaths.IdeSettingsFile);
        Assert.Equal(Path.Combine(GmbiPaths.RepoRoot, ".env"), EnvFile.DefaultPath);
        var search = GmbiPaths.PackagesSearchPath();
        Assert.Contains(GmbiPaths.PackagesDir, search);
        Assert.All(search, p => Assert.True(Path.IsPathRooted(p)));
    }
}
