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
        Assert.Equal(32, CryptoUtils.CoreHashData("sha256", hello).Length);
        Assert.Equal(16, CryptoUtils.CoreHashData("md5", hello).Length);
        Assert.Equal(16, CryptoUtils.CoreHmac("md5", kMd5, hi).Length);
        var badHash = Assert.Throws<ArgumentException>(() => CryptoUtils.CoreHashData("NOPE", hello));
        Assert.StartsWith("Unsupported hash algorithm: NOPE", badHash.Message);
        var badHmac = Assert.Throws<ArgumentException>(() => CryptoUtils.CoreHmac("NOPE", key, msg));
        Assert.StartsWith("Unsupported HMAC algorithm: NOPE", badHmac.Message);

        var supported = CryptoUtils.CoreSupportedHashAlgorithms();
        Assert.Equal(["MD5", "SHA1", "SHA224", "SHA256", "SHA384", "SHA512",
            "SHA3-256", "SHA3-512", "RIPEMD160", "KECCAK256", "BLAKE2B-256"], supported);
        foreach (var alg in supported)
            Assert.NotEmpty(CryptoUtils.CoreHashData(alg, hello));
    }

    [Fact]
    public void Hash_File_Sul_C()
    {
        var path = Path.Combine(Path.GetTempPath(), "gmb_crypto_file_" + Guid.NewGuid().ToString("N"));
        try
        {
            File.WriteAllText(path, "hello");
            Assert.Equal("5d41402abc4b2a76b9719d911017c592",
                Convert.ToHexString(CryptoUtils.CoreHashFile("MD5", path)).ToLowerInvariant());
            Assert.Equal("2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824",
                Convert.ToHexString(CryptoUtils.CoreHashFile("SHA256", path)).ToLowerInvariant());

            File.WriteAllText(path, "");
            Assert.Equal("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
                Convert.ToHexString(CryptoUtils.CoreHashFile("SHA256", path)).ToLowerInvariant());

            var badAlg = Assert.Throws<ArgumentException>(() => CryptoUtils.CoreHashFile("NOPE", path));
            Assert.StartsWith("Unsupported hash algorithm: NOPE", badAlg.Message);
            var missingPath = path + ".missing";
            var missing = Assert.Throws<FileNotFoundException>(() => CryptoUtils.CoreHashFile("SHA256", missingPath));
            Assert.StartsWith($"Could not find file '{missingPath}'.", missing.Message);
            Assert.Equal(missingPath, missing.FileName);
        }
        finally { try { File.Delete(path); } catch { } }
    }

    [Fact]
    public void Aes_Password_Encoding_Random()
    {
        var plain = Encoding.UTF8.GetBytes("contenuto segreto");
        var enc = CryptoUtils.CoreAesEncrypt(plain, "pass");
        Assert.Equal(plain, CryptoUtils.CoreAesDecrypt(enc, "pass"));
        Assert.Throws<AuthenticationTagMismatchException>(() => CryptoUtils.CoreAesDecrypt(enc, "altra"));
        Assert.Throws<ArgumentException>(() => CryptoUtils.CoreAesDecrypt(new byte[10], "pass"));

        var b = new byte[] { 0, 1, 2, 253, 254, 255 };
        Assert.Equal(b, CryptoUtils.CoreFromBase64(CryptoUtils.CoreToBase64(b)));
        Assert.Equal(b, CryptoUtils.CoreFromBase64Url(CryptoUtils.CoreToBase64Url(b)));
        Assert.Equal(Encoding.UTF8.GetBytes("hello"),
            CryptoUtils.CoreFromBase64Url(" aGVsbG8 "));
        Assert.Throws<FormatException>(() => CryptoUtils.CoreFromBase64Url("A"));
        Assert.Throws<FormatException>(() => CryptoUtils.CoreFromBase64Url("!!"));
        Assert.Equal(b, CryptoUtils.CoreFromHex(CryptoUtils.CoreToHexString(b)));
        Assert.Equal("ff", CryptoUtils.CoreToHexString([0xFF]));
        Assert.Throws<FormatException>(() => CryptoUtils.CoreFromBase64("@@@"));
        Assert.Empty(CryptoUtils.CoreFromBase64(""));
        Assert.Equal(Encoding.UTF8.GetBytes("hello"),
            CryptoUtils.CoreFromBase64(" aGVsbG8= "));
        Assert.Throws<FormatException>(() => CryptoUtils.CoreFromHex("zz"));

        Assert.True(CryptoUtils.CoreConstantTimeEquals(b, (byte[])b.Clone()));
        Assert.False(CryptoUtils.CoreConstantTimeEquals(b, [0, 1]));
        Assert.True(CryptoUtils.CoreConstantTimeEquals([], []));
        Assert.False(CryptoUtils.CoreConstantTimeEquals([1], [1, 2]));
        var rnd = CryptoUtils.CoreGetRandomBytes(16);
        Assert.Equal(16, rnd.Length);
        Assert.Throws<ArgumentOutOfRangeException>(() => CryptoUtils.CoreGetRandomBytes(-1));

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
        var badKey = Assert.Throws<ArgumentException>(() => CryptoUtils.CoreChaCha20Encrypt(data, new byte[31], nonce));
        Assert.StartsWith("ChaCha20 requires a 32-byte key.", badKey.Message);
        var badNonce = Assert.Throws<ArgumentException>(() => CryptoUtils.CoreChaCha20Encrypt(data, key, new byte[11]));
        Assert.StartsWith("ChaCha20 requires a 12-byte nonce.", badNonce.Message);
        var badPoly = Assert.Throws<ArgumentException>(() => CryptoUtils.CoreChaCha20Poly1305Encrypt(data, key, new byte[11]));
        Assert.StartsWith("ChaCha20-Poly1305 requires a 12-byte nonce.", badPoly.Message);

        var (ct, tag) = CryptoUtils.CoreChaCha20Poly1305Encrypt(data, key, nonce, Encoding.UTF8.GetBytes("aad"));
        Assert.Equal(data, CryptoUtils.CoreChaCha20Poly1305Decrypt(ct, tag, key, nonce, Encoding.UTF8.GetBytes("aad")));
        Assert.Null(CryptoUtils.CoreChaCha20Poly1305Decrypt(ct, tag, key, nonce, Encoding.UTF8.GetBytes("altro")));
        Assert.Null(CryptoUtils.CoreChaCha20Poly1305Decrypt(ct, new byte[15], key, nonce));
    }

    [Fact]
    public void Asimmetrico_RSA_ECDSA_Sul_C()
    {
        var msg = Encoding.UTF8.GetBytes("messaggio da firmare");
        var (ecPriv, ecPub) = CryptoUtils.GenerateKeyPair("ECDSA", null, "secp256k1");
        Assert.True(ecPriv.IsPrivate);
        Assert.False(ecPub.IsPrivate);
        var ecPrivPem = CryptoUtils.ExportKeyToPem(ecPriv, includePrivate: true);
        var ecPubPem = CryptoUtils.ExportKeyToPem(ecPriv, includePrivate: false);
        Assert.Contains("PRIVATE KEY", ecPrivPem);
        Assert.Contains("PUBLIC KEY", ecPubPem);
        Assert.Contains("PUBLIC KEY", CryptoUtils.ExportKeyToPem(ecPub));
        var ecPriv2 = CryptoUtils.ImportKeyFromPem(ecPrivPem).First(k => k.IsPrivate);
        var ecPub2 = CryptoUtils.ImportKeyFromPem(ecPubPem).First(k => !k.IsPrivate);
        Assert.Equal("SHA256withECDSA", CryptoUtils.GetSignatureAlgorithm(ecPriv2));
        var both = CryptoUtils.ImportKeyFromPem(ecPrivPem + "\n" + ecPubPem);
        Assert.Equal(2, both.Length);
        Assert.True(both[0].IsPrivate);
        Assert.False(both[1].IsPrivate);
        var badPem = Assert.Throws<ArgumentException>(() => CryptoUtils.ImportKeyFromPem(
            "-----BEGIN PRIVATE KEY-----\nnotbase64\n-----END PRIVATE KEY-----\n"));
        Assert.StartsWith("Invalid or unsupported PEM format.", badPem.Message);
        var noKeyPem = Assert.Throws<ArgumentException>(() => CryptoUtils.ImportKeyFromPem("non-pem"));
        Assert.StartsWith("No valid key found in PEM data.", noKeyPem.Message);
        var emptyPem = Assert.Throws<ArgumentException>(() => CryptoUtils.ImportKeyFromPem(""));
        Assert.StartsWith("No valid key found in PEM data.", emptyPem.Message);
        Assert.Throws<ArgumentException>(() => CryptoUtils.ImportKeyFromPem("   "));
        var badKeyAlg = Assert.Throws<ArgumentException>(() => CryptoUtils.GenerateKeyPair("DSA"));
        Assert.StartsWith("Unsupported key algorithm. Use 'RSA' or 'ECDSA'.", badKeyAlg.Message);
        var smallRsa = Assert.Throws<ArgumentException>(() => CryptoUtils.GenerateKeyPair("RSA", 1024));
        Assert.StartsWith("RSA key size must be at least 2048 bits.", smallRsa.Message);
        Assert.Throws<ArgumentException>(() => CryptoUtils.GenerateKeyPair("RSA", 0));
        var badCurve = Assert.Throws<ArgumentException>(() => CryptoUtils.GenerateKeyPair("ECDSA", null, "curva-non-esiste"));
        Assert.StartsWith("Curve ECDSA non supportata: curva-non-esiste", badCurve.Message);
        var (rsaDefaultPriv, rsaDefaultPub) = CryptoUtils.GenerateKeyPair("RSA");
        Assert.True(rsaDefaultPriv.IsPrivate);
        Assert.False(rsaDefaultPub.IsPrivate);
        var ecSig = CryptoUtils.SignData(msg, ecPriv2, "SHA256withECDSA");
        Assert.True(CryptoUtils.VerifySignature(msg, ecSig, ecPub2, "SHA256withECDSA"));
        Assert.False(CryptoUtils.VerifySignature(Encoding.UTF8.GetBytes("tampered"), ecSig, ecPub2, "SHA256withECDSA"));
        var signPub = Assert.Throws<ArgumentException>(() => CryptoUtils.SignData(msg, ecPub2, "SHA256withECDSA"));
        Assert.StartsWith("A private key is required for signing.", signPub.Message);
        var verifyPriv = Assert.Throws<ArgumentException>(() => CryptoUtils.VerifySignature(msg, ecSig, ecPriv2, "SHA256withECDSA"));
        Assert.StartsWith("A public key is required for verification.", verifyPriv.Message);

        var (rsaPriv, rsaPub) = CryptoUtils.GenerateKeyPair("RSA", 2048);
        Assert.Equal("SHA256withRSA", CryptoUtils.GetSignatureAlgorithm(rsaPub));
        var rsaSig = CryptoUtils.SignData(msg, rsaPriv, "SHA256withRSA");
        Assert.True(CryptoUtils.VerifySignature(msg, rsaSig, rsaPub, "SHA256withRSA"));
        var big = Encoding.UTF8.GetBytes(string.Concat(Enumerable.Repeat("blocco-rsa-oaep-0123456789 ", 20)));
        var enc = CryptoUtils.EncryptAsymmetric(big, rsaPub);
        Assert.Equal(big, CryptoUtils.DecryptAsymmetric(enc, rsaPriv));
        var encNonRsa = Assert.Throws<ArgumentException>(() => CryptoUtils.EncryptAsymmetric(msg, ecPub));
        Assert.StartsWith("Asymmetric encryption is only supported for RSA keys.", encNonRsa.Message);
        var encPriv = Assert.Throws<ArgumentException>(() => CryptoUtils.EncryptAsymmetric(msg, rsaPriv));
        Assert.StartsWith("A public key is required for encryption.", encPriv.Message);
        var decPub = Assert.Throws<ArgumentException>(() => CryptoUtils.DecryptAsymmetric(enc, rsaPub));
        Assert.StartsWith("A private key is required for decryption.", decPub.Message);
        var decNonRsa = Assert.Throws<ArgumentException>(() => CryptoUtils.DecryptAsymmetric(enc, ecPriv));
        Assert.StartsWith("Asymmetric decryption is only supported for RSA keys.", decNonRsa.Message);
        Assert.Throws<ArgumentException>(() => CryptoUtils.GenerateKeyPair("ECDSA", null, "curva_inesistente_xyz"));
        Assert.Throws<ArgumentException>(() => CryptoUtils.GenerateKeyPair("RSA", 1024));
    }

    [Fact]
    public void ModInverse_BigInteger_Sul_C()
    {
        Assert.Equal(new System.Numerics.BigInteger(5),
            Numerics.ComputeModMulInverse(new System.Numerics.BigInteger(3), new System.Numerics.BigInteger(7)));
        var p = System.Numerics.BigInteger.Parse("115792089237316195423570985008687907853269984665640564039457584007913129639747");
        var a = System.Numerics.BigInteger.Parse("12345678901234567890123456789012345678901234567890");
        var inv = Numerics.ComputeModMulInverse(a, p);
        Assert.Equal(System.Numerics.BigInteger.One, (a * inv) % p);
        Assert.Throws<ArithmeticException>(() =>
            Numerics.ComputeModMulInverse(new System.Numerics.BigInteger(6), new System.Numerics.BigInteger(9)));
    }
}
