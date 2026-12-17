// FILE: tests/GMBASIC.IlBackend.Tests/CryptoCBackedTests.cs
// Verifica le primitive di CryptoUtils sul runtime C condiviso (gmb_runtime_core).
using System.Security.Cryptography;
using System.Text;
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class CryptoCBackedTests
{
    [Fact]
    public void Hash_And_Hmac()
    {
        var hello = Encoding.UTF8.GetBytes("hello");
        Assert.Equal("5d41402abc4b2a76b9719d911017c592", Convert.ToHexString(CryptoUtils.CoreHashData("MD5", hello)).ToLowerInvariant());
        Assert.Equal("aaf4c61ddcc5e8a2dabede0f3b482cd9aea9434d", Convert.ToHexString(CryptoUtils.CoreHashData("SHA1", hello)).ToLowerInvariant());
        Assert.Equal("2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824", Convert.ToHexString(CryptoUtils.CoreHashData("SHA256", hello)).ToLowerInvariant());
        Assert.Equal("59e1748777448c69de6b800d7a33bbfb9ff1b463e44354c3553bcdb9c666fa90125a3c79f90397bdf5f6a13de828684f",
            Convert.ToHexString(CryptoUtils.CoreHashData("SHA384", hello)).ToLowerInvariant());
        var abc = Encoding.UTF8.GetBytes("abc");
        Assert.Equal("23097d223405d8228642a477bda255b32aadbce4bda0b3f7e36c9da7",
            Convert.ToHexString(CryptoUtils.CoreHashData("SHA224", abc)).ToLowerInvariant());
        Assert.Equal("cb00753f45a35e8bb5a03d699ac65007272c32ab0eded1631a8b605a43ff5bed8086072ba1e7cc2358baeca134c825a7",
            Convert.ToHexString(CryptoUtils.CoreHashData("SHA384", abc)).ToLowerInvariant());
        Assert.Equal("3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532",
            Convert.ToHexString(CryptoUtils.CoreHashData("SHA3-256", abc)).ToLowerInvariant());
        Assert.Equal("b751850b1a57168a5693cd924b6b096e08f621827444f70d884f5d0240d2712e10e116e9192af3c91a7ec57647e3934057340b4cf408d5a56592f8274eec53f0",
            Convert.ToHexString(CryptoUtils.CoreHashData("SHA3-512", abc)).ToLowerInvariant());
        Assert.Equal("a7ffc6f8bf1ed76651c14756a061d662f580ff4de43b49fa82d80a4b80f8434a",
            Convert.ToHexString(CryptoUtils.CoreHashData("SHA3-256", Array.Empty<byte>())).ToLowerInvariant());

        var key = Encoding.UTF8.GetBytes("key");
        var msg = Encoding.UTF8.GetBytes("data");
        Assert.Equal("5031fe3d989c6d1537a013fa6e739da23463fdaec3b70137d828e36ace221bd0",
            Convert.ToHexString(CryptoUtils.CoreHmac("SHA256", key, msg)).ToLowerInvariant());
        Assert.Equal("3c5953a18f7303ec653ba170ae334fafa08e3846f2efe317b87efce82376253cb52a8c31ddcde5a3a2eee183c2b34cb91f85e64ddbc325f7692b199473579c58",
            Convert.ToHexString(CryptoUtils.CoreHmac("SHA512", key, msg)).ToLowerInvariant());
        var kMd5 = Enumerable.Repeat((byte)0x0b, 16).ToArray();
        var kSha1 = Enumerable.Repeat((byte)0x0b, 20).ToArray();
        var hi = Encoding.UTF8.GetBytes("Hi There");
        Assert.Equal("9294727a3638bb1c13f48ef8158bfc9d",
            Convert.ToHexString(CryptoUtils.CoreHmac("MD5", kMd5, hi)).ToLowerInvariant());
        Assert.Equal("b617318655057264e28bc0b6fb378c8ef146be00",
            Convert.ToHexString(CryptoUtils.CoreHmac("SHA1", kSha1, hi)).ToLowerInvariant());
    }

    [Fact]
    public void Aes_Password_Encoding_Random()
    {
        var plain = Encoding.UTF8.GetBytes("contenuto segreto");
        var enc = CryptoUtils.CoreAesEncrypt(plain, "pass");
        Assert.Equal(plain, CryptoUtils.CoreAesDecrypt(enc, "pass"));
        Assert.Throws<AuthenticationTagMismatchException>(() => CryptoUtils.CoreAesDecrypt(enc, "altra"));

        var b = new byte[] { 0, 1, 2, 253, 254, 255 };
        Assert.Equal(b, CryptoUtils.CoreFromBase64(CryptoUtils.CoreToBase64(b)));
        Assert.Equal(b, CryptoUtils.CoreFromBase64Url(CryptoUtils.CoreToBase64Url(b)));
        Assert.Equal(b, CryptoUtils.CoreFromHex(CryptoUtils.CoreToHexString(b)));
        Assert.Equal("ff", CryptoUtils.CoreToHexString([0xFF]));
        Assert.Throws<FormatException>(() => CryptoUtils.CoreFromBase64("@@@"));
        Assert.Throws<FormatException>(() => CryptoUtils.CoreFromHex("zz"));

        Assert.True(CryptoUtils.CoreConstantTimeEquals(b, (byte[])b.Clone()));
        Assert.False(CryptoUtils.CoreConstantTimeEquals(b, [0, 1]));
        var rnd = CryptoUtils.CoreGetRandomBytes(16);
        Assert.Equal(16, rnd.Length);

        var pw = CryptoUtils.CorePasswordHash("segreta");
        Assert.True(CryptoUtils.CorePasswordVerify("segreta", pw));
        Assert.False(CryptoUtils.CorePasswordVerify("sbagliata", pw));
    }

    [Fact]
    public void ChaCha20_And_Poly1305()
    {
        var key = new byte[32];
        for (var i = 0; i < 32; i++) key[i] = (byte)i;
        var nonce = new byte[12];
        nonce[7] = 0x4a;
        var data = Encoding.UTF8.GetBytes("hello");
        var enc = CryptoUtils.CoreChaCha20Encrypt(data, key, nonce);
        Assert.Equal(data, CryptoUtils.CoreChaCha20Decrypt(enc, key, nonce));

        var (ct, tag) = CryptoUtils.CoreChaCha20Poly1305Encrypt(data, key, nonce, Encoding.UTF8.GetBytes("aad"));
        Assert.Equal(data, CryptoUtils.CoreChaCha20Poly1305Decrypt(ct, tag, key, nonce, Encoding.UTF8.GetBytes("aad")));
        Assert.Null(CryptoUtils.CoreChaCha20Poly1305Decrypt(ct, tag, key, nonce, Encoding.UTF8.GetBytes("altro")));
    }
}
