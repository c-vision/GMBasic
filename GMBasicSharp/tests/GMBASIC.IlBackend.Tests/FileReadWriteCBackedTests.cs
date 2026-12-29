// FILE: tests/GMBASIC.IlBackend.Tests/FileReadWriteCBackedTests.cs
// Verifica gli helper INI/JSONC sul runtime C condiviso (gmb_file.c / gmb_ini_abi.c).
using System.Globalization;
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class FileReadWriteCBackedTests
{
    private static string NewDir()
    {
        var dir = Path.Combine(Path.GetTempPath(), "gmb_frw_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        return dir;
    }

    [Fact]
    public void ReadValue_Ini_And_Json()
    {
        var dir = NewDir();
        try
        {
            var ini = Path.Combine(dir, "s.ini");
            File.WriteAllText(ini, "[sec]\nkey=42\nother=hello\n");
            Assert.Equal("42", FileReadWriteUtils.ReadValue(ini, "sec", "key", "MISS"));
            Assert.Equal("MISS", FileReadWriteUtils.ReadValue(ini, "sec", "nope", "MISS"));
            Assert.Equal("MISS", FileReadWriteUtils.ReadValue(Path.Combine(dir, "no.ini"), "sec", "key", "MISS"));
            Assert.Equal(2, FileReadWriteUtils.FileError);

            var json = Path.Combine(dir, "app.json");
            File.WriteAllText(json, "// commento JSONC\n{\"db\":{\"host\":\"db.local\",\"port\":5432}}");
            Assert.Equal("db.local", FileReadWriteUtils.ReadValue(json, "db", "host", ""));
            Assert.Equal("5432", FileReadWriteUtils.ReadValue(json, "db", "port", ""));
        }
        finally { Directory.Delete(dir, true); }
    }

    [Fact]
    public void ReadSection_And_SectionObject()
    {
        var dir = NewDir();
        try
        {
            var ini = Path.Combine(dir, "rs.ini");
            File.WriteAllText(ini, "[net]\nhost=example.com\nport=8080\nflag=true\noff=false\nratio=1.5\nwhole=2.0\n");
            Assert.Contains("host=example.com", FileReadWriteUtils.ReadSection(ini, "net"));
            var sec = FileReadWriteUtils.ReadSectionObject(ini, "net");
            Assert.Equal("example.com", sec["host"]);
            Assert.Equal(8080L, sec["port"]);
            Assert.Equal(-1.0, sec["flag"]);
            Assert.Equal(0.0, sec["off"]);
            Assert.Equal(1.5, sec["ratio"]);
            Assert.Equal(2L, sec["whole"]);

            var json = Path.Combine(dir, "rj.json");
            File.WriteAllText(json, "{\"db\":{\"host\":\"db.local\",\"port\":5432,\"on\":true}}");
            var jsec = FileReadWriteUtils.ReadSectionObject(json, "db");
            Assert.Equal("db.local", jsec["host"]);
            Assert.Equal(5432L, jsec["port"]);
            Assert.Equal(-1.0, jsec["on"]);
        }
        finally { Directory.Delete(dir, true); }
    }

    [Fact]
    public void WriteValue_And_WriteSection()
    {
        var dir = NewDir();
        try
        {
            var file = Path.Combine(dir, "app.settings.json");
            FileReadWriteUtils.WriteValue(file, "SecA", "Key1", "Val1");
            Assert.Equal("Val1", FileReadWriteUtils.ReadValue(file, "SecA", "Key1", "MISS"));
            FileReadWriteUtils.WriteValue(file, "SecA", "Key1", "Val2");
            Assert.Equal("Val2", FileReadWriteUtils.ReadValue(file, "SecA", "Key1", "MISS"));

            var values = new Dictionary<string, object?>
            {
                ["Host"] = "h1",
                ["Timeout"] = 1,
            };
            FileReadWriteUtils.WriteSection(file, "SecB", values);
            var sec = FileReadWriteUtils.ReadSectionObject(file, "SecB");
            Assert.Equal("h1", sec["Host"]);
            Assert.Equal(1L, sec["Timeout"]);

            values["Host"] = "h2";
            values["Timeout"] = 2;
            FileReadWriteUtils.WriteSection(file, "SecB", values);
            var sec2 = FileReadWriteUtils.ReadSectionObject(file, "SecB");
            Assert.Equal("h2", sec2["Host"]);
            Assert.Equal(2L, sec2["Timeout"]);
            Assert.Equal("Val2", FileReadWriteUtils.ReadValue(file, "SecA", "Key1", "MISS"));
            Assert.Equal("x", FileReadWriteUtils.ReadValue(Path.Combine(dir, "missing"), "", "k", "x"));
        }
        finally { Directory.Delete(dir, true); }
    }

    [Fact]
    public void ReadAllLines_And_CountLines_Sul_C()
    {
        var dir = NewDir();
        try
        {
            var f = Path.Combine(dir, "lines.txt");
            File.WriteAllBytes(f, new byte[]
            {
                0xEF, 0xBB, 0xBF, (byte)'a', (byte)'\r', (byte)'\n',
                (byte)'b', (byte)'\n', (byte)'\r', (byte)'\n', (byte)'c'
            });
            Assert.Equal(["a", "b", "", "c"], FileReadWriteUtils.CoreReadAllLines(new FileInfo(f)));
            Assert.Equal(["a", "b", "", "c"], FileReadWriteUtils.ReadAllLines(f));
            Assert.Equal(1, FileSystemUtils.CoreCountLines(new FileInfo(f), s => s == "b"));
            Assert.Equal(2, FileSystemUtils.CoreCountLines(new FileInfo(f),
                s => string.IsNullOrEmpty(s) || s == "c"));

            File.WriteAllText(f, "x\n" + new string('y', 9000));
            var longLines = FileReadWriteUtils.CoreReadAllLines(new FileInfo(f));
            Assert.Equal(2, longLines.Length);
            Assert.Equal("x", longLines[0]);
            Assert.Equal(9000, longLines[1].Length);

            File.WriteAllText(f, "");
            Assert.Empty(FileReadWriteUtils.CoreReadAllLines(new FileInfo(f)));
            var missingLines = Path.Combine(dir, "missing");
            var linesErr = Assert.Throws<FileNotFoundException>(() =>
                FileReadWriteUtils.CoreReadAllLines(new FileInfo(missingLines)));
            Assert.StartsWith($"Could not find file '{missingLines}'.", linesErr.Message);
            Assert.Equal(0, FileSystemUtils.CoreCountLines(
                new FileInfo(Path.Combine(dir, "missing")), _ => true));
        }
        finally { Directory.Delete(dir, true); }
    }

    [Fact]
    public void ReadWrite_Text_Bytes_Lines_Sul_C()
    {
        var dir = NewDir();
        try
        {
            var f = Path.Combine(dir, "data.bin");
            var bytes = new byte[] { 0, 1, 2, 255, 10, 13 };
            FileReadWriteUtils.CoreWriteAllBytes(new FileInfo(f), bytes);
            Assert.Equal(bytes, FileReadWriteUtils.ReadAllBytes(f));
            Assert.Equal(bytes, FileReadWriteUtils.ReadAllBytes(new FileInfo(f)));

            var t = Path.Combine(dir, "text.txt");
            FileReadWriteUtils.CoreWriteAllText(new FileInfo(t), "abc");
            Assert.Equal("abc", FileReadWriteUtils.CoreReadAllText(t));
            FileReadWriteUtils.CoreAppendAllText(new FileInfo(t), "def");
            Assert.Equal("abcdef", FileReadWriteUtils.CoreReadAllText(t));
            File.WriteAllBytes(t, new byte[] { 0xEF, 0xBB, 0xBF, (byte)'x', (byte)'y' });
            Assert.Equal("xy", FileReadWriteUtils.CoreReadAllText(t));

            var l = Path.Combine(dir, "lines.txt");
            FileReadWriteUtils.CoreWriteAllLines(new FileInfo(l), new[] { "a", "b" });
            Assert.Equal(["a", "b"], FileReadWriteUtils.ReadAllLines(l));
            FileReadWriteUtils.CoreAppendAllLines(new FileInfo(l), new[] { "c" });
            Assert.Equal(["a", "b", "c"], FileReadWriteUtils.ReadAllLines(l));

            var e = Path.Combine(dir, "empty.txt");
            FileReadWriteUtils.CoreWriteAllLines(e, Array.Empty<string>());
            Assert.Equal("", FileReadWriteUtils.CoreReadAllText(e));
            Assert.Equal(0, new FileInfo(e).Length);

            var missing = Path.Combine(dir, "missing");
            var bytesErr = Assert.Throws<FileNotFoundException>(() => FileReadWriteUtils.ReadAllBytes(missing));
            Assert.StartsWith($"Could not find file '{missing}'.", bytesErr.Message);
            var textErr = Assert.Throws<FileNotFoundException>(() => FileReadWriteUtils.CoreReadAllText(missing));
            Assert.StartsWith($"Could not find file '{missing}'.", textErr.Message);
            var badPath = Path.Combine(dir, "no_such_dir", "out.txt");
            var writeErr = Assert.Throws<IOException>(() =>
                FileReadWriteUtils.CoreWriteAllBytes(new FileInfo(badPath), [1, 2]));
            Assert.StartsWith($"Impossibile scrivere il file: {badPath}", writeErr.Message);

            var big = new byte[100000];
            for (var i = 0; i < big.Length; i++) big[i] = (byte)(i * 31);
            FileReadWriteUtils.CoreWriteAllBytes(new FileInfo(f), big);
            Assert.Equal(big, FileReadWriteUtils.ReadAllBytes(f));
        }
        finally { Directory.Delete(dir, true); }
    }

    [Fact]
    public void Encoding_Bom_E_Lines_Sul_C()
    {
        var dir = NewDir();
        try
        {
            var f = Path.Combine(dir, "enc.txt");
            FileReadWriteUtils.CoreWriteAllText(new FileInfo(f), "x", System.Text.Encoding.UTF8);
            Assert.Equal([0xEF, 0xBB, 0xBF, (byte)'x'], File.ReadAllBytes(f));
            FileReadWriteUtils.CoreAppendAllText(new FileInfo(f), "y", System.Text.Encoding.UTF8);
            Assert.Equal([0xEF, 0xBB, 0xBF, (byte)'x', (byte)'y'], File.ReadAllBytes(f));
            Assert.Equal(["xy"], FileReadWriteUtils.CoreReadAllLines(new FileInfo(f), System.Text.Encoding.UTF8));
            Assert.Equal(["xy"], FileReadWriteUtils.CoreReadLines(new FileInfo(f), System.Text.Encoding.UTF8).ToArray());
            Assert.Equal(["xy"], FileReadWriteUtils.CoreReadLines(new FileInfo(f)).ToArray());

            var fresh = Path.Combine(dir, "fresh.txt");
            FileReadWriteUtils.CoreAppendAllText(new FileInfo(fresh), "z", new System.Text.UTF8Encoding(true));
            Assert.Equal([0xEF, 0xBB, 0xBF, (byte)'z'], File.ReadAllBytes(fresh));

            var uni = Path.Combine(dir, "uni.txt");
            FileReadWriteUtils.CoreWriteAllText(new FileInfo(uni), "ab", System.Text.Encoding.Unicode);
            Assert.Equal([0xFF, 0xFE, (byte)'a', 0, (byte)'b', 0], File.ReadAllBytes(uni));
            Assert.Equal(["ab"], FileReadWriteUtils.CoreReadAllLines(new FileInfo(uni), System.Text.Encoding.Unicode));

            var lines = Path.Combine(dir, "lines.txt");
            FileReadWriteUtils.CoreWriteAllLines(new FileInfo(lines), new[] { "a", "b" }, System.Text.Encoding.UTF8);
            Assert.Equal([0xEF, 0xBB, 0xBF, (byte)'a', (byte)'\n', (byte)'b', (byte)'\n'],
                File.ReadAllBytes(lines));
            Assert.Equal(["a", "b"], FileReadWriteUtils.CoreReadAllLines(new FileInfo(lines), System.Text.Encoding.UTF8));

            var empty = Path.Combine(dir, "empty.txt");
            FileReadWriteUtils.CoreWriteAllLines(new FileInfo(empty), Array.Empty<string>(), System.Text.Encoding.UTF8);
            Assert.Equal([0xEF, 0xBB, 0xBF], File.ReadAllBytes(empty));
            Assert.Empty(FileReadWriteUtils.CoreReadAllLines(new FileInfo(empty), System.Text.Encoding.UTF8));

            var app = Path.Combine(dir, "app.txt");
            FileReadWriteUtils.CoreAppendAllLines(new FileInfo(app), new[] { "c" }, System.Text.Encoding.UTF8);
            FileReadWriteUtils.CoreAppendAllLines(new FileInfo(app), new[] { "d" }, System.Text.Encoding.UTF8);
            Assert.Equal(["c", "d"], FileReadWriteUtils.CoreReadAllLines(new FileInfo(app), System.Text.Encoding.UTF8));
        }
        finally { Directory.Delete(dir, true); }
    }

    [Fact]
    public void ReadBytes_WriteBytes_Count_Sul_C()
    {
        var data = new byte[] { 1, 2, 3, 4, 5 };
        using var reader = new BinaryReader(new MemoryStream(data));
        Assert.Empty(FileReadWriteUtils.ReadBytes(reader, -1));
        Assert.Empty(FileReadWriteUtils.ReadBytes(reader, 0));
        Assert.Equal(new byte[] { 1, 2, 3 }, FileReadWriteUtils.ReadBytes(reader, 3));
        Assert.Equal(new byte[] { 4, 5 }, FileReadWriteUtils.ReadBytes(reader, 10));
        Assert.Empty(FileReadWriteUtils.ReadBytes(reader, 2));

        using var ms = new MemoryStream();
        using var writer = new BinaryWriter(ms);
        Assert.Equal(3, FileReadWriteUtils.WriteBytes(writer, new byte[] { 1, 2, 3 }));
        Assert.Equal(2, FileReadWriteUtils.WriteBytes(writer, new sbyte[] { 4, 5, 6 }, 2));
        Assert.Equal(-1, FileReadWriteUtils.WriteBytes(writer, new byte[] { 9 }, -1));
        Assert.Equal(0, FileReadWriteUtils.WriteBytes(writer, "x"));
        writer.Flush();
        Assert.Equal(new byte[] { 1, 2, 3, 4, 5 }, ms.ToArray());
    }

    [Fact]
    public void SplitCsvLine_Sul_C()
    {
        Assert.Equal(["a", "b", "c"], FileReadWriteUtils.SplitCsvLine("a,b,c"));
        Assert.Equal([""], FileReadWriteUtils.SplitCsvLine(""));
        Assert.Equal(["", ""], FileReadWriteUtils.SplitCsvLine(","));
        Assert.Equal(["Mario, Rossi", "42"], FileReadWriteUtils.SplitCsvLine("\"Mario, Rossi\",42"));
        Assert.Equal(["say \"hi\"", "x"], FileReadWriteUtils.SplitCsvLine("\"say \"\"hi\"\"\",x"));
        Assert.Equal(["a", "b c"], FileReadWriteUtils.SplitCsvLine("a,   \"b c\""));
        Assert.Equal(["a", ""], FileReadWriteUtils.SplitCsvLine("a,\""));
        Assert.Equal(["ab\"c", "d"], FileReadWriteUtils.SplitCsvLine("ab\"c,d"));
        Assert.Equal(["", "x"], FileReadWriteUtils.SplitCsvLine("\u00A0\"\",x"));
    }
}
