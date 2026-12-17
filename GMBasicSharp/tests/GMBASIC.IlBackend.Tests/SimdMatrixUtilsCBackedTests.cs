// FILE: tests/GMBASIC.IlBackend.Tests/SimdMatrixUtilsCBackedTests.cs
// Verifica Clamp/Fill/Map/ToString di SimdMatrix sul kernel C (gmb_mxf_*).
using System.Globalization;
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class SimdMatrixUtilsCBackedTests
{
    [Fact]
    public void Clamp_Fill_Map_Sul_C()
    {
        var m = new SimdMatrix([-2.0, 0.5, 2.0, double.NaN, -0.0, double.PositiveInfinity], 2, 3);
        m.Clamp(0.0, 1.0);
        Assert.Equal(0.0, m[0, 0]);
        Assert.Equal(0.5, m[0, 1]);
        Assert.Equal(1.0, m[0, 2]);
        Assert.True(double.IsNaN(m[1, 0]));
        Assert.Equal(0.0, m[1, 1]);
        Assert.Equal(1.0, m[1, 2]);

        var mapped = m.Map(x => double.IsNaN(x) ? -1.0 : x * 2.0);
        Assert.Equal(-1.0, mapped[1, 0]);
        Assert.Equal(2.0, mapped[1, 2]);

        m.MapInPlace(x => x + 10.0);
        Assert.True(double.IsNaN(m[1, 0]));
        Assert.Equal(10.5, m[0, 1]);

        m.Fill(3.25);
        Assert.All(m.ToArray(), v => Assert.Equal(3.25, v));

        Assert.Throws<InvalidOperationException>(() => m.MapInPlace(_ => throw new InvalidOperationException("boom")));
    }

    [Fact]
    public void ToString_0_3_CultureAware_Sul_C()
    {
        var m = new SimdMatrix([1.2345, 2.0, -0.0004, 10.0, double.NaN, double.PositiveInfinity,
            -0.0, 9.9995, 1e20, double.NegativeInfinity, 0.0005, 123.4567], 3, 4);
        var prev = Thread.CurrentThread.CurrentCulture;
        try
        {
            Thread.CurrentThread.CurrentCulture = CultureInfo.InvariantCulture;
            var nl = Environment.NewLine;
            var expected =
                $"1.235\t2\t-0\t10\t{nl}" +
                $"NaN\tInfinity\t-0\t10\t{nl}" +
                $"100000000000000000000\t-Infinity\t0.001\t123.457\t{nl}";
            Assert.Equal(expected, m.ToString());

            var it = CultureInfo.GetCultureInfo("it-IT");
            Thread.CurrentThread.CurrentCulture = it;
            Assert.StartsWith($"1,235\t2\t-0\t10\t{nl}", m.ToString());
        }
        finally { Thread.CurrentThread.CurrentCulture = prev; }
    }
}
