// FILE: tests/GMBASIC.IlBackend.Tests/SimdMatrixSerializationCBackedTests.cs
// Verifica serializzazione/deserializzazione CSV/JSON di SimdMatrix sul kernel C.
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class SimdMatrixSerializationCBackedTests
{
    [Fact]
    public void Csv_Json_RoundTrip_Sul_C()
    {
        var m = new SimdMatrix([1.0, 2.0, 3.0, 4.0], 2, 2);
        Assert.Equal("1,2\n3,4\n", m.ToCsv());
        Assert.Equal("1;2\n3;4\n", m.ToCsv(";"));
        Assert.Equal("[[1,2],[3,4]]", m.ToJson());

        var vals = new SimdMatrix([0.1, 1.0 / 3.0, 245.0 / 6.0, -0.0], 2, 2);
        Assert.Equal("0.1,0.3333333333333333\n40.833333333333336,-0\n", vals.ToCsv());
        Assert.Equal("[[0.1,0.3333333333333333],[40.833333333333336,-0]]", vals.ToJson());

        var root = Path.Combine(Path.GetTempPath(), "gmb_simdser_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            var csv = Path.Combine(root, "m.csv");
            m.SaveCsv(csv, ";");
            Assert.True(m.Equals(SimdMatrix.LoadCsv(csv, ";")));
            var json = Path.Combine(root, "m.json");
            m.SaveJson(json);
            Assert.True(m.Equals(SimdMatrix.LoadJson(json)));
            var badJson = Assert.Throws<InvalidOperationException>(() => SimdMatrix.LoadJson(Path.Combine(root, "m.csv")));
            Assert.Equal("Il file JSON non contiene una matrice valida.", badJson.Message);
            var missingCsvPath = Path.Combine(root, "missing.csv");
            var missingCsv = Assert.Throws<FileNotFoundException>(() => SimdMatrix.LoadCsv(missingCsvPath));
            Assert.StartsWith($"File CSV non trovato: {missingCsvPath}", missingCsv.Message);
            var missingJsonPath = Path.Combine(root, "missing.json");
            var missingJson = Assert.Throws<FileNotFoundException>(() => SimdMatrix.LoadJson(missingJsonPath));
            Assert.StartsWith($"File JSON non trovato: {missingJsonPath}", missingJson.Message);
            var csvPathErr = Assert.Throws<ArgumentException>(() => m.SaveCsv("   "));
            Assert.StartsWith("Percorso CSV mancante.", csvPathErr.Message);
            var jsonPathErr = Assert.Throws<ArgumentException>(() => m.SaveJson(""));
            Assert.StartsWith("Percorso JSON mancante.", jsonPathErr.Message);
        }
        finally { Directory.Delete(root, true); }
    }
}
