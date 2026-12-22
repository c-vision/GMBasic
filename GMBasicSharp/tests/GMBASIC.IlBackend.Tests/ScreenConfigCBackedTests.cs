// FILE: tests/GMBASIC.IlBackend.Tests/ScreenConfigCBackedTests.cs
// Verifica heuristiche ScreenConfig sul kernel C (font legacy mono + mappa PETSCII).
using CommonLib.Screens;
using Xunit;

namespace Basic.IlBackend.Tests;

public class ScreenConfigCBackedTests
{
    [Fact]
    public void Font_Legacy_Mono_E_Mappa_Petscii_Sul_C()
    {
        var monaco = ScreenConfig.GetOptimalConfigForMonospaceRepl("Monaco", 14, 100, 40);
        Assert.Equal(SdlFontHinting.Monospace, monaco.FontHinting);
        Assert.False(monaco.UseLogicalSizeScaling);
        Assert.False(monaco.UseNativeResolutionRendering);
        Assert.Equal("Monaco", monaco.FontPath);
        Assert.Equal(14, monaco.FontSize);

        var spaced = ScreenConfig.GetOptimalConfigForMonospaceRepl(" Courier New PS ", 15, 90, 35);
        Assert.Equal(SdlFontHinting.Monospace, spaced.FontHinting);
        Assert.False(spaced.UseLogicalSizeScaling);

        var modern = ScreenConfig.GetOptimalConfigForMonospaceRepl("Fira Code", 16, 80, 30);
        Assert.Equal(SdlFontHinting.Normal, modern.FontHinting);
        Assert.True(modern.UseLogicalSizeScaling);
        Assert.True(modern.UseNativeResolutionRendering);
        Assert.Equal(90, spaced.CharGridWidth);
        Assert.Equal(35, spaced.CharGridHeight);

        var map = ScreenConfig.GetC64PetsciiRemapping();
        Assert.Equal(27, map.Count);
        Assert.Equal((char)218, map['╔']);
        Assert.Equal((char)197, map['╬']);
        Assert.Equal((char)223, map['▀']);

        var smallFrom = new uint[5];
        var smallTo = new uint[5];
        Assert.Equal(5, NativeScreenConfig.gmb_screen_c64_petscii_pairs(smallFrom, smallTo, smallFrom.Length));
        Assert.Equal(0x2554u, smallFrom[0]);
        Assert.Equal(218u, smallTo[0]);
    }
}
