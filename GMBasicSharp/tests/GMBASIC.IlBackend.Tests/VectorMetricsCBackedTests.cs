// FILE: tests/GMBASIC.IlBackend.Tests/VectorMetricsCBackedTests.cs
// Verifica guardie di dominio delle metriche vettoriali nel runtime C (gmb_anf_vector_*_checked).
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class VectorMetricsCBackedTests
{
    [Fact]
    public void Metriche_Vettoriali_Guardie_Nel_C()
    {
        var a = new[] { 1.0, 2.0, 3.0 };
        var b = new[] { 4.0, 5.0, 8.0 };

        Assert.Equal(11.0, Numerics.VectorManhattan(a, b), 12);
        Assert.Equal(5.0, Numerics.VectorChebyshev(a, b), 12);
        Assert.Equal(1.0 - 38.0 / (Math.Sqrt(14) * Math.Sqrt(105)), Numerics.VectorCosineDistance(a, b), 12);
        Assert.Equal(179.0, Math.Pow(Numerics.VectorMinkowski(a, b, 3), 3), 10);

        // null / lunghezze diverse → NaN deciso dal C
        Assert.True(double.IsNaN(Numerics.VectorManhattan(null!, b)));
        Assert.True(double.IsNaN(Numerics.VectorChebyshev(a, null!)));
        Assert.True(double.IsNaN(Numerics.VectorCosineDistance(a, new[] { 1.0, 2.0 })));
        Assert.True(double.IsNaN(Numerics.VectorMinkowski(a, new[] { 1.0 }, 2)));
        Assert.True(double.IsNaN(Numerics.VectorMinkowski(null!, b, 2)));

        // p nullo, negativo o NaN → NaN
        Assert.True(double.IsNaN(Numerics.VectorMinkowski(a, b, 0)));
        Assert.True(double.IsNaN(Numerics.VectorMinkowski(a, b, -1)));
        Assert.True(double.IsNaN(Numerics.VectorMinkowski(a, b, double.NaN)));

        // norma nulla → NaN
        Assert.True(double.IsNaN(Numerics.VectorCosineDistance(new[] { 0.0 }, new[] { 0.0 })));
    }
}
