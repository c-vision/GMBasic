// FILE: CommonLib.CryptoUtils.cs
// Primitive crittografiche: hashing, HMAC, AES-GCM/PBKDF2, random sicuro, Base64/Hex,
// ChaCha20/Poly1305 e password hash vivono nel runtime C condiviso (`gmb_runtime_core`,
// via CryptoNative.cs). Restano qui l'API pubblica, gli algoritmi non presenti nel C
// (SHA224/SHA384/SHA3 via BouncyCastle) e i tipi chiave BouncyCastle (AsymmetricKeyParameter).

using System.Security.Cryptography;
using System.Text;
using Org.BouncyCastle.Asn1.X9;
using Org.BouncyCastle.Crypto;
using Org.BouncyCastle.Crypto.Digests;
using Org.BouncyCastle.Crypto.Encodings;
using Org.BouncyCastle.Crypto.Engines;
using Org.BouncyCastle.Crypto.Generators;
using Org.BouncyCastle.Crypto.Parameters;
using Org.BouncyCastle.OpenSsl;
using Org.BouncyCastle.Security;

namespace CommonLib;

/// <summary>
/// Provides static cryptographic utility methods. Le primitive di hashing/AES/encoding/
/// ChaCha20 stanno nel runtime C condiviso; qui restano API e adattatori BouncyCastle.
/// </summary>
public static class CryptoUtils
{
    private static readonly ThreadLocal<Random> DefaultRandom = new(() => new Random());

    private const int AesKeySizeBits = 256;
    private const int AesNonceSizeBytes = 12;
    private const int AesTagSizeBytes = 16;
    private const int Pbkdf2Iterations = 100000;
    private const int SaltSizeBytes = 16;

    public static int CoreRandomInt(int min, int max, int? seed = null)
    {
        var rnd = seed.HasValue ? new Random(seed.Value) : DefaultRandom.Value ?? new Random();
        return rnd.Next(min, max);
    }

    public static double CoreRandomDouble(double min, double max, int? seed = null)
    {
        var rnd = seed.HasValue ? new Random(seed.Value) : DefaultRandom.Value ?? new Random();
        return rnd.NextDouble() * (max - min) + min;
    }

    public static byte[] CoreRandomCryptoBytes(int count) => CoreGetRandomBytes(count);

    public static double CoreRandomNormal(double mean = 0.0, double stddev = 1.0, int? seed = null)
    {
        var rnd = seed.HasValue ? new Random(seed.Value) : DefaultRandom.Value ?? new Random();
        var u1 = 1.0 - rnd.NextDouble();
        var u2 = 1.0 - rnd.NextDouble();
        var randStdNormal = Math.Sqrt(-2.0 * Math.Log(u1)) * Math.Sin(2.0 * Math.PI * u2);
        return mean + stddev * randStdNormal;
    }

    public static byte[] CoreHashData(string algorithmName, byte[] data)
    {
        switch (algorithmName.ToUpperInvariant())
        {
            case "MD5": return Digest(data, 16, CryptoNative.Md5);
            case "SHA1": return Digest(data, 20, CryptoNative.Sha1);
            case "SHA256": return Digest(data, 32, CryptoNative.Sha256);
            case "SHA512": return Digest(data, 64, CryptoNative.Sha512);
            case "RIPEMD160": return Digest(data, 20, CryptoNative.Ripemd160);
            case "KECCAK256": return Digest(data, 32, CryptoNative.Keccak256);
            case "BLAKE2B-256": return Digest(data, 32, CryptoNative.Blake2b256);
            case "SHA224": return ComputeBouncyCastleHash(new Sha224Digest(), data);
            case "SHA384": return ComputeBouncyCastleHash(new Sha384Digest(), data);
            case "SHA3-256": return ComputeBouncyCastleHash(new Sha3Digest(256), data);
            case "SHA3-512": return ComputeBouncyCastleHash(new Sha3Digest(512), data);
            default:
                throw new ArgumentException($"Unsupported hash algorithm: {algorithmName}", nameof(algorithmName));
        }
    }

    private delegate void HashKernel(byte[] data, nuint len, byte[] output);

    private static byte[] Digest(byte[] data, int size, HashKernel kernel)
    {
        var output = new byte[size];
        kernel(data, (nuint)data.Length, output);
        return output;
    }

    public static byte[] CoreHashFile(string algorithmName, string filePath)
    {
        switch (algorithmName.ToUpperInvariant())
        {
            case "SHA224": using (var s = File.OpenRead(filePath)) return ComputeBouncyCastleHash(new Sha224Digest(), s);
            case "SHA384": using (var s = File.OpenRead(filePath)) return ComputeBouncyCastleHash(new Sha384Digest(), s);
            case "SHA3-256": using (var s = File.OpenRead(filePath)) return ComputeBouncyCastleHash(new Sha3Digest(256), s);
            case "SHA3-512": using (var s = File.OpenRead(filePath)) return ComputeBouncyCastleHash(new Sha3Digest(512), s);
            default:
                try { return CoreHashData(algorithmName, File.ReadAllBytes(filePath)); }
                catch (ArgumentException) { throw new ArgumentException($"Unsupported hash algorithm: {algorithmName}", nameof(algorithmName)); }
        }
    }

    public static string[] CoreSupportedHashAlgorithms() =>
    [
        "MD5", "SHA1", "SHA224", "SHA256", "SHA384", "SHA512",
        "SHA3-256", "SHA3-512", "RIPEMD160", "KECCAK256", "BLAKE2B-256"
    ];

    public static byte[] CoreHmac(string algorithmName, byte[] key, byte[] data)
    {
        switch (algorithmName.ToUpperInvariant())
        {
            case "SHA256":
            {
                var o = new byte[32];
                CryptoNative.HmacSha256(key, (nuint)key.Length, data, (nuint)data.Length, o);
                return o;
            }
            case "SHA384":
            {
                var o = new byte[48];
                CryptoNative.HmacSha384(key, (nuint)key.Length, data, (nuint)data.Length, o);
                return o;
            }
            case "SHA512":
            {
                var o = new byte[64];
                CryptoNative.HmacSha512(key, (nuint)key.Length, data, (nuint)data.Length, o);
                return o;
            }
            case "SHA1":
                using (var hmac = new HMACSHA1(key)) return hmac.ComputeHash(data);
            case "MD5":
                using (var hmac = new HMACMD5(key)) return hmac.ComputeHash(data);
            default:
                throw new ArgumentException($"Unsupported HMAC algorithm: {algorithmName}", nameof(algorithmName));
        }
    }

    public static byte[] CoreAesEncrypt(byte[] data, string password)
    {
        var p = CryptoNative.AesEncryptPassword(data, (nuint)data.Length, password, out var n);
        if (p == IntPtr.Zero) throw new CryptographicException("AES-GCM encryption failed.");
        return CryptoNative.TakeBytes(p, n);
    }

    public static byte[] CoreAesDecrypt(byte[] encryptedData, string password)
    {
        if (encryptedData.Length < SaltSizeBytes + AesNonceSizeBytes + AesTagSizeBytes)
            throw new ArgumentException("Invalid encrypted data format or length.", nameof(encryptedData));
        var p = CryptoNative.AesDecryptPassword(encryptedData, (nuint)encryptedData.Length, password, out var n);
        if (p == IntPtr.Zero) throw new AuthenticationTagMismatchException();
        return CryptoNative.TakeBytes(p, n);
    }

    public static byte[] CoreDeriveKeyFromPassword(string password, byte[] salt, int iterations, int keySizeBytes)
    {
        var pw = Encoding.UTF8.GetBytes(password);
        var key = new byte[keySizeBytes];
        if (keySizeBytes > 0)
            CryptoNative.Pbkdf2Sha256(pw, (nuint)pw.Length, salt, (nuint)salt.Length,
                unchecked((uint)iterations), key, (nuint)keySizeBytes);
        return key;
    }

    public static byte[] CoreGetRandomBytes(int count)
    {
        if (count < 0) throw new ArgumentOutOfRangeException(nameof(count));
        var buf = new byte[count];
        if (count > 0) CryptoNative.Random(buf, count);
        return buf;
    }

    public static string CoreToBase64(byte[] data)
        => CryptoNative.TakeString(CryptoNative.Base64Encode(data, (nuint)data.Length));

    public static byte[] CoreFromBase64(string base64String)
    {
        if (!ConvertBool(CryptoNative.Base64Valid(base64String)))
            throw new FormatException("The input is not a valid Base-64 string.");
        return CryptoNative.TakeBytes(CryptoNative.Base64Decode(base64String, out var len), len);
    }

    public static string CoreToBase64Url(byte[] data)
        => CryptoNative.TakeString(CryptoNative.Base64UrlEncode(data, (nuint)data.Length));

    public static byte[] CoreFromBase64Url(string base64UrlString)
    {
        var s = base64UrlString.Trim();
        if (s.Length % 4 == 1) throw new FormatException("Invalid Base64URL string.");
        var p = CryptoNative.Base64UrlDecode(s, out var len);
        if (p == IntPtr.Zero) throw new FormatException("Invalid Base64URL string.");
        return CryptoNative.TakeBytes(p, len);
    }

    public static string CoreToHexString(byte[] bytes)
        => CryptoNative.TakeString(CryptoNative.HexEncode(bytes, (nuint)bytes.Length));

    public static byte[] CoreFromHex(string hexString)
    {
        var p = CryptoNative.HexDecode(hexString, out var len);
        if (p == IntPtr.Zero && hexString.Length != 0)
            throw new FormatException("The input is not a valid Hex string.");
        return CryptoNative.TakeBytes(p, len);
    }

    public static bool CoreConstantTimeEquals(byte[] a, byte[] b)
    {
        if (a.Length != b.Length) return false;
        if (a.Length == 0) return true;
        return CryptoNative.ConstantTimeEqual(a, b, (nuint)a.Length) != 0;
    }

    private static bool ConvertBool(int v) => v != 0;

    internal static byte[] ComputeBouncyCastleHash(IDigest digest, byte[] data)
    {
        var output = new byte[digest.GetDigestSize()];
        digest.BlockUpdate(data, 0, data.Length);
        digest.DoFinal(output, 0);
        return output;
    }

    internal static byte[] ComputeBouncyCastleHash(IDigest digest, Stream stream)
    {
        var buffer = new byte[4096];
        int bytesRead;
        while ((bytesRead = stream.Read(buffer, 0, buffer.Length)) > 0)
            digest.BlockUpdate(buffer, 0, bytesRead);
        var output = new byte[digest.GetDigestSize()];
        digest.DoFinal(output, 0);
        return output;
    }

    public static (AsymmetricKeyParameter privateKey, AsymmetricKeyParameter publicKey) GenerateKeyPair(
        string algorithm, int? keySize = null, string? curveName = null)
    {
        AsymmetricCipherKeyPair keyPair;
        if (algorithm.Equals("RSA", StringComparison.OrdinalIgnoreCase))
        {
            var generator = new RsaKeyPairGenerator();
            var rsaKeySize = keySize ?? 2048;
            if (rsaKeySize < 2048) throw new ArgumentException("RSA key size must be at least 2048 bits.");
            generator.Init(new KeyGenerationParameters(new SecureRandom(), rsaKeySize));
            keyPair = generator.GenerateKeyPair();
        }
        else if (algorithm.Equals("ECDSA", StringComparison.OrdinalIgnoreCase))
        {
            var curve = ECNamedCurveTable.GetByName(curveName ?? "secp256k1");
            if (curve == null) throw new ArgumentException($"Curve ECDSA non supportata: {curveName}");
            var domainParams = new ECDomainParameters(curve.Curve, curve.G, curve.N, curve.H);
            var generator = new ECKeyPairGenerator("ECDSA");
            generator.Init(new ECKeyGenerationParameters(domainParams, new SecureRandom()));
            keyPair = generator.GenerateKeyPair();
        }
        else throw new ArgumentException("Unsupported key algorithm. Use 'RSA' or 'ECDSA'.");
        return (keyPair.Private, keyPair.Public);
    }

    public static string ExportKeyToPem(AsymmetricKeyParameter key, bool includePrivate = false)
    {
        using var stringWriter = new StringWriter();
        var pemWriter = new PemWriter(stringWriter);
        pemWriter.WriteObject(key);
        return stringWriter.ToString();
    }

    public static AsymmetricKeyParameter[] ImportKeyFromPem(string pemData)
    {
        using var stringReader = new StringReader(pemData);
        var pemReader = new PemReader(stringReader);
        var result = new List<AsymmetricKeyParameter>();
        while (true)
        {
            var keyObject = pemReader.ReadObject();
            if (keyObject == null) break;
            if (keyObject is AsymmetricCipherKeyPair pair) { result.Add(pair.Private); result.Add(pair.Public); }
            else if (keyObject is AsymmetricKeyParameter key) result.Add(key);
            else throw new ArgumentException("Invalid or unsupported PEM format.");
        }
        if (result.Count == 0) throw new ArgumentException("No valid key found in PEM data.");
        return result.ToArray();
    }

    public static string GetSignatureAlgorithm(AsymmetricKeyParameter key) => key switch
    {
        ECKeyParameters => "SHA256withECDSA",
        RsaKeyParameters => "SHA256withRSA",
        _ => "SHA256withRSA"
    };

    public static byte[] SignData(byte[] data, AsymmetricKeyParameter privateKey, string algorithm)
    {
        if (!privateKey.IsPrivate)
            throw new ArgumentException("A private key is required for signing.", nameof(privateKey));
        var signer = SignerUtilities.GetSigner(algorithm);
        signer.Init(true, privateKey);
        signer.BlockUpdate(data, 0, data.Length);
        return signer.GenerateSignature();
    }

    public static bool VerifySignature(byte[] data, byte[] signature, AsymmetricKeyParameter publicKey, string algorithm)
    {
        if (publicKey.IsPrivate)
            throw new ArgumentException("A public key is required for verification.", nameof(publicKey));
        var signer = SignerUtilities.GetSigner(algorithm);
        signer.Init(false, publicKey);
        signer.BlockUpdate(data, 0, data.Length);
        return signer.VerifySignature(signature);
    }

    public static byte[] EncryptAsymmetric(byte[] data, AsymmetricKeyParameter publicKey)
    {
        if (publicKey.IsPrivate)
            throw new ArgumentException("A public key is required for encryption.", nameof(publicKey));
        if (publicKey is not RsaKeyParameters rsaKey)
            throw new ArgumentException("Asymmetric encryption is only supported for RSA keys.", nameof(publicKey));
        var cipher = new OaepEncoding(new RsaEngine(), new Sha256Digest());
        cipher.Init(true, publicKey);
        var blockSize = (rsaKey.Modulus.BitLength + 7) / 8 - 2 * new Sha256Digest().GetDigestSize() - 2;
        using var ms = new MemoryStream();
        for (var offset = 0; offset < data.Length; offset += blockSize)
        {
            var chunkSize = Math.Min(blockSize, data.Length - offset);
            var chunk = cipher.ProcessBlock(data, offset, chunkSize);
            ms.Write(chunk, 0, chunk.Length);
        }
        return ms.ToArray();
    }

    public static byte[] DecryptAsymmetric(byte[] encryptedData, AsymmetricKeyParameter privateKey)
    {
        if (!privateKey.IsPrivate)
            throw new ArgumentException("A private key is required for decryption.", nameof(privateKey));
        if (privateKey is not RsaKeyParameters rsaKey)
            throw new ArgumentException("Asymmetric decryption is only supported for RSA keys.", nameof(privateKey));
        var cipher = new OaepEncoding(new RsaEngine(), new Sha256Digest());
        cipher.Init(false, privateKey);
        var blockSize = (rsaKey.Modulus.BitLength + 7) / 8;
        using var ms = new MemoryStream();
        for (var offset = 0; offset < encryptedData.Length; offset += blockSize)
        {
            var chunkSize = Math.Min(blockSize, encryptedData.Length - offset);
            var chunk = cipher.ProcessBlock(encryptedData, offset, chunkSize);
            ms.Write(chunk, 0, chunk.Length);
        }
        return ms.ToArray();
    }

    public static string CorePasswordHash(string password)
    {
        var p = CryptoNative.PasswordHash(password);
        if (p == IntPtr.Zero) throw new CryptographicException("Password hash failed.");
        return CryptoNative.TakeString(p);
    }

    public static bool CorePasswordVerify(string password, string hashWithSalt)
        => CryptoNative.PasswordVerify(password, hashWithSalt) == 1;

    public static byte[] CoreChaCha20Encrypt(byte[] data, byte[] key, byte[] nonce)
        => ChaCha20Xor(data, key, nonce);

    public static byte[] CoreChaCha20Decrypt(byte[] data, byte[] key, byte[] nonce)
        => ChaCha20Xor(data, key, nonce);

    private static byte[] ChaCha20Xor(byte[] data, byte[] key, byte[] nonce)
    {
        if (key.Length != 32) throw new ArgumentException("ChaCha20 requires a 32-byte key.", nameof(key));
        if (nonce.Length != 12) throw new ArgumentException("ChaCha20 requires a 12-byte nonce.", nameof(nonce));
        var output = new byte[data.Length];
        CryptoNative.ChaCha20Xor(key, nonce, data, (nuint)data.Length, output);
        return output;
    }

    public static (byte[] ciphertext, byte[] tag) CoreChaCha20Poly1305Encrypt(
        byte[] plaintext, byte[] key, byte[] nonce, byte[]? aad = null)
    {
        if (key.Length != 32) throw new ArgumentException("ChaCha20-Poly1305 requires a 32-byte key.", nameof(key));
        if (nonce.Length != 12) throw new ArgumentException("ChaCha20-Poly1305 requires a 12-byte nonce.", nameof(nonce));
        var ct = new byte[plaintext.Length];
        var tag = new byte[16];
        var a = aad ?? Array.Empty<byte>();
        var rc = CryptoNative.ChaCha20Poly1305Encrypt(key, nonce, a, (nuint)a.Length,
            plaintext, (nuint)plaintext.Length, ct, tag);
        if (rc != 0) throw new CryptographicException("ChaCha20-Poly1305 encryption failed.");
        return (ct, tag);
    }

    public static byte[]? CoreChaCha20Poly1305Decrypt(
        byte[] ciphertext, byte[] tag, byte[] key, byte[] nonce, byte[]? aad = null)
    {
        if (key.Length != 32 || nonce.Length != 12 || tag.Length != 16) return null;
        var pt = new byte[ciphertext.Length];
        var a = aad ?? Array.Empty<byte>();
        var rc = CryptoNative.ChaCha20Poly1305Decrypt(key, nonce, a, (nuint)a.Length,
            ciphertext, (nuint)ciphertext.Length, tag, pt);
        return rc == 0 ? pt : null;
    }
}
