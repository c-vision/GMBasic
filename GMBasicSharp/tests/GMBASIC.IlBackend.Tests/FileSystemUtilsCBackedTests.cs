// FILE: tests/GMBASIC.IlBackend.Tests/FileSystemUtilsCBackedTests.cs
// Verifica FileSystemUtils sul runtime C condiviso (gmb_fsabi_*).
using System.Linq;
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class FileSystemUtilsCBackedTests
{
    private static string Tmp()
    {
        var d = Path.Combine(Path.GetTempPath(), "gmb_fsutils_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(d);
        return d;
    }

    [Fact]
    public void Percorsi_Resolve_Cwd_Sul_C()
    {
        var root = Tmp();
        var saved = Directory.GetCurrentDirectory();
        try
        {
            var raw = Path.Combine(root, "a", ".", "b", "..", "c");
            Assert.Equal(Path.GetFullPath(raw), FileSystemUtils.CoreNormalizePath(raw));
            Assert.Equal("", FileSystemUtils.CoreNormalizePath("   "));

            var dir1 = Path.Combine(root, "d1");
            var dir2 = Path.Combine(root, "d2");
            Directory.CreateDirectory(dir1);
            Directory.CreateDirectory(dir2);
            var target = Path.Combine(dir2, "target.txt");
            Directory.CreateDirectory(dir2);
            CoreFileCreate(target);
            Assert.Equal(target, FileSystemUtils.CoreResolveFilePath("target.txt", dir1, new[] { dir2 }));
            Assert.Equal(Path.Combine(dir1, "missing.txt"),
                FileSystemUtils.CoreResolveFilePath("missing.txt", dir1, new[] { dir2 }));
            Assert.Equal(target, FileSystemUtils.CoreResolveFilePath(target, dir1, Array.Empty<string>()));
            Assert.Equal("", FileSystemUtils.CoreResolveFilePath("   ", dir1, Array.Empty<string>()));
            Assert.Equal("", FileSystemUtils.CoreResolveFilePath(null!, dir1, Array.Empty<string>()));

            Assert.True(FileSystemUtils.CoreSetCurrentDirectory(dir1));
            Assert.Equal(Directory.GetCurrentDirectory(), FileSystemUtils.CoreCwd());
            Assert.False(FileSystemUtils.CoreSetCurrentDirectory(Path.Combine(root, "non-esiste")));
        }
        finally
        {
            FileSystemUtils.CoreSetCurrentDirectory(saved);
            Directory.Delete(root, true);
        }
    }

    [Fact]
    public void Directory_Copy_Size_Move_Delete_Sul_C()
    {
        var root = Tmp();
        try
        {
            var src = Path.Combine(root, "src");
            var sub = Path.Combine(src, "sub");
            Directory.CreateDirectory(sub);
            File.WriteAllText(Path.Combine(src, "a.txt"), "ciao");
            File.WriteAllText(Path.Combine(sub, "b.txt"), "mondo!");
            var dst = Path.Combine(root, "dst");
            FileSystemUtils.CoreDirectoryCopy(src, dst, copySubDirs: false, overwrite: false);
            Assert.True(File.Exists(Path.Combine(dst, "a.txt")));
            Assert.False(File.Exists(Path.Combine(dst, "sub", "b.txt")));

            var dst2 = Path.Combine(root, "dst2");
            FileSystemUtils.CoreDirectoryCopy(src, dst2, copySubDirs: true, overwrite: false);
            Assert.True(File.Exists(Path.Combine(dst2, "sub", "b.txt")));
            var dupDest = Assert.Throws<IOException>(() =>
                FileSystemUtils.CoreDirectoryCopy(src, dst2, copySubDirs: true, overwrite: false));
            Assert.Equal($"File già esistente nella destinazione: {dst2}", dupDest.Message);
            FileSystemUtils.CoreDirectoryCopy(src, dst2, copySubDirs: true, overwrite: true);

            var di = FileSystemUtils.CoreCreateDirectory(Path.Combine(root, "x", "y", "z"));
            Assert.True(Directory.Exists(Path.Combine(root, "x", "y", "z")));
            Assert.Equal(Path.Combine(root, "x", "y", "z"), di.FullName);
            var di2 = FileSystemUtils.CoreCreateDirectoryFromFileInfo(new FileInfo(Path.Combine(root, "a", "f.txt")));
            Assert.NotNull(di2);
            Assert.True(Directory.Exists(Path.Combine(root, "a")));

            Assert.Equal(4, FileSystemUtils.CoreDirectorySize(new DirectoryInfo(src), false));
            Assert.Equal(10, FileSystemUtils.CoreDirectorySize(new DirectoryInfo(src), true));

            var moved = Path.Combine(root, "moved");
            FileSystemUtils.CoreMoveDirectory(dst, moved);
            Assert.False(Directory.Exists(dst));
            Assert.True(File.Exists(Path.Combine(moved, "a.txt")));
            FileSystemUtils.CoreDeleteDirectory(moved, true);
            Assert.False(Directory.Exists(moved));
            var missingDir = Assert.Throws<DirectoryNotFoundException>(() =>
                FileSystemUtils.CoreDeleteDirectory(moved, true));
            Assert.Equal($"Directory non trovata: {moved}", missingDir.Message);
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void File_Ops_CountLines_Sul_C()
    {
        var root = Tmp();
        try
        {
            var f = Path.Combine(root, "nested", "file.txt");
            FileSystemUtils.CoreCreateEmptyFile(f);
            Assert.True(FileSystemUtils.CoreFileExists(f));
            Assert.Equal(0, FileSystemUtils.CoreGetFileSize(f));
            Assert.Equal(0, FileSystemUtils.CoreCountLines(f));

            File.WriteAllText(f, "a\nb\n");
            Assert.Equal(2, FileSystemUtils.CoreCountLines(f));
            Assert.Equal(4, FileSystemUtils.CoreGetFileSize(f));
            File.WriteAllText(f, "a\r\nb\r\nc");
            Assert.Equal(3, FileSystemUtils.CoreCountLines(f));

            var copy = Path.Combine(root, "copy.txt");
            FileSystemUtils.CoreCopyFile(f, copy);
            Assert.Equal(3, FileSystemUtils.CoreCountLines(new FileInfo(f)));
            File.WriteAllText(copy, "x");
            var existingFile = Assert.Throws<IOException>(() =>
                FileSystemUtils.CoreCopyFile(f, copy, overwrite: false));
            Assert.Equal($"File già esistente: {copy}", existingFile.Message);
            FileSystemUtils.CoreCopyFile(f, copy, overwrite: true);
            Assert.Equal(FileSystemUtils.CoreGetFileSize(f), FileSystemUtils.CoreGetFileSize(copy));

            var moved = Path.Combine(root, "moved.txt");
            FileSystemUtils.CoreMoveFile(copy, moved);
            Assert.False(File.Exists(copy));
            Assert.True(File.Exists(moved));
            FileSystemUtils.CoreDeleteFile(moved);
            var missingDelete = Assert.Throws<FileNotFoundException>(() =>
                FileSystemUtils.CoreDeleteFile(moved));
            Assert.Equal($"File non trovato: {moved}", missingDelete.Message);
            var missingMove = Assert.Throws<FileNotFoundException>(() =>
                FileSystemUtils.CoreMoveFile(moved, copy));
            Assert.Equal($"File non trovato: {moved}", missingMove.Message);
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void Metadati_Tempi_File_Sul_C()
    {
        var root = Tmp();
        try
        {
            var f = Path.Combine(root, "tempi.txt");
            var missing = Path.Combine(root, "manca.txt");
            Assert.Equal(DateTime.MinValue, FileSystemUtils.CoreGetLastWriteTime(missing));
            Assert.Equal(DateTime.MinValue, FileSystemUtils.CoreGetCreationTime(missing));
            Assert.Equal(DateTime.MinValue, FileSystemUtils.CoreGetLastAccessTime(missing));

            File.WriteAllText(f, "x");
            var writeUtc = new DateTime(2026, 1, 2, 3, 4, 5, DateTimeKind.Utc);
            File.SetLastWriteTimeUtc(f, writeUtc);
            File.SetLastAccessTimeUtc(f, writeUtc.AddMinutes(7));
            Assert.Equal(File.GetLastWriteTime(f), FileSystemUtils.CoreGetLastWriteTime(f));
            Assert.Equal(File.GetLastAccessTime(f), FileSystemUtils.CoreGetLastAccessTime(f));
            Assert.Equal(File.GetCreationTime(f), FileSystemUtils.CoreGetCreationTime(f));
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void Temp_Dir_E_File_Sul_C()
    {
        var dir = FileSystemUtils.CoreGetTempDirectory();
        Assert.False(string.IsNullOrEmpty(dir));
        Assert.True(Path.IsPathRooted(dir));
        Assert.EndsWith(Path.DirectorySeparatorChar.ToString(), dir);
        var file = FileSystemUtils.CoreGetTempFileName();
        try
        {
            Assert.True(File.Exists(file));
            Assert.StartsWith(dir, file);
            Assert.EndsWith(".tmp", file);
        }
        finally
        {
            try { File.Delete(file); } catch { }
        }
    }

    [Fact]
    public void Directory_Enumeration_Sul_C()
    {
        var root = Tmp();
        try
        {
            var sub = Path.Combine(root, "sub");
            var deep = Path.Combine(sub, "deep");
            Directory.CreateDirectory(deep);
            File.WriteAllText(Path.Combine(root, "a.txt"), "a");
            File.WriteAllText(Path.Combine(root, "b.log"), "b");
            File.WriteAllText(Path.Combine(sub, "d.txt"), "d");
            File.WriteAllText(Path.Combine(deep, "e.txt"), "e");

            static string[] Names(IEnumerable<string> paths)
                => paths.Select(Path.GetFileName).OrderBy(x => x, StringComparer.Ordinal).ToArray()!;

            Assert.Equal(["a.txt", "b.log"], Names(FileSystemUtils.CoreGetFiles(root)));
            Assert.Equal(["a.txt"], Names(FileSystemUtils.CoreGetFiles(root, "*.txt")));
            Assert.Equal(["a.txt", "d.txt", "e.txt"],
                Names(FileSystemUtils.CoreGetFiles(root, "*.txt", SearchOption.AllDirectories)));
            Assert.Equal(["sub"], Names(FileSystemUtils.CoreGetDirectories(root)));
            Assert.Equal(["deep", "sub"],
                Names(FileSystemUtils.CoreGetDirectories(root, SearchOption.AllDirectories)));
            Assert.Equal(["a.txt", "b.log", "sub"],
                Names(FileSystemUtils.CoreEnumerateFileSystemEntries(root)));

            var distinct = FileSystemUtils.CoreGetFilesWhere(new DirectoryInfo(root),
                ["*.txt", "*.txt"], SearchOption.AllDirectories, f => true);
            Assert.Equal(3, distinct.Length);
            var where = FileSystemUtils.CoreGetFilesWhere(new DirectoryInfo(root),
                ["*.txt", "*.log"], SearchOption.AllDirectories, f => f.Name == "d.txt");
            Assert.Equal(["d.txt"], where.Select(f => f.Name).ToArray());
            Assert.Empty(FileSystemUtils.CoreGetFiles(Path.Combine(root, "missing")));
            Assert.Empty(FileSystemUtils.CoreGetDirectories(Path.Combine(root, "missing")));
            Assert.Empty(FileSystemUtils.CoreGetFilesWhere(new DirectoryInfo(root), "*.log", f => f.Name == "a.txt"));
        }
        finally { Directory.Delete(root, true); }
    }

    [Fact]
    public void SpecialFolder_Parse_Sul_C()
    {
        Assert.Equal(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),
            FileSystemUtils.CoreGetFolderPath("ApplicationData"));
        Assert.Equal(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            FileSystemUtils.CoreGetFolderPath("  localapplicationdata  "));
        Assert.Equal(Environment.GetFolderPath(Environment.SpecialFolder.CommonDocuments),
            FileSystemUtils.CoreGetFolderPath("CommonDocuments"));
        Assert.Equal(Environment.GetFolderPath((Environment.SpecialFolder)26),
            FileSystemUtils.CoreGetFolderPath("26"));
        Assert.Equal(Environment.GetFolderPath((Environment.SpecialFolder)2),
            FileSystemUtils.CoreGetFolderPath("Desktop, Programs"));
        Assert.Throws<ArgumentException>(() => FileSystemUtils.CoreGetFolderPath(" "));
        var invalid = Assert.Throws<ArgumentException>(() => FileSystemUtils.CoreGetFolderPath("NoSuchFolder"));
        Assert.StartsWith("Nome di cartella speciale non valido: 'NoSuchFolder'. Valori validi: Desktop, Programs, ",
            invalid.Message);
        Assert.Contains("CDBurning", invalid.Message);
        Assert.Throws<ArgumentException>(() => FileSystemUtils.CoreGetFolderPath("Desktop,"));
    }

    [Fact]
    public void Stringhe_Percorso_Sul_C()
    {
        var root = Tmp();
        try
        {
            var deep = Path.Combine(root, "a", "b", "c.txt");
            Assert.Equal(Path.Combine(root, "a"), FileSystemUtils.CoreGetParentDirectoryFromFilePath(deep));
            var emptyFile = Assert.Throws<ArgumentException>(() =>
                FileSystemUtils.CoreGetParentDirectoryFromFilePath("   "));
            Assert.StartsWith("Il percorso del file non può essere vuoto.", emptyFile.Message);
            var rootFile = Assert.Throws<InvalidOperationException>(() =>
                FileSystemUtils.CoreGetParentDirectoryFromFilePath("file.txt"));
            Assert.Equal("Impossibile determinare la directory del file (percorso radice?)", rootFile.Message);
            Assert.Throws<InvalidOperationException>(() =>
                FileSystemUtils.CoreGetParentDirectoryFromFilePath("/a"));

            Assert.Equal(Path.GetDirectoryName(deep),
                FileSystemUtils.CoreCompilationProjectPathNormalized(deep));
            var invalidCompile = Assert.Throws<ArgumentException>(() =>
                FileSystemUtils.CoreCompilationProjectPathNormalized("   "));
            Assert.StartsWith("Il percorso filePath non è valido.", invalidCompile.Message);
            Assert.Equal(Path.GetDirectoryName(deep), FileSystemUtils.CoreSourceCodeDirectory(deep));
            Assert.Equal("", FileSystemUtils.CoreSourceCodeDirectory("   "));
            if (FileSystemUtils.CoreAppPath().Length > 1)
                Assert.False(FileSystemUtils.CoreAppPath().EndsWith(Path.DirectorySeparatorChar));

            string[] samples =
            [
                "", "/", "//", "///", "a", "a/", "a//", "/a", "/a/", "/a/b", "/a/b/",
                "a/b", "a/b/", "a//b", "/a//b", "./a", "../a", "a/.", "/a/.", "a/..",
                ".bashrc", "dir/.x", "dir/x.", "a.", "a.tar.gz", "dir/x.y/z"
            ];
            foreach (var s in samples)
            {
                Assert.Equal(Path.GetExtension(s), FileSystemUtils.CoreGetExtension(s));
                Assert.Equal(Path.GetFileName(s), FileSystemUtils.CoreGetFileName(s));
                Assert.Equal(Path.GetFileNameWithoutExtension(s),
                    FileSystemUtils.CoreGetFileNameWithoutExtension(s));
                Assert.Equal(Path.GetDirectoryName(s) ?? "", FileSystemUtils.CoreGetDirectoryName(s));
                Assert.Equal(Path.ChangeExtension(s, ".x"), FileSystemUtils.CoreChangeExtension(s, ".x"));
                Assert.Equal(Path.ChangeExtension(s, null), FileSystemUtils.CoreChangeExtension(s, null));
                Assert.Equal(Path.ChangeExtension(s, ""), FileSystemUtils.CoreChangeExtension(s, ""));
                Assert.Equal(Path.IsPathRooted(s), FileSystemUtils.CoreIsPathRooted(s));
            }
            Assert.Equal(Path.Combine(FileSystemUtils.CoreProjectPath(), "sub"),
                FileSystemUtils.CoreProjectFolder("sub"));
            Assert.Equal("/tmp/assoluto", FileSystemUtils.CoreProjectFolder("/tmp/assoluto"));

            Assert.Null(FileSystemUtils.CoreGetExtension(null!));
            Assert.Null(FileSystemUtils.CoreGetFileName(null!));
            Assert.Null(FileSystemUtils.CoreGetFileNameWithoutExtension(null!));
            Assert.Null(FileSystemUtils.CoreChangeExtension(null!, ".x"));
            Assert.Equal("", FileSystemUtils.CoreCombinePaths());

            string[][] combos =
            [
                ["a", "b"], ["a/", "b"], ["a", "/b", "c"], ["a", "", "b"], ["", "a"],
                ["", ""], ["/", "a"], ["a", "b.txt"]
            ];
            foreach (var c in combos)
                Assert.Equal(Path.Combine(c), FileSystemUtils.CoreCombinePaths(c));

            (string Base, string Target)[] rels =
            [
                (Path.Combine(root, "a", "b"), Path.Combine(root, "a", "b", "c", "d")),
                (Path.Combine(root, "a", "b"), Path.Combine(root, "a", "x")),
                ("rel/a/b", "rel/a/b/c"),
                ("rel/a/b", "rel/a"),
                (root, Path.Combine(root, "a")),
                (Path.Combine(root, "a"), root),
                (root, root),
            ];
            foreach (var (b, t) in rels)
                Assert.Equal(Path.GetRelativePath(b, t), FileSystemUtils.CoreGetRelativePath(b, t));
        }
        finally { Directory.Delete(root, true); }
    }

    private static void CoreFileCreate(string path) => File.WriteAllText(path, "x");
}
