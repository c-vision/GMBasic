// FILE: tests/GMBASIC.IlBackend.Tests/PaletteManagerCBackedTests.cs
// Verifica il registro palette sul runtime C condiviso (gmb_palette.c).
using CommonLib.Screens;
using Xunit;

namespace Basic.IlBackend.Tests;

public class PaletteManagerCBackedTests
{
    [Fact]
    public void PaletteManager_Uses_C_Registry()
    {
        var vga16 = PaletteManager.GetPalette("VGA16");
        Assert.Equal(16, vga16.Length);
        Assert.Equal(new byte[] { 0, 0, 0 }, vga16[0]);
        Assert.Equal(256, PaletteManager.GetPalette("vga256").Length);
        Assert.True(PaletteManager.TryGetPalette("Console", out var console));
        Assert.Equal(16, console!.Length);
        Assert.False(PaletteManager.TryGetPalette("NoSuchPalette", out var missing));
        Assert.Null(missing);
        Assert.Throws<KeyNotFoundException>(() => PaletteManager.GetPalette("NoSuchPalette"));

        byte[][] custom = [[1, 2, 3], [4, 5, 6]];
        PaletteManager.RegisterPalette("MyPal", custom);
        var got = PaletteManager.GetPalette("mypal");
        Assert.Equal(2, got.Length);
        Assert.Equal(new byte[] { 1, 2, 3 }, got[0]);
        Assert.Equal(new byte[] { 4, 5, 6 }, got[1]);

        PaletteManager.RegisterPalette("MYPAL", [[9, 8, 7]]);
        var overwritten = PaletteManager.GetPalette("MyPal");
        Assert.Single(overwritten);
        Assert.Equal(new byte[] { 9, 8, 7 }, overwritten[0]);
        Assert.Throws<ArgumentNullException>(() => PaletteManager.RegisterPalette(null!, custom));
        Assert.Throws<ArgumentException>(() => PaletteManager.RegisterPalette("   ", custom));
        Assert.Throws<ArgumentNullException>(() => PaletteManager.RegisterPalette("X", null!));
        Assert.Throws<ArgumentNullException>(() => PaletteManager.GetPalette(null!));
        Assert.Throws<KeyNotFoundException>(() => PaletteManager.GetPalette("   "));
        Assert.False(PaletteManager.TryGetPalette("   ", out _));
    }
}
