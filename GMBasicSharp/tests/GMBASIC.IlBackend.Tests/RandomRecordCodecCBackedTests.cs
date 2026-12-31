// FILE: tests/GMBASIC.IlBackend.Tests/RandomRecordCodecCBackedTests.cs
// Verifica il codec RECORD sul runtime C condiviso (gmb_record.c).
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class RandomRecordCodecCBackedTests
{
    [Fact]
    public void Descriptor_And_RecordSize()
    {
        Assert.Equal("Bad record length", RandomRecordCodec.BadRecordLengthMessage);
        var (names, tokens) = RandomRecordCodec.ParseDescriptor("ID:l;Nome:s5;Attivo:t;");
        Assert.Equal(new[] { "ID", "Nome", "Attivo" }, names);
        Assert.Equal("ls5t", tokens);
        Assert.Equal(15, RandomRecordCodec.RecordSize(tokens));
        Assert.Equal(0, RandomRecordCodec.RecordSize(""));
    }

    [Fact]
    public void Encode_Decode_Canonical_Layout()
    {
        var buf = RandomRecordCodec.Encode("ls5t", new object?[] { 1234567890123L, "abc", true }, 16);
        Assert.Equal(16, buf.Length);
        Assert.Equal(new byte[] { 0xCB, 0x04, 0xFB, 0x71, 0x1F, 0x01, 0x00, 0x00 }, buf[0..8]);
        Assert.Equal((byte)'a', buf[8]);
        Assert.Equal((byte)' ', buf[11]);
        Assert.Equal(0, buf[13]);
        Assert.Equal(1, buf[14]);
        Assert.Equal(0, buf[15]);

        var values = RandomRecordCodec.Decode("ls5t", buf);
        Assert.Equal(3, values.Length);
        Assert.Equal(1234567890123L, values[0]);
        Assert.Equal("abc  ", values[1]);
        Assert.Equal(-1.0, values[2]);

        var money = RandomRecordCodec.Encode("c", new object?[] { 1500.75 }, 16);
        var back = RandomRecordCodec.Decode("c", money);
        Assert.Equal(1500.75, back[0]);

        // Coercizione in C: TRUE/FALSE e testo numerico invariante (non numerico → 0).
        var coerced = RandomRecordCodec.Encode("dddd",
            new object?[] { " 2.5e1 ", "non-num", "0x1p2", false }, 32);
        var coercedBack = RandomRecordCodec.Decode("dddd", coerced);
        Assert.Equal(25.0, coercedBack[0]);
        Assert.Equal(0.0, coercedBack[1]);
        Assert.Equal(0.0, coercedBack[2]);
        Assert.Equal(0.0, coercedBack[3]);
        var trueField = RandomRecordCodec.Encode("d", new object?[] { true }, 8);
        Assert.Equal(-1.0, RandomRecordCodec.Decode("d", trueField)[0]);
    }

    [Fact]
    public void Put_Get_Stream_And_Errors()
    {
        using var ms = new MemoryStream();
        Assert.Equal(-1, RandomRecordCodec.Put(ms, 1, "l", new object?[] { 1L }));
        RandomRecordCodec.MarkRandom(ms, 64);
        Assert.True(RandomRecordCodec.IsRandom(ms));
        Assert.Equal(-2, RandomRecordCodec.Put(ms, 1, "s70", new object?[] { "x" }));
        Assert.Equal(0, RandomRecordCodec.Put(ms, 2, "s5", new object?[] { "Paolo" }));
        Assert.Equal(0, RandomRecordCodec.Get(ms, 2, "s5", out var vals));
        Assert.Equal("Paolo", vals[0]);
        Assert.Equal(0, RandomRecordCodec.Get(ms, 1, "s5", out var empty));
        Assert.Equal("     ", empty[0]);
        Assert.Equal(128, ms.Length);

        using var defaultStream = new MemoryStream();
        RandomRecordCodec.MarkRandom(defaultStream, 0);
        Assert.Equal(0, RandomRecordCodec.Put(defaultStream, 1, "s5", new object?[] { "x" }));
        Assert.Equal(128, defaultStream.Length);
        Assert.Equal(-2, RandomRecordCodec.Get(defaultStream, 1, "s130", out _));

        using var seekStream = new MemoryStream();
        RandomRecordCodec.MarkRandom(seekStream, 16);
        Assert.Equal(0, RandomRecordCodec.Put(seekStream, 3, "d", new object?[] { 3.5 }));
        Assert.Equal(48, seekStream.Length);
        Assert.Equal(0, RandomRecordCodec.Get(seekStream, 3, "d", out var rec3));
        Assert.Equal(3.5, rec3[0]);
        seekStream.Position = 0;
        Assert.Equal(0, RandomRecordCodec.Put(seekStream, 0, "d", new object?[] { 9.25 }));
        Assert.Equal(0, RandomRecordCodec.Get(seekStream, 1, "d", out var rec1));
        Assert.Equal(9.25, rec1[0]);
    }
}
