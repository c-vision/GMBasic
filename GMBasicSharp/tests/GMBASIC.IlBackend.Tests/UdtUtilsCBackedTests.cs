// FILE: tests/GMBASIC.IlBackend.Tests/UdtUtilsCBackedTests.cs
// Verifica registro handle VARPTR e allineamento UDT sul runtime C condiviso.
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class UdtUtilsCBackedTests
{
    [Fact]
    public void VarPtr_E_UdtAligned()
    {
        Assert.Equal(0, UdtUtils.VarPtr(null));
        var a = UdtUtils.VarPtr(42);
        var b = UdtUtils.VarPtr(42);
        Assert.True(a >= 0x100000);
        Assert.Equal(a, b);
        var obj = new object();
        var pa = UdtUtils.VarPtr(obj);
        Assert.True(pa >= 0x100000);
        Assert.Equal(pa, UdtUtils.VarPtr(obj));
        Assert.NotEqual(pa, UdtUtils.VarPtr(new object()));

        Assert.Equal(8, UdtUtils.UdtAligned(1, 2, 4, 8));
        Assert.Equal(4, UdtUtils.UdtAligned(1, 4));
        Assert.Equal(2, UdtUtils.UdtAligned(1, 2));
        Assert.Equal(1, UdtUtils.UdtAligned(1));
        Assert.Equal(1, UdtUtils.UdtAligned());
    }
}
