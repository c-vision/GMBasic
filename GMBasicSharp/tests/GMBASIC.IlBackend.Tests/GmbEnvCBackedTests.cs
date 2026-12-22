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

    [Fact]
    public void Registry_Option_Visible_In_Get()
    {
        var key = "GMB_TEST_REG_" + Guid.NewGuid().ToString("N");
        Assert.True(GmbEnv.SetRegistry(key, "regval"));
        Assert.Equal("regval", GmbEnv.Get(key));
    }

    [Fact]
    public void Get_Reads_System_Settings_Fallback_From_Base_Dir()
    {
        var sysSettings = Path.Combine(AppContext.BaseDirectory, "system.settings.json");
        var existed = File.Exists(sysSettings);
        string? old = existed ? File.ReadAllText(sysSettings) : null;
        var key = "GMB_TEST_ENV_SYS_" + Guid.NewGuid().ToString("N");
        try
        {
            File.WriteAllText(sysSettings,
                "{ \"engine\": { \"" + key + "\": \"from-system\" } }");
            Assert.Equal("from-system", GmbEnv.Get(key));
            Assert.Null(GmbEnv.Get("GMB_TEST_ENV_MISSING_" + Guid.NewGuid().ToString("N")));
        }
        finally
        {
            if (existed) File.WriteAllText(sysSettings, old!);
            else File.Delete(sysSettings);
        }
    }
}
