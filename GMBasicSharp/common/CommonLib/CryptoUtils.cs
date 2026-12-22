// FILE: CommonLib.CryptoUtils.cs
// Primitive crittografiche: hashing, HMAC, AES-GCM/PBKDF2, random sicuro, Base64/Hex,
// ChaCha20/Poly1305, password hash e crittografia asimmetrica (OpenSSL EVP) vivono nel
// runtime C condiviso (`gmb_runtime_core`, via CryptoNative.cs). Qui restano l'API pubblica
// e l'adattamento dei tipi `CryptoKey` al materiale PEM.

using System.Security.Cryptography;
using System.Text;

namespace CommonLib;

/// <summary>
/// Provides static cryptographic utility methods. Tutte le primitive (hashing, HMAC, AES,
/// encoding, ChaCha20, random sicuro, asimmetrico OpenSSL) stanno nel runtime C condiviso;
/// qui restano API e adattatori dei tipi managed.
/// </summary>
public static class CryptoUtils
{
    /// <summary>Byte casuali crittograficamente sicuri (RNG del runtime C).</summary>
    public static byte[] CoreRandomCryptoBytes(int count) => CoreGetRandomBytes(count);

    public static byte[] CoreHashData(string algorithmName, byte[] data)
    {
        var input = data ?? [];
        var outBuf = new byte[64];
        var n = CryptoNative.HashNamed(algorithmName, input, (nuint)input.Length,
            outBuf, (nuint)outBuf.Length);
        if (n <= 0)
            throw new ArgumentException($"Unsupported hash algorithm: {algorithmName}", nameof(algorithmName));
        if (n == outBuf.Length) return outBuf;
        var result = new byte[n];
        Array.Copy(outBuf, result, n);
        return result;
    }

    public static byte[] CoreHashFile(string algorithmName, string filePath)
    {
        var outBuf = new byte[64];
        var rc = CryptoNative.HashFileNamed(algorithmName, filePath, outBuf,
            (nuint)outBuf.Length, out var n);
        if (rc == 1)
            throw new ArgumentException($"Unsupported hash algorithm: {algorithmName}", nameof(algorithmName));
        if (rc == 2)
            throw new FileNotFoundException($"Could not find file '{filePath}'.", filePath);
        if (rc != 0 || n <= 0 || n > outBuf.Length)
            throw new IOException($"Could not read file '{filePath}'.");
        if (n == outBuf.Length) return outBuf;
        var result = new byte[n];
        Array.Copy(outBuf, result, n);
        return result;
    }

    public static string[] CoreSupportedHashAlgorithms() =>
    [
        "MD5", "SHA1", "SHA224", "SHA256", "SHA384", "SHA512",
        "SHA3-256", "SHA3-512", "RIPEMD160", "KECCAK256", "BLAKE2B-256"
    ];

    public static byte[] CoreHmac(string algorithmName, byte[] key, byte[] data)
    {
        var k = key ?? [];
        var d = data ?? [];
        var outBuf = new byte[64];
        var n = CryptoNative.HmacNamed(algorithmName, k, (nuint)k.Length, d, (nuint)d.Length,
            outBuf, (nuint)outBuf.Length);
        if (n <= 0)
            throw new ArgumentException($"Unsupported HMAC algorithm: {algorithmName}", nameof(algorithmName));
        if (n == outBuf.Length) return outBuf;
        var result = new byte[n];
        Array.Copy(outBuf, result, n);
        return result;
    }

    public static byte[] CoreAesEncrypt(byte[] data, string password)
    {
        var p = CryptoNative.AesEncryptPassword(data, (nuint)data.Length, password, out var n);
        if (p == IntPtr.Zero) throw new CryptographicException("AES-GCM encryption failed.");
        return CryptoNative.TakeBytes(p, n);
    }

    public static byte[] CoreAesDecrypt(byte[] encryptedData, string password)
    {
        var rc = CryptoNative.AesDecryptChecked(encryptedData, (nuint)encryptedData.Length,
            password, out var p, out var n);
        if (rc == 1)
            throw new ArgumentException("Invalid encrypted data format or length.", nameof(encryptedData));
        if (rc != 0 || p == IntPtr.Zero) throw new AuthenticationTagMismatchException();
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
        if (CryptoNative.RandomStatus(count) != 0)
            throw new ArgumentOutOfRangeException(nameof(count));
        var buf = new byte[count];
        if (count > 0) CryptoNative.Random(buf, count);
        return buf;
    }

    public static string CoreToBase64(byte[] data)
        => CryptoNative.TakeString(CryptoNative.Base64Encode(data, (nuint)data.Length));

    public static byte[] CoreFromBase64(string base64String)
    {
        if (CryptoNative.Base64DecodeChecked(base64String, out var p, out var len) == 0 || p == IntPtr.Zero)
            throw new FormatException("The input is not a valid Base-64 string.");
        return CryptoNative.TakeBytes(p, len);
    }

    public static string CoreToBase64Url(byte[] data)
        => CryptoNative.TakeString(CryptoNative.Base64UrlEncode(data, (nuint)data.Length));

    public static byte[] CoreFromBase64Url(string base64UrlString)
    {
        var p = CryptoNative.Base64UrlDecode(base64UrlString, out var len);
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
        => CryptoNative.ConstantTimeEqualLen(a, (nuint)a.Length, b, (nuint)b.Length) != 0;

    public static (CryptoKey privateKey, CryptoKey publicKey) GenerateKeyPair(
        string algorithm, int? keySize = null, string? curveName = null)
    {
        var rc = CryptoNative.KeygenNamed(algorithm, keySize ?? 2048, curveName,
            out var kind, out var privPtr, out var pubPtr);
        if (rc == 1) throw new ArgumentException("Unsupported key algorithm. Use 'RSA' or 'ECDSA'.");
        if (rc == 2) throw new ArgumentException("RSA key size must be at least 2048 bits.");
        if (rc == 3) throw new ArgumentException($"Curve ECDSA non supportata: {curveName}");
        if (rc == 4) throw new CryptographicException("Generazione coppia chiavi RSA fallita.");
        if (rc == 5) throw new CryptographicException("Generazione coppia chiavi ECDSA fallita.");
        if (rc != 0) throw new CryptographicException("Generazione coppia chiavi fallita.");
        var privPem = TakeString(privPtr);
        var pubPem = TakeString(pubPtr);
        return (new CryptoKey(privPem, true, kind), new CryptoKey(pubPem, false, kind));
    }

    private static string TakeString(IntPtr p) => CryptoNative.TakeString(p);

    public static string ExportKeyToPem(CryptoKey key, bool includePrivate = false)
    {
        ArgumentNullException.ThrowIfNull(key);
        if (CryptoNative.ExportPemChecked(key.Pem, key.IsPrivate, includePrivate, out var ptr) == 0
            || ptr == IntPtr.Zero)
            throw new CryptographicException("Export PEM della chiave pubblica fallito.");
        return TakeString(ptr);
    }

    public static CryptoKey[] ImportKeyFromPem(string pemData)
    {
        var rc = CryptoNative.ImportPemList(pemData ?? "", out var list);
        if (rc < 0) throw new ArgumentException("Invalid or unsupported PEM format.");
        if (list.Pems.Length == 0) throw new ArgumentException("No valid key found in PEM data.");
        var result = new CryptoKey[list.Pems.Length];
        for (var i = 0; i < result.Length; i++)
            result[i] = new CryptoKey(list.Pems[i], list.Privs[i] != 0, list.Kinds[i]);
        return result;
    }

    public static string GetSignatureAlgorithm(CryptoKey key)
    {
        ArgumentNullException.ThrowIfNull(key);
        var buf = new byte[32];
        if (CryptoNative.SigAlgForKind(key.Kind, buf, (nuint)buf.Length) == 0)
            return "SHA256withRSA";
        var n = Array.IndexOf(buf, (byte)0);
        if (n < 0) n = buf.Length;
        return Encoding.UTF8.GetString(buf, 0, n);
    }

    public static byte[] SignData(byte[] data, CryptoKey privateKey, string algorithm)
    {
        ArgumentNullException.ThrowIfNull(privateKey);
        var rc = CryptoNative.SignPemChecked(privateKey.Pem, privateKey.IsPrivate, algorithm,
            data, (nuint)data.Length, out var sigPtr, out var sigLen);
        if (rc == 1)
            throw new ArgumentException("A private key is required for signing.", nameof(privateKey));
        if (rc != 0 || sigPtr == IntPtr.Zero)
            throw new CryptographicException("Signing failed.");
        return CryptoNative.TakeBytes(sigPtr, sigLen);
    }

    public static bool VerifySignature(byte[] data, byte[] signature, CryptoKey publicKey, string algorithm)
    {
        ArgumentNullException.ThrowIfNull(publicKey);
        var rc = CryptoNative.VerifyPemChecked(publicKey.Pem, publicKey.IsPrivate, algorithm,
            data, (nuint)data.Length, signature, (nuint)signature.Length);
        if (rc == 2)
            throw new ArgumentException("A public key is required for verification.", nameof(publicKey));
        return rc == 1;
    }

    public static byte[] EncryptAsymmetric(byte[] data, CryptoKey publicKey)
    {
        ArgumentNullException.ThrowIfNull(publicKey);
        var rc = CryptoNative.RsaOaepEncryptChecked(publicKey.Pem, publicKey.IsPrivate, publicKey.Kind,
            data, (nuint)data.Length, out var ptr, out var len);
        if (rc == 1)
            throw new ArgumentException("A public key is required for encryption.", nameof(publicKey));
        if (rc == 2)
            throw new ArgumentException("Asymmetric encryption is only supported for RSA keys.", nameof(publicKey));
        if (rc != 0 || ptr == IntPtr.Zero)
            throw new CryptographicException("Asymmetric encryption failed.");
        return CryptoNative.TakeBytes(ptr, len);
    }

    public static byte[] DecryptAsymmetric(byte[] encryptedData, CryptoKey privateKey)
    {
        ArgumentNullException.ThrowIfNull(privateKey);
        var rc = CryptoNative.RsaOaepDecryptChecked(privateKey.Pem, privateKey.IsPrivate, privateKey.Kind,
            encryptedData, (nuint)encryptedData.Length, out var ptr, out var len);
        if (rc == 1)
            throw new ArgumentException("A private key is required for decryption.", nameof(privateKey));
        if (rc == 2)
            throw new ArgumentException("Asymmetric decryption is only supported for RSA keys.", nameof(privateKey));
        if (rc != 0 || ptr == IntPtr.Zero)
            throw new CryptographicException("Asymmetric decryption failed.");
        return CryptoNative.TakeBytes(ptr, len);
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
        var output = new byte[data.Length];
        var rc = CryptoNative.ChaCha20Checked(key, (nuint)key.Length, nonce, (nuint)nonce.Length,
            data, (nuint)data.Length, output);
        if (rc == 1) throw new ArgumentException("ChaCha20 requires a 32-byte key.", nameof(key));
        if (rc == 2) throw new ArgumentException("ChaCha20 requires a 12-byte nonce.", nameof(nonce));
        if (rc != 0) throw new CryptographicException("ChaCha20 failed.");
        return output;
    }

    public static (byte[] ciphertext, byte[] tag) CoreChaCha20Poly1305Encrypt(
        byte[] plaintext, byte[] key, byte[] nonce, byte[]? aad = null)
    {
        var ct = new byte[plaintext.Length];
        var tag = new byte[16];
        var a = aad ?? Array.Empty<byte>();
        var rc = CryptoNative.ChaCha20Poly1305EncryptChecked(key, (nuint)key.Length,
            nonce, (nuint)nonce.Length, a, (nuint)a.Length,
            plaintext, (nuint)plaintext.Length, ct, tag);
        if (rc == 1) throw new ArgumentException("ChaCha20-Poly1305 requires a 32-byte key.", nameof(key));
        if (rc == 2) throw new ArgumentException("ChaCha20-Poly1305 requires a 12-byte nonce.", nameof(nonce));
        if (rc != 0) throw new CryptographicException("ChaCha20-Poly1305 encryption failed.");
        return (ct, tag);
    }

    public static byte[]? CoreChaCha20Poly1305Decrypt(
        byte[] ciphertext, byte[] tag, byte[] key, byte[] nonce, byte[]? aad = null)
    {
        var pt = new byte[ciphertext.Length];
        var a = aad ?? Array.Empty<byte>();
        var rc = CryptoNative.ChaCha20Poly1305DecryptChecked(key, (nuint)key.Length,
            nonce, (nuint)nonce.Length, a, (nuint)a.Length,
            ciphertext, (nuint)ciphertext.Length, tag, (nuint)tag.Length, pt);
        return rc == 0 ? pt : null;
    }
}
