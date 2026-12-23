// FILE: tests/GMBASIC.IlBackend.Tests/ValTypeCBackedTests.cs
// Verifica il mapping lettera VAL sul kernel C condiviso (gmb_valtype_letter, gmb_core.c).
using CommonLib.Consoles.Tui;
using Xunit;

namespace Basic.IlBackend.Tests;

public class ValTypeCBackedTests
{
    [Fact]
    public void NativeValtype_Letter_Dal_C()
    {
        Assert.Equal("U", NativeValtype.Letter(NativeValtype.NIL));
        Assert.Equal("L", NativeValtype.Letter(NativeValtype.BOOL));
        Assert.Equal("N", NativeValtype.Letter(NativeValtype.INT));
        Assert.Equal("N", NativeValtype.Letter(NativeValtype.DOUBLE));
        Assert.Equal("N", NativeValtype.Letter(NativeValtype.CURRENCY));
        Assert.Equal("C", NativeValtype.Letter(NativeValtype.STRING));
        Assert.Equal("A", NativeValtype.Letter(NativeValtype.ARRAY));
        Assert.Equal("D", NativeValtype.Letter(NativeValtype.DATETIME));
        Assert.Equal("O", NativeValtype.Letter(NativeValtype.OBJECT));
        Assert.Equal("O", NativeValtype.Letter(999));
        Assert.Equal("O", NativeValtype.Letter(-1));
    }
}
