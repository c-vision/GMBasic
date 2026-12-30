// FILE: tests/GMBASIC.IlBackend.Tests/ArrayUtilsCBackedTests.cs
// Verifica gli algoritmi ArrayUtils sul runtime C condiviso (gmb_arrayutils_abi.c).
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class ArrayUtilsCBackedTests
{
    [Fact]
    public void Shuffle_Reverse_BinarySearch_Join_Sul_C()
    {
        var a = new[] { 1, 2, 3, 4, 5 };
        ArrayUtils.Shuffle(a);
        Assert.Equal([1, 2, 3, 4, 5], a.OrderBy(x => x).ToArray());

        var r = new[] { 1, 2, 3, 4 };
        ArrayUtils.Reverse(r);
        Assert.Equal([4, 3, 2, 1], r);

        var sorted = new double[] { 1.0, 2.0, 3.0, 4.0, 5.0 };
        Assert.Equal(2, ArrayUtils.BinarySearch(sorted, 3.0));
        Assert.Equal(0, ArrayUtils.BinarySearch(sorted, 1.0));
        Assert.Equal(-1, ArrayUtils.BinarySearch(sorted, 6.0));

        Assert.Equal("a-b-c", ArrayUtils.Join(new[] { "a", "b", "c" }, "-"));
        Assert.Equal("a,,c", ArrayUtils.Join(new object?[] { "a", null, "c" }, ","));
        Assert.Equal("", ArrayUtils.Join(Array.Empty<string>(), ","));
    }

    [Fact]
    public void Chunk_Flatten_Pad_Zip_Sul_C()
    {
        var chunks = ArrayUtils.Chunk(new double[] { 1.0, 2.0, 3.0, 4.0, 5.0 }, 2);
        Assert.Equal(3, chunks.Length);
        Assert.Equal(new double[] { 1.0, 2.0 }, (double[])chunks.GetValue(0)!);
        Assert.Equal(new double[] { 3.0, 4.0 }, (double[])chunks.GetValue(1)!);
        Assert.Equal(new double[] { 5.0 }, (double[])chunks.GetValue(2)!);
        Assert.Throws<ArgumentOutOfRangeException>(() => ArrayUtils.Chunk(new double[] { 1.0 }, 0));
        Assert.Throws<ArgumentOutOfRangeException>(() => ArrayUtils.Chunk(new double[] { 1.0 }, -2));

        var jagged = new double[][]
        {
            new double[] { 1.0, 2.0 },
            new double[] { 3.0 },
            new double[] { 4.0, 5.0, 6.0 }
        };
        var flat = (double[])ArrayUtils.Flatten(jagged);
        Assert.Equal(new double[] { 1.0, 2.0, 3.0, 4.0, 5.0, 6.0 }, flat);

        var padded = (int[])ArrayUtils.Pad(new[] { 1, 2 }, 5, 9);
        Assert.Equal(new[] { 1, 2, 9, 9, 9 }, padded);
        var truncated = (int[])ArrayUtils.Pad(new[] { 1, 2, 3 }, 2, 9);
        Assert.Equal(new[] { 1, 2 }, truncated);
        Assert.Throws<ArgumentOutOfRangeException>(() => ArrayUtils.Pad(new[] { 1 }, -1));

        var zip = ArrayUtils.Zip(new double[] { 1.0, 2.0, 3.0 }, new double[] { 4.0, 5.0 });
        Assert.Equal(2, zip.Length);
        var row0 = (object?[])zip.GetValue(0)!;
        var row1 = (object?[])zip.GetValue(1)!;
        Assert.Equal(new object?[] { 1.0, 4.0 }, row0);
        Assert.Equal(new object?[] { 2.0, 5.0 }, row1);
        var zipErr = Assert.Throws<ArgumentException>(() => ArrayUtils.Zip());
        Assert.StartsWith("Devi fornire almeno un array a Zip.", zipErr.Message);
        Assert.Throws<ArgumentException>(() => ArrayUtils.Zip(null!));
    }
}
