// FILE: CommonLib.CryptoNative.cs
// Bridge P/Invoke ai kernel crittografici del runtime C condiviso (`gmb_crypto.c`,
// `gmb_aes.c`, `gmb_encoding.c`, `gmb_crypto_abi.c`, esportati da `gmb_runtime_core`).

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class CryptoNative
{
    private const string Lib = "gmb_runtime_core";

    static CryptoNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(CryptoNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_crypto_abi_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Free(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_crypto_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind, [MarshalAs(UnmanagedType.LPUTF8Str)] string? arg);

    internal static string ErrorText(int kind, string? arg = null)
    {
        var p = p_error_text(kind, arg);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
    }

    [DllImport(Lib, EntryPoint = "gmb_crypto_abi_random", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Random([Out] byte[] buf, int count);

    [DllImport(Lib, EntryPoint = "gmb_crypto_abi_random_status", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int RandomStatus(int count);

    [DllImport(Lib, EntryPoint = "gmb_crypto_abi_ct_eq", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ConstantTimeEqual(byte[] a, byte[] b, nuint n);

    [DllImport(Lib, EntryPoint = "gmb_crypto_abi_ct_eq_len", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ConstantTimeEqualLen(byte[]? a, nuint alen, byte[]? b, nuint blen);

    [DllImport(Lib, EntryPoint = "gmb_crypto_base64_decode_checked", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_base64_decode_checked([MarshalAs(UnmanagedType.LPUTF8Str)] string? input,
        out IntPtr outPtr, out nuint outLen);

    internal static int Base64DecodeChecked(string? input, out IntPtr outPtr, out nuint outLen)
        => p_base64_decode_checked(input, out outPtr, out outLen);

    [DllImport(Lib, EntryPoint = "gmb_crypto_hash_named", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_hash_named([MarshalAs(UnmanagedType.LPUTF8Str)] string? algorithm,
        byte[] data, nuint len, [Out] byte[] output, nuint outCap);

    [DllImport(Lib, EntryPoint = "gmb_crypto_supported_hashes", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_supported_hashes([Out] byte[] outBuf, nuint cap);

    internal static string[] SupportedHashes()
    {
        var buf = new byte[256];
        if (p_supported_hashes(buf, (nuint)buf.Length) != 0) return Array.Empty<string>();
        var n = Array.IndexOf(buf, (byte)0);
        if (n < 0) n = buf.Length;
        return System.Text.Encoding.ASCII.GetString(buf, 0, n)
            .Split(',', StringSplitOptions.RemoveEmptyEntries);
    }

    [DllImport(Lib, EntryPoint = "gmb_crypto_hmac_named", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_hmac_named([MarshalAs(UnmanagedType.LPUTF8Str)] string? algorithm,
        byte[] key, nuint keyLen, byte[] msg, nuint msgLen, [Out] byte[] output, nuint outCap);

    internal static int HashNamed(string? algorithm, byte[] data, nuint len, byte[] output, nuint outCap)
        => p_hash_named(algorithm, data, len, output, outCap);

    [DllImport(Lib, EntryPoint = "gmb_crypto_hash_file_named", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_hash_file_named([MarshalAs(UnmanagedType.LPUTF8Str)] string? algorithm,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        byte[] output, nuint outCap, out int outLen);

    internal static int HashFileNamed(string? algorithm, string? path, byte[] output, nuint outCap, out int outLen)
        => p_hash_file_named(algorithm, path, output, outCap, out outLen);

    internal static int HmacNamed(string? algorithm, byte[] key, nuint keyLen, byte[] msg, nuint msgLen,
        byte[] output, nuint outCap)
        => p_hmac_named(algorithm, key, keyLen, msg, msgLen, output, outCap);

    [DllImport(Lib, EntryPoint = "gmb_md5", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Md5(byte[] data, nuint len, byte[] out16);

    [DllImport(Lib, EntryPoint = "gmb_sha1", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Sha1(byte[] data, nuint len, byte[] out20);

    [DllImport(Lib, EntryPoint = "gmb_sha256", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Sha256(byte[] data, nuint len, byte[] out32);

    [DllImport(Lib, EntryPoint = "gmb_sha512", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Sha512(byte[] data, nuint len, byte[] out64);

    [DllImport(Lib, EntryPoint = "gmb_sha224", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Sha224(byte[] data, nuint len, byte[] out28);

    [DllImport(Lib, EntryPoint = "gmb_sha384", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Sha384(byte[] data, nuint len, byte[] out48);

    [DllImport(Lib, EntryPoint = "gmb_sha3_256", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Sha3_256(byte[] data, nuint len, byte[] out32);

    [DllImport(Lib, EntryPoint = "gmb_sha3_512", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Sha3_512(byte[] data, nuint len, byte[] out64);

    [DllImport(Lib, EntryPoint = "gmb_ripemd160", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Ripemd160(byte[] data, nuint len, byte[] out20);

    [DllImport(Lib, EntryPoint = "gmb_keccak256", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Keccak256(byte[] data, nuint len, byte[] out32);

    [DllImport(Lib, EntryPoint = "gmb_blake2b256", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Blake2b256(byte[] data, nuint len, byte[] out32);

    [DllImport(Lib, EntryPoint = "gmb_hmac_sha256", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void HmacSha256(byte[] key, nuint keyLen, byte[] msg, nuint msgLen, byte[] out32);

    [DllImport(Lib, EntryPoint = "gmb_hmac_sha384", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void HmacSha384(byte[] key, nuint keyLen, byte[] msg, nuint msgLen, byte[] out48);

    [DllImport(Lib, EntryPoint = "gmb_hmac_sha512", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void HmacSha512(byte[] key, nuint keyLen, byte[] msg, nuint msgLen, byte[] out64);

    [DllImport(Lib, EntryPoint = "gmb_hmac_md5", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void HmacMd5(byte[] key, nuint keyLen, byte[] msg, nuint msgLen, byte[] out16);

    [DllImport(Lib, EntryPoint = "gmb_hmac_sha1", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void HmacSha1(byte[] key, nuint keyLen, byte[] msg, nuint msgLen, byte[] out20);

    [DllImport(Lib, EntryPoint = "gmb_pbkdf2_sha256", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Pbkdf2Sha256(byte[] password, nuint pwLen, byte[] salt, nuint saltLen,
        uint iterations, byte[] outKey, nuint dkLen);

    [DllImport(Lib, EntryPoint = "gmb_aes_encrypt_password", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr AesEncryptPassword(byte[] data, nuint len,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string password, out nuint outLen);

    [DllImport(Lib, EntryPoint = "gmb_aes_decrypt_password", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr AesDecryptPassword(byte[] data, nuint len,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string password, out nuint outLen);

    [DllImport(Lib, EntryPoint = "gmb_crypto_aes_decrypt_checked", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_aes_decrypt_checked(byte[] data, nuint len,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string password, out IntPtr outPtr, out nuint outLen);

    internal static int AesDecryptChecked(byte[] data, nuint len, string password,
        out IntPtr outPtr, out nuint outLen)
        => p_aes_decrypt_checked(data, len, password, out outPtr, out outLen);

    [DllImport(Lib, EntryPoint = "gmb_crypto_keygen_with_default", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_keygen_with_default([MarshalAs(UnmanagedType.LPUTF8Str)] string? algorithm,
        int keySize, int hasKeySize, [MarshalAs(UnmanagedType.LPUTF8Str)] string? curve,
        out int kind, out IntPtr outPrivate, out IntPtr outPublic);

    internal static int KeygenWithDefault(string? algorithm, int? keySize, string? curve,
        out int kind, out IntPtr outPrivate, out IntPtr outPublic)
        => p_keygen_with_default(algorithm, keySize ?? 0, keySize.HasValue ? 1 : 0, curve,
            out kind, out outPrivate, out outPublic);

    [DllImport(Lib, EntryPoint = "gmb_password_hash", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr PasswordHash([MarshalAs(UnmanagedType.LPUTF8Str)] string? password);

    [DllImport(Lib, EntryPoint = "gmb_password_verify", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int PasswordVerify([MarshalAs(UnmanagedType.LPUTF8Str)] string? password,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? stored);

    [DllImport(Lib, EntryPoint = "gmb_chacha20_xor", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ChaCha20Xor(byte[] key, byte[] nonce, byte[] input, nuint len, byte[] output);

    [DllImport(Lib, EntryPoint = "gmb_chacha20poly1305_encrypt", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ChaCha20Poly1305Encrypt(byte[] key, byte[] nonce, byte[]? aad, nuint aadLen,
        byte[] pt, nuint ptLen, byte[] ct, byte[] tag);

    [DllImport(Lib, EntryPoint = "gmb_chacha20poly1305_decrypt", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ChaCha20Poly1305Decrypt(byte[] key, byte[] nonce, byte[]? aad, nuint aadLen,
        byte[] ct, nuint ctLen, byte[] tag, byte[] pt);

    [DllImport(Lib, EntryPoint = "gmb_crypto_chacha20_checked", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_chacha20_checked(byte[] key, nuint keyLen, byte[] nonce, nuint nonceLen,
        byte[] data, nuint len, byte[] output);

    [DllImport(Lib, EntryPoint = "gmb_crypto_chacha20poly1305_encrypt_checked", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_chacha20poly1305_encrypt_checked(byte[] key, nuint keyLen,
        byte[] nonce, nuint nonceLen, byte[]? aad, nuint aadLen, byte[] pt, nuint ptLen,
        byte[] ct, byte[] tag);

    [DllImport(Lib, EntryPoint = "gmb_crypto_chacha20poly1305_decrypt_checked", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_chacha20poly1305_decrypt_checked(byte[] key, nuint keyLen,
        byte[] nonce, nuint nonceLen, byte[]? aad, nuint aadLen, byte[] ct, nuint ctLen,
        byte[] tag, nuint tagLen, byte[] pt);

    internal static int ChaCha20Checked(byte[] key, nuint keyLen, byte[] nonce, nuint nonceLen,
        byte[] data, nuint len, byte[] output)
        => p_chacha20_checked(key, keyLen, nonce, nonceLen, data, len, output);

    internal static int ChaCha20Poly1305EncryptChecked(byte[] key, nuint keyLen, byte[] nonce, nuint nonceLen,
        byte[]? aad, nuint aadLen, byte[] pt, nuint ptLen, byte[] ct, byte[] tag)
        => p_chacha20poly1305_encrypt_checked(key, keyLen, nonce, nonceLen, aad, aadLen, pt, ptLen, ct, tag);

    internal static int ChaCha20Poly1305DecryptChecked(byte[] key, nuint keyLen, byte[] nonce, nuint nonceLen,
        byte[]? aad, nuint aadLen, byte[] ct, nuint ctLen, byte[] tag, nuint tagLen, byte[] pt)
        => p_chacha20poly1305_decrypt_checked(key, keyLen, nonce, nonceLen, aad, aadLen, ct, ctLen, tag, tagLen, pt);

    [DllImport(Lib, EntryPoint = "gmb_base64_encode", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr Base64Encode(byte[] data, nuint len);

    [DllImport(Lib, EntryPoint = "gmb_base64_decode", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr Base64Decode([MarshalAs(UnmanagedType.LPUTF8Str)] string input, out nuint len);

    [DllImport(Lib, EntryPoint = "gmb_base64url_encode", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr Base64UrlEncode(byte[] data, nuint len);

    [DllImport(Lib, EntryPoint = "gmb_base64url_decode", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr Base64UrlDecode([MarshalAs(UnmanagedType.LPUTF8Str)] string input, out nuint len);

    [DllImport(Lib, EntryPoint = "gmb_hex_encode_string", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr HexEncode(byte[] data, nuint len);

    [DllImport(Lib, EntryPoint = "gmb_hex_decode", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr HexDecode([MarshalAs(UnmanagedType.LPUTF8Str)] string input, out nuint len);

    [DllImport(Lib, EntryPoint = "gmb_crypto_curve_supported", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CurveSupported([MarshalAs(UnmanagedType.LPUTF8Str)] string? name);

    [DllImport(Lib, EntryPoint = "gmb_crypto_keygen_pem", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int KeygenPem([MarshalAs(UnmanagedType.LPUTF8Str)] string? algorithm,
        int keySize, [MarshalAs(UnmanagedType.LPUTF8Str)] string? curve,
        out IntPtr outPrivate, out IntPtr outPublic);

    [DllImport(Lib, EntryPoint = "gmb_crypto_key_info_pem", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int KeyInfoPem([MarshalAs(UnmanagedType.LPUTF8Str)] string? pem,
        out int isPrivate, out int kind);

    [DllImport(Lib, EntryPoint = "gmb_crypto_export_pem_checked", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_export_pem_checked([MarshalAs(UnmanagedType.LPUTF8Str)] string? pem,
        int isPrivate, int includePrivate, out IntPtr outPem);

    internal static int ExportPemChecked(string? pem, bool isPrivate, bool includePrivate, out IntPtr outPem)
        => p_export_pem_checked(pem, isPrivate ? 1 : 0, includePrivate ? 1 : 0, out outPem);

    [DllImport(Lib, EntryPoint = "gmb_crypto_sigalg_for_kind", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_sigalg_for_kind(int kind, [Out] byte[] outBuf, nuint cap);

    internal static int SigAlgForKind(int kind, byte[] outBuf, nuint cap)
        => p_sigalg_for_kind(kind, outBuf, cap);

    [DllImport(Lib, EntryPoint = "gmb_crypto_sign_pem_checked", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_sign_pem_checked([MarshalAs(UnmanagedType.LPUTF8Str)] string? privatePem,
        int isPrivate, [MarshalAs(UnmanagedType.LPUTF8Str)] string? algorithm,
        byte[] data, nuint len, out IntPtr outSig, out nuint outLen);

    internal static int SignPemChecked(string? privatePem, bool isPrivate, string? algorithm,
        byte[] data, nuint len, out IntPtr outSig, out nuint outLen)
        => p_sign_pem_checked(privatePem, isPrivate ? 1 : 0, algorithm, data, len, out outSig, out outLen);

    [DllImport(Lib, EntryPoint = "gmb_crypto_verify_pem_checked", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_verify_pem_checked([MarshalAs(UnmanagedType.LPUTF8Str)] string? publicPem,
        int isPrivate, [MarshalAs(UnmanagedType.LPUTF8Str)] string? algorithm,
        byte[] data, nuint len, byte[] sig, nuint sigLen);

    internal static int VerifyPemChecked(string? publicPem, bool isPrivate, string? algorithm,
        byte[] data, nuint len, byte[] sig, nuint sigLen)
        => p_verify_pem_checked(publicPem, isPrivate ? 1 : 0, algorithm, data, len, sig, sigLen);

    [DllImport(Lib, EntryPoint = "gmb_crypto_rsa_oaep_encrypt_pem_checked", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_rsa_oaep_encrypt_pem_checked([MarshalAs(UnmanagedType.LPUTF8Str)] string? publicPem,
        int isPrivate, int kind, byte[] data, nuint len, out IntPtr outBuf, out nuint outLen);

    internal static int RsaOaepEncryptChecked(string? publicPem, bool isPrivate, int kind,
        byte[] data, nuint len, out IntPtr outBuf, out nuint outLen)
        => p_rsa_oaep_encrypt_pem_checked(publicPem, isPrivate ? 1 : 0, kind, data, len, out outBuf, out outLen);

    [DllImport(Lib, EntryPoint = "gmb_crypto_rsa_oaep_decrypt_pem_checked", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_rsa_oaep_decrypt_pem_checked([MarshalAs(UnmanagedType.LPUTF8Str)] string? privatePem,
        int isPrivate, int kind, byte[] data, nuint len, out IntPtr outBuf, out nuint outLen);

    internal static int RsaOaepDecryptChecked(string? privatePem, bool isPrivate, int kind,
        byte[] data, nuint len, out IntPtr outBuf, out nuint outLen)
        => p_rsa_oaep_decrypt_pem_checked(privatePem, isPrivate ? 1 : 0, kind, data, len, out outBuf, out outLen);

    [DllImport(Lib, EntryPoint = "gmb_crypto_bn_mod_inverse", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int BnModInverse([MarshalAs(UnmanagedType.LPUTF8Str)] string? aDec,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? nDec, out IntPtr outDec);

    [DllImport(Lib, EntryPoint = "gmb_crypto_import_pem_list", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_import_pem_list([MarshalAs(UnmanagedType.LPUTF8Str)] string? pem,
        out IntPtr items, out IntPtr privs, out IntPtr kinds, out int count);

    [DllImport(Lib, EntryPoint = "gmb_crypto_free_pem_list", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_free_pem_list(IntPtr items, IntPtr privs, IntPtr kinds, int count);

    internal static int ImportPemList(string pem, out (string[] Pems, int[] Privs, int[] Kinds) result)
    {
        result = (Array.Empty<string>(), Array.Empty<int>(), Array.Empty<int>());
        var rc = p_import_pem_list(pem, out var items, out var privs, out var kinds, out var count);
        if (rc == 0 || items == IntPtr.Zero || privs == IntPtr.Zero || kinds == IntPtr.Zero || count <= 0)
        {
            p_free_pem_list(items, privs, kinds, count > 0 ? count : 0);
            return rc;
        }
        try
        {
            var pems = new string[count];
            var pv = new int[count];
            var kd = new int[count];
            for (var i = 0; i < count; i++)
            {
                var p = Marshal.ReadIntPtr(items, i * IntPtr.Size);
                pems[i] = p == IntPtr.Zero ? "" : Marshal.PtrToStringUTF8(p) ?? "";
                pv[i] = Marshal.ReadInt32(privs, i * sizeof(int));
                kd[i] = Marshal.ReadInt32(kinds, i * sizeof(int));
            }
            result = (pems, pv, kd);
            return rc;
        }
        finally { p_free_pem_list(items, privs, kinds, count); }
    }

    internal static string? ModInverseDecimal(string aDec, string nDec, out bool ok)
    {
        ok = BnModInverse(aDec, nDec, out var p) != 0 && p != IntPtr.Zero;
        if (!ok) return null;
        try { return Marshal.PtrToStringUTF8(p); }
        finally { Free(p); }
    }

    internal static string TakeString(IntPtr p)
    {
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
    }

    internal static byte[] TakeBytes(IntPtr p, nuint len)
    {
        if (p == IntPtr.Zero) return Array.Empty<byte>();
        try
        {
            var n = checked((int)len);
            var outv = new byte[n];
            if (n > 0) Marshal.Copy(p, outv, 0, n);
            return outv;
        }
        finally { Free(p); }
    }
}
