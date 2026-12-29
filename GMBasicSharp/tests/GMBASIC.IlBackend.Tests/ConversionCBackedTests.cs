// FILE: tests/GMBASIC.IlBackend.Tests/ConversionCBackedTests.cs
// Verifica VAL/CSTR/HEX/OCT/BIN e formattazione scalare sul runtime C condiviso (gmb_conv_abi.c).
using System.Text;
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class ConversionCBackedTests
{
    [Fact]
    public void Val_And_CStr()
    {
        Assert.Equal(12.0, ConversionUtils.Val("  12abc"));
        Assert.Equal(1.2, ConversionUtils.Val("1.2.3"));
        Assert.Equal(1500.0, ConversionUtils.Val("1.5e3"));
        Assert.Equal(0.0, ConversionUtils.Val("xyz"));
        Assert.Equal(0.0, ConversionUtils.Val(null));

        Assert.Equal(" 2500", ConversionUtils.CStr(2500));
        Assert.Equal("-7", ConversionUtils.CStr(-7));
        Assert.Equal(" 1.23456789012346E+15", ConversionUtils.CStr(1.23456789012346e15));
        Assert.Equal(" 0", ConversionUtils.CStr(-0.0));
        Assert.Equal(" 1.5E+30", ConversionUtils.CStr(1.5e30));
        Assert.Equal("True", ConversionUtils.CStr(true));
        Assert.Equal("False", ConversionUtils.CStr(false));
        Assert.Equal("abc", ConversionUtils.CStr("abc"));
        Assert.Equal(" 1.5", ConversionUtils.CStr(1.5m));
        Assert.Equal("-2.5", ConversionUtils.CStr(-2.5m));
        Assert.Equal(" 1.5", ConversionUtils.CStr(1.5f));
        Assert.Equal("-1.5", ConversionUtils.CStr(-1.5f));
        Assert.Equal(" 0", ConversionUtils.CStr(-0.0f));

        var err = new Dictionary<string, object>
        {
            ["__err__"] = 1,
            ["Number"] = 5,
            ["LineNumber"] = 12.0,
            ["Description"] = "boom",
        };
        Assert.Equal("ERR 5 (riga 12): boom", ConversionUtils.CStr(err));
    }

    [Fact]
    public void PadOrTruncate_Uses_C_Kernel()
    {
        Assert.Equal("ab  ", ConversionUtils.PadOrTruncate("ab", 4));
        Assert.Equal("abc", ConversionUtils.PadOrTruncate("abcdef", 3));
        Assert.Equal("abc", ConversionUtils.PadOrTruncate("abc", 3));
        Assert.Equal("", ConversionUtils.PadOrTruncate("abc", 0));
        Assert.Equal("😀", ConversionUtils.PadOrTruncate("😀b", 1));
        Assert.Throws<ArgumentOutOfRangeException>(() => ConversionUtils.PadOrTruncate("abc", -1));
    }

    [Fact]
    public void Hex_Oct_Bin()
    {
        Assert.Equal("FF", ConversionUtils.Hex(255));
        Assert.Equal("FFFFFFFFFFFFFFFF", ConversionUtils.Hex(-1));
        Assert.Equal("377", ConversionUtils.Oct(255));
        Assert.Equal("11111111", ConversionUtils.Bin(255));
        Assert.Equal("0", ConversionUtils.Bin(0));
    }

    [Fact]
    public void AppendFormatted_And_Gfx()
    {
        var sb = new StringBuilder();
        ConversionUtils.AppendFormattedValue(sb, 3);
        ConversionUtils.AppendFormattedValue(sb, -2);
        ConversionUtils.AppendFormattedValue(sb, 1.5);
        ConversionUtils.AppendFormattedValue(sb, true);
        Assert.Equal(" 3 -2  1.5 True", sb.ToString());

        var arr = new StringBuilder();
        ConversionUtils.AppendFormattedValue(arr, new object?[] { "a", 1, 2.5 });
        Assert.Equal("[a,  1 ,  2.5 ]", arr.ToString());

        var dict = new StringBuilder();
        ConversionUtils.AppendFormattedValue(dict, new Dictionary<string, object?> { ["a"] = 1, ["b"] = true });
        Assert.Equal("{a:  1 , b: True}", dict.ToString());

        var gfx = new StringBuilder();
        ConversionUtils.AppendFormattedGfxValue(gfx, new DateTime(2026, 1, 2, 3, 4, 5));
        ConversionUtils.AppendFormattedGfxValue(gfx, 1.5);
        Assert.Equal("2026-01-02 03:04:051.5", gfx.ToString());

        var gfx2 = new StringBuilder();
        ConversionUtils.AppendFormattedGfxValue(gfx2, new DateOnly(2026, 1, 2));
        ConversionUtils.AppendFormattedGfxValue(gfx2, new TimeOnly(3, 4, 5));
        Assert.Equal("2026-01-0203:04:05", gfx2.ToString());

        var wrapped = new StringBuilder();
        ConversionUtils.AppendFormattedValue(wrapped, 1.5m);
        ConversionUtils.AppendFormattedValue(wrapped, -2.5m);
        Assert.Equal(" 1.5 -2.5 ", wrapped.ToString());
    }
}
