// FILE: tests/GMBASIC.IlBackend.Tests/StringUtilsCBackedTests.cs
// Verifica i kernel stringa sul runtime C condiviso (gmb_strings.c / gmb_string_abi.c).
using System.Reflection;
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class StringUtilsCBackedTests
{
    [Fact]
    public void SplitTokens_RemoveEmpty_Sul_C()
    {
        var type = typeof(StringUtils).Assembly.GetType("CommonLib.StringUtilsNative")!;
        var split = type.GetMethod("SplitTokens", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        Assert.Equal(["a", "b", "c"],
            (string[])split.Invoke(null, new object?[] { "a\n\nb\nc\n", "\n" })!);
        Assert.Equal(["1.0.0", "1.2.0"],
            (string[])split.Invoke(null, new object?[] { "1.0.0;;1.2.0", ";" })!);
        Assert.Empty((string[])split.Invoke(null, new object?[] { null, "\n" })!);
        Assert.Empty((string[])split.Invoke(null, new object?[] { ";;", ";" })!);
        Assert.Equal(["   "], (string[])split.Invoke(null, new object?[] { "   ", ";" })!);
    }

    [Fact]
    public void Substrings_And_Lengths()
    {
        Assert.Equal("ab", StringUtils.Left("abcdef", 2));
        Assert.Equal("ef", StringUtils.Right("abcdef", 2));
        Assert.Equal("bcd", StringUtils.Mid("abcdef", 2, 3));
        Assert.Equal("cdef", StringUtils.Mid("abcdef", 3, null));
        Assert.Equal("", StringUtils.Mid("abcdef", 0, 2));
        Assert.Equal("", StringUtils.Mid("abcdef", 2, 0));
        Assert.Equal("caf", StringUtils.Left("café", 3));
        Assert.Equal("fé", StringUtils.Right("café", 2));
        Assert.Equal(4, StringUtils.CharCount("café"));
        Assert.Equal(5, StringUtils.ByteCount("café"));
        Assert.Equal(0L, StringUtils.Instr("", "", 1));
        Assert.Equal(7L, StringUtils.Instr("hello world", "WORLD", 1));
    }

    [Fact]
    public void Builders_And_Case()
    {
        Assert.Equal("aaa", StringUtils.DuplicateFirst(3, "ab"));
        Assert.Equal("xxx", StringUtils.Duplicate(3, 'x'));
        Assert.Equal("───", StringUtils.Duplicate(3, '─'));
        Assert.Equal("", StringUtils.Duplicate(-2, 'x'));
        Assert.Equal("A", StringUtils.Chr(65));
        Assert.Equal("è", StringUtils.Chr(0xE8));
        Assert.Equal("😀", StringUtils.Chr(0x1F600));
        Assert.Equal("ababab", StringUtils.Repeat("ab", 3, null));
        Assert.Equal("ab-ab-ab", StringUtils.Repeat("ab", 3, "-"));
        Assert.Equal(" 42", StringUtils.Str(42.0));
        Assert.Equal("-3.5", StringUtils.Str(-3.5));
        Assert.Equal(" 42", StringUtils.Str(42));
        Assert.Equal("-7", StringUtils.Str(-7L));
        Assert.Equal(" 42", StringUtils.Str((ulong)42));
        Assert.Equal(" 1.5", StringUtils.Str(1.5m));
        Assert.Equal("-1.5", StringUtils.Str(-1.5m));
        Assert.Equal("Ciao Mondo", StringUtils.Title("ciao mondo"));
        Assert.Equal("Ciao mondo", StringUtils.Sentence("ciao MONDO"));
        Assert.Equal("CiaoMondo", StringUtils.Pascal("ciao mondo"));
        Assert.Equal("CiaoMondo", StringUtils.Pascal("ciao_mondo"));
        Assert.Equal("ciaoMondo", StringUtils.Camel("ciao mondo"));
        Assert.Equal("ciaoMondo", StringUtils.Camel("ciao_mondo"));
        Assert.Equal(2L, StringUtils.Count("abababa", "aba"));
        Assert.Equal("**ab**", StringUtils.PadCenter("ab", 6, '*'));
        Assert.Equal("ciao \nmondo\nlungo", StringUtils.Wrap("ciao mondo lungo", 5, 0));
    }
}
