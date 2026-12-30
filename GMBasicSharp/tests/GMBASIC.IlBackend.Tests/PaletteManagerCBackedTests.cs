// FILE: tests/GMBASIC.IlBackend.Tests/PaletteManagerCBackedTests.cs
// Verifica il registro palette sul runtime C condiviso (gmb_palette.c).
using System.Text.Json;
using System.Text.Json.Serialization;
using CommonLib.Screens;
using Xunit;

namespace Basic.IlBackend.Tests;

public class PaletteManagerCBackedTests
{
    private sealed record PaletteHolder
    {
        [JsonConverter(typeof(PaletteConverter))]
        public byte[][]? Palette { get; init; }
    }

    [Fact]
    public void PaletteConverter_Uses_C_Fallback()
    {
        var console = PaletteManager.GetPalette("Console");

        var empty = JsonSerializer.Deserialize<PaletteHolder>("{\"Palette\":\"\"}")!.Palette;
        Assert.NotNull(empty);
        Assert.Equal(console.Length, empty!.Length);
        Assert.Equal(console[0], empty[0]);

        var missing = JsonSerializer.Deserialize<PaletteHolder>("{\"Palette\":\"NoSuchPaletteForTest\"}")!.Palette;
        Assert.NotNull(missing);
        Assert.Equal(console.Length, missing!.Length);
        Assert.Equal(console[0], missing[0]);

        var vga = JsonSerializer.Deserialize<PaletteHolder>("{\"Palette\":\"VGA16\"}")!.Palette;
        Assert.NotNull(vga);
        Assert.Equal(16, vga!.Length);
    }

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
        var missingErr = Assert.Throws<KeyNotFoundException>(() => PaletteManager.GetPalette("NoSuchPalette"));
        Assert.Equal("Nessuna palette con nome 'NoSuchPalette' è stata trovata nel registro.", missingErr.Message);

        byte[][] custom = [[1, 2, 3], [4, 5, 6]];
        PaletteManager.RegisterPalette("MyPal", custom);
        var got = PaletteManager.GetPalette("mypal");
        Assert.Equal(2, got.Length);
        Assert.Equal(new byte[] { 1, 2, 3 }, got[0]);
        Assert.Equal(new byte[] { 4, 5, 6 }, got[1]);

        byte[][] sparse = [[], [7], [8, 9], [10, 11, 12], null!];
        PaletteManager.RegisterPalette("SparsePal", sparse);
        var gotSparse = PaletteManager.GetPalette("SparsePal");
        Assert.Equal(5, gotSparse.Length);
        Assert.Equal(new byte[] { 0, 0, 0 }, gotSparse[0]);
        Assert.Equal(new byte[] { 7, 0, 0 }, gotSparse[1]);
        Assert.Equal(new byte[] { 8, 9, 0 }, gotSparse[2]);
        Assert.Equal(new byte[] { 10, 11, 12 }, gotSparse[3]);
        Assert.Equal(new byte[] { 0, 0, 0 }, gotSparse[4]);

        PaletteManager.RegisterPalette("MYPAL", [[9, 8, 7]]);
        var overwritten = PaletteManager.GetPalette("MyPal");
        Assert.Single(overwritten);
        Assert.Equal(new byte[] { 9, 8, 7 }, overwritten[0]);
        Assert.Throws<ArgumentNullException>(() => PaletteManager.RegisterPalette(null!, custom));
        var emptyName = Assert.Throws<ArgumentException>(() => PaletteManager.RegisterPalette("   ", custom));
        Assert.StartsWith("Il nome della palette non può essere vuoto.", emptyName.Message);
        Assert.Throws<ArgumentNullException>(() => PaletteManager.RegisterPalette("X", null!));
        Assert.Throws<ArgumentNullException>(() => PaletteManager.GetPalette(null!));
        Assert.Throws<KeyNotFoundException>(() => PaletteManager.GetPalette("   "));
        Assert.False(PaletteManager.TryGetPalette("   ", out _));
    }
}
