// FILE: tests/GMBASIC.IlBackend.Tests/FileSystemUtilsCBackedTests.cs
// Verifica FileSystemUtils sul runtime C condiviso (gmb_fsabi_*).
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
            Assert.Throws<IOException>(() =>
                FileSystemUtils.CoreDirectoryCopy(src, dst2, copySubDirs: true, overwrite: false));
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
            Assert.Throws<DirectoryNotFoundException>(() => FileSystemUtils.CoreDeleteDirectory(moved, true));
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
            Assert.Throws<IOException>(() => FileSystemUtils.CoreCopyFile(f, copy, overwrite: false));
            FileSystemUtils.CoreCopyFile(f, copy, overwrite: true);
            Assert.Equal(FileSystemUtils.CoreGetFileSize(f), FileSystemUtils.CoreGetFileSize(copy));

            var moved = Path.Combine(root, "moved.txt");
            FileSystemUtils.CoreMoveFile(copy, moved);
            Assert.False(File.Exists(copy));
            Assert.True(File.Exists(moved));
            FileSystemUtils.CoreDeleteFile(moved);
            Assert.Throws<FileNotFoundException>(() => FileSystemUtils.CoreDeleteFile(moved));
            Assert.Throws<FileNotFoundException>(() => FileSystemUtils.CoreMoveFile(moved, copy));
        }
        finally { Directory.Delete(root, true); }
    }

    private static void CoreFileCreate(string path) => File.WriteAllText(path, "x");
}
