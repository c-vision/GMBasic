// FILE: tests/GMBASIC.IlBackend.Tests/GmbEnvCBackedTests.cs
// Verifica la lettura dei settings `engine` via runtime C (gmb_ini_read_value).
using Basic.Providers;
using Xunit;

namespace Basic.IlBackend.Tests;

public class GmbEnvCBackedTests
{
    [Fact]
    public void Get_Reads_Engine_Section_From_C_Settings()
    {
        var exeSettings = Path.Combine(AppContext.BaseDirectory, "app.settings.json");
        var existed = File.Exists(exeSettings);
        string? old = existed ? File.ReadAllText(exeSettings) : null;
        var key = "GMB_TEST_ENV_" + Guid.NewGuid().ToString("N");
        try
        {
            File.WriteAllText(exeSettings,
                "{ // JSONC\n \"engine\": { \"" + key + "\": \"from-c\", \"n\": 42 } }");
            Assert.Equal("from-c", GmbEnv.Get(key));
        }
        finally
        {
            if (existed) File.WriteAllText(exeSettings, old!);
            else File.Delete(exeSettings);
        }
    }
}
