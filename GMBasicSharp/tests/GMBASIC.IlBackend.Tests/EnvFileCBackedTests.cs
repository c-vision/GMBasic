// FILE: tests/GMBASIC.IlBackend.Tests/EnvFileCBackedTests.cs
// Verifica EnvFile sul runtime C condiviso (gmb_envfile_*).
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class EnvFileCBackedTests
{
    [Fact]
    public void Parse_And_Set_Sul_C()
    {
        var dir = Path.Combine(Path.GetTempPath(), "gmb-envfile-test-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        var path = Path.Combine(dir, ".env");
        var key1 = "GMB_TEST_ENVFILE_" + Guid.NewGuid().ToString("N");
        var key2 = "GMB_TEST_ENVFILE_" + Guid.NewGuid().ToString("N");
        var key3 = "GMB_TEST_ENVFILE_" + Guid.NewGuid().ToString("N");
        var key4 = "GMB_TEST_ENVFILE_" + Guid.NewGuid().ToString("N");
        try
        {
            File.WriteAllText(path,
                $"# commento\n{key1} = \"valore uno\"\n{key2}='valore due'\nmalformata\n{key3}=vecchio\n");
            EnvFile.EnsureLoaded(path);
            Assert.Equal("valore uno", Environment.GetEnvironmentVariable(key1));
            Assert.Equal("valore due", Environment.GetEnvironmentVariable(key2));
            Assert.Equal("vecchio", Environment.GetEnvironmentVariable(key3));

            EnvFile.Set(key3, "nuovo", path);
            Assert.Equal("nuovo", Environment.GetEnvironmentVariable(key3));
            var text = File.ReadAllText(path);
            Assert.Contains($"{key3}=nuovo", text);
            Assert.Contains("# commento", text);
            Assert.Contains($"{key1} = \"valore uno\"", text);

            EnvFile.Set(key4, "aggiunto", path);
            Assert.Equal("aggiunto", Environment.GetEnvironmentVariable(key4));
            Assert.Contains($"{key4}=aggiunto\n", File.ReadAllText(path));
            var key5 = "GMB_TEST_ENVFILE_" + Guid.NewGuid().ToString("N");
            var nestedDir = Path.Combine(dir, "sub", "deep");
            var nestedPath = Path.Combine(nestedDir, ".env");
            EnvFile.Set(key5, "annidato", nestedPath);
            Assert.True(File.Exists(nestedPath));
            Assert.Contains($"{key5}=annidato\n", File.ReadAllText(nestedPath));
            Environment.SetEnvironmentVariable(key5, null);
            Assert.Throws<ArgumentNullException>(() => EnvFile.Set(null!, "x", path));
            var emptyKey = Assert.Throws<ArgumentException>(() => EnvFile.Set("   ", "x", path));
            Assert.StartsWith("La chiave non può essere vuota.", emptyKey.Message);
            var badTarget = Assert.Throws<IOException>(() => EnvFile.Set(key5, "x", dir));
            Assert.Equal($"Impossibile aggiornare il file .env: {dir}", badTarget.Message);
            Environment.SetEnvironmentVariable(key4, null);
        }
        finally
        {
            Environment.SetEnvironmentVariable(key1, null);
            Environment.SetEnvironmentVariable(key2, null);
            Environment.SetEnvironmentVariable(key3, null);
            Environment.SetEnvironmentVariable(key4, null);
            Directory.Delete(dir, recursive: true);
        }
    }
}
