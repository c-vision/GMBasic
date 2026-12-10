// FILE: AI.Tests.VectorSq8Tests
// Storage SQ8 + scoring nel dominio int8 (parità C gmb_vecquant.c §0bis).
using Basic.SQLite.Vector;
using FluentAssertions;

namespace AI.Tests;

[Trait(AITestCategories.Name, AITestCategories.Fast)]
public sealed class VectorSq8Tests
{

    [Fact]
    public void Sq8Codec_Layout_Scale_Plus_Payload()
    {
        var v = new float[] { 1f, -2f, 0.5f, 0f };
        var blob = VectorMath.ToSq8Blob(v);
        blob.Should().HaveCount(8);
        BitConverter.ToSingle(blob, 0).Should().BeApproximately(2f / 127f, 1e-7f);
        ((sbyte)blob[4]).Should().Be(64);
        ((sbyte)blob[5]).Should().Be(-127);
        ((sbyte)blob[6]).Should().Be(32);
        ((sbyte)blob[7]).Should().Be(0);
        VectorMath.IsSq8Blob(blob, 4).Should().BeTrue();
        VectorMath.IsSq8Blob(VectorMath.ToBlob(v), 4).Should().BeFalse();
    }

    [Fact]
    public void Sq8Codec_ZeroVector_ScaleZero()
    {
        var blob = VectorMath.ToSq8Blob(new float[4]);
        BitConverter.ToSingle(blob, 0).Should().Be(0f);
        blob[4..].Should().OnlyContain(b => b == 0);
    }

    [Fact]
    public void Sq8Cosine_Matches_Float32()
    {
        var rnd = new Random(7);
        for (var t = 0; t < 20; t++)
        {
            var a = Enumerable.Range(0, 32).Select(_ => (float)(rnd.NextDouble() * 2 - 1)).ToArray();
            var b = Enumerable.Range(0, 32).Select(_ => (float)(rnd.NextDouble() * 2 - 1)).ToArray();
            var (qa, _) = VectorMath.Sq8Encode(a);
            var (qb, _) = VectorMath.Sq8Encode(b);
            VectorMath.Sq8Cosine(qa, qb).Should().BeApproximately(VectorMath.CosineSimilarity(a, b), 0.02f);
        }
    }

    [Fact]
    public void Sq8L2_Matches_Float32()
    {
        var a = new float[] { 3f, 4f };
        var (qa, sa) = VectorMath.Sq8Encode(a);
        var (qz, sz) = VectorMath.Sq8Encode(new float[2]);
        VectorMath.Sq8L2(qa, sa, qz, sz).Should().BeApproximately(5f, 0.05f);
    }

}
