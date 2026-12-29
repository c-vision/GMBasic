/* ============================================================================
 * gmb_crypto_abi.c — helper piatti per CommonLib.CryptoNative.cs.
 * ============================================================================ */
#include "gmb_crypto_abi.h"
#include "gmb_fs_abi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void gmb_crypto_abi_random(unsigned char* out, int count) {
    if (out && count > 0) gmb_secure_random_bytes(out, (size_t)count);
}

int gmb_crypto_abi_random_status(int count) {
    return count < 0 ? 1 : 0;
}

int gmb_crypto_abi_ct_eq(const unsigned char* a, const unsigned char* b, size_t n) {
    unsigned char diff = 0;
    if (!a || !b) return 0;
    for (size_t i = 0; i < n; i++) diff |= (unsigned char)(a[i] ^ b[i]);
    return diff == 0 ? 1 : 0;
}

int gmb_crypto_abi_ct_eq_len(const unsigned char* a, size_t alen,
                             const unsigned char* b, size_t blen) {
    unsigned char diff = 0;
    if (alen != blen) return 0;
    if (alen == 0) return 1;
    if (!a || !b) return 0;
    for (size_t i = 0; i < alen; i++) diff |= (unsigned char)(a[i] ^ b[i]);
    return diff == 0 ? 1 : 0;
}

/* Validazione base64 standard (come Convert.FromBase64String: spazi ignorati,
 * lunghezza multipla di 4, padding solo in coda). */
int gmb_crypto_abi_b64_valid(const char* s) {
    if (!s) return 0;
    size_t n = 0;
    int pad = 0;
    for (const char* p = s; *p; p++) {
        char c = *p;
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        if (c == '=') { pad++; if (pad > 2) return 0; continue; }
        if (pad > 0) return 0;
        int ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                 (c >= '0' && c <= '9') || c == '+' || c == '/';
        if (!ok) return 0;
        n++;
    }
    if (n == 0) return pad == 0 ? 1 : 0;
    return ((n + (size_t)pad) % 4 == 0) ? 1 : 0;
}

void gmb_crypto_abi_free(void* p) { free(p); }

int gmb_crypto_base64_decode_checked(const char* input, unsigned char** out, size_t* out_len)
{
    if (out) *out = NULL;
    if (out_len) *out_len = 0;
    if (!gmb_crypto_abi_b64_valid(input)) return 0;
    size_t n = 0;
    uint8_t* p = gmb_base64_decode(input ? input : "", &n);
    if (!p) return 0;
    if (out) *out = p; else free(p);
    if (out_len) *out_len = n;
    return 1;
}

static int crypto_abi_ieq(const char* a, const char* b)
{
    if (!a || !b) return 0;
    while (*a && *b)
    {
        char ca = *a, cb = *b;
        if (ca >= 'a' && ca <= 'z') ca = (char)(ca - 32);
        if (cb >= 'a' && cb <= 'z') cb = (char)(cb - 32);
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == *b;
}

typedef struct {
    const char* name;
    void (*hash)(const unsigned char*, size_t, unsigned char*);
    size_t out_size;
} gmb_crypto_hash_entry_t;

/* Tabella UNICA degli hash supportati (ordine storico di CoreSupportedHashAlgorithms); usata
 * sia dalla selezione per nome sia dall'elenco pubblico. */
static const gmb_crypto_hash_entry_t gmb_crypto_hashes[] = {
    { "MD5",         gmb_md5,        16 },
    { "SHA1",        gmb_sha1,       20 },
    { "SHA224",      gmb_sha224,     28 },
    { "SHA256",      gmb_sha256,     32 },
    { "SHA384",      gmb_sha384,     48 },
    { "SHA512",      gmb_sha512,     64 },
    { "SHA3-256",    gmb_sha3_256,   32 },
    { "SHA3-512",    gmb_sha3_512,   64 },
    { "RIPEMD160",   gmb_ripemd160,  20 },
    { "KECCAK256",   gmb_keccak256,  32 },
    { "BLAKE2B-256", gmb_blake2b256, 32 },
};

int gmb_crypto_supported_hashes(char* out, size_t cap)
{
    if (!out || cap == 0) return -1;
    out[0] = '\0';
    size_t pos = 0;
    for (size_t i = 0; i < sizeof(gmb_crypto_hashes) / sizeof(gmb_crypto_hashes[0]); i++)
    {
        const char* name = gmb_crypto_hashes[i].name;
        size_t len = strlen(name);
        size_t need = pos + (pos ? 1 : 0) + len + 1;
        if (need > cap) { out[0] = '\0'; return -1; }
        if (pos) out[pos++] = ',';
        memcpy(out + pos, name, len);
        pos += len;
        out[pos] = '\0';
    }
    return 0;
}

int gmb_crypto_hash_named(const char* algorithm, const unsigned char* data, size_t len,
                          unsigned char* out, size_t out_cap)
{
    if (!algorithm || !out) return 0;
    for (size_t i = 0; i < sizeof(gmb_crypto_hashes) / sizeof(gmb_crypto_hashes[0]); i++)
    {
        if (!crypto_abi_ieq(algorithm, gmb_crypto_hashes[i].name)) continue;
        if (out_cap < gmb_crypto_hashes[i].out_size) return 0;
        gmb_crypto_hashes[i].hash(data, len, out);
        return (int)gmb_crypto_hashes[i].out_size;
    }
    return 0;
}

int gmb_crypto_hash_file_named(const char* algorithm, const char* path,
                               unsigned char* out, size_t out_cap, int* out_len)
{
    if (out_len) *out_len = 0;
    if (!algorithm || !path || !out) return 3;
    if (!gmb_fsabi_file_exists(path)) return 2;
    FILE* f = fopen(path, "rb");
    if (!f) return 3;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 3; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return 3; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 3; }
    unsigned char* buf = (unsigned char*)malloc(sz > 0 ? (size_t)sz : 1);
    if (!buf) { fclose(f); return 3; }
    size_t got = sz > 0 ? fread(buf, 1, (size_t)sz, f) : 0;
    fclose(f);
    if (got != (size_t)sz) { free(buf); return 3; }
    int n = gmb_crypto_hash_named(algorithm, buf, (size_t)sz, out, out_cap);
    free(buf);
    if (n <= 0) return 1;
    if (out_len) *out_len = n;
    return 0;
}

int gmb_crypto_hmac_named(const char* algorithm,
                          const unsigned char* key, size_t key_len,
                          const unsigned char* msg, size_t msg_len,
                          unsigned char* out, size_t out_cap)
{
    if (!algorithm || !out) return 0;
    if (crypto_abi_ieq(algorithm, "SHA256")) { if (out_cap < 32) return 0; gmb_hmac_sha256(key, key_len, msg, msg_len, out); return 32; }
    if (crypto_abi_ieq(algorithm, "SHA384")) { if (out_cap < 48) return 0; gmb_hmac_sha384(key, key_len, msg, msg_len, out); return 48; }
    if (crypto_abi_ieq(algorithm, "SHA512")) { if (out_cap < 64) return 0; gmb_hmac_sha512(key, key_len, msg, msg_len, out); return 64; }
    if (crypto_abi_ieq(algorithm, "SHA1")) { if (out_cap < 20) return 0; gmb_hmac_sha1(key, key_len, msg, msg_len, out); return 20; }
    if (crypto_abi_ieq(algorithm, "MD5")) { if (out_cap < 16) return 0; gmb_hmac_md5(key, key_len, msg, msg_len, out); return 16; }
    return 0;
}

int gmb_crypto_keygen_named(const char* algorithm, int key_size, const char* curve_name,
                            int* out_kind, char** out_private, char** out_public)
{
    if (out_kind) *out_kind = 0;
    if (out_private) *out_private = NULL;
    if (out_public) *out_public = NULL;
    if (!algorithm || !out_private || !out_public) return 1;
    int is_rsa = crypto_abi_ieq(algorithm, "RSA");
    int is_ec = crypto_abi_ieq(algorithm, "ECDSA");
    if (!is_rsa && !is_ec) return 1;
    if (is_rsa)
    {
        if (key_size < 2048) return 2;
    }
    else
    {
        const char* curve = curve_name ? curve_name : "secp256k1";
        if (gmb_crypto_curve_supported(curve) == 0) return 3;
    }
    int ok = gmb_crypto_keygen_pem(is_rsa ? "RSA" : "ECDSA",
                                   is_rsa ? key_size : 0,
                                   is_rsa ? NULL : curve_name,
                                   out_private, out_public);
    if (!ok) return is_rsa ? 4 : 5;
    if (out_kind) *out_kind = is_ec ? 1 : 2;
    return 0;
}

int gmb_crypto_keygen_with_default(const char* algorithm, int key_size, int has_key_size,
                                   const char* curve_name, int* out_kind,
                                   char** out_private, char** out_public)
{
    return gmb_crypto_keygen_named(algorithm, has_key_size ? key_size : 2048, curve_name,
                                   out_kind, out_private, out_public);
}

int gmb_crypto_export_pem_checked(const char* pem, int is_private, int include_private,
                                  char** out_pem)
{
    if (out_pem) *out_pem = NULL;
    if (!pem || !out_pem) return 0;
    if (include_private || !is_private) {
        size_t n = strlen(pem);
        char* copy = (char*)malloc(n + 1);
        if (!copy) return 0;
        memcpy(copy, pem, n + 1);
        *out_pem = copy;
        return 1;
    }
    return gmb_crypto_public_pem(pem, out_pem);
}

int gmb_crypto_sigalg_for_kind(int kind, char* out, size_t cap)
{
    if (out && cap) out[0] = '\0';
    if (!out || !cap) return 0;
    const char* alg = kind == 1 ? "SHA256withECDSA" : "SHA256withRSA";
    size_t n = strlen(alg);
    if (n + 1 > cap) return 0;
    memcpy(out, alg, n + 1);
    return 1;
}

int gmb_crypto_sign_pem_checked(const char* private_pem, int is_private, const char* algorithm,
                                const unsigned char* data, size_t len,
                                unsigned char** out_sig, size_t* out_len)
{
    if (out_sig) *out_sig = NULL;
    if (out_len) *out_len = 0;
    if (!is_private) return 1;
    if (!out_sig || !out_len) return 2;
    return gmb_crypto_sign_pem(private_pem, algorithm, data, len, out_sig, out_len) ? 0 : 2;
}

int gmb_crypto_verify_pem_checked(const char* public_pem, int is_private, const char* algorithm,
                                  const unsigned char* data, size_t len,
                                  const unsigned char* sig, size_t sig_len)
{
    if (is_private) return 2;
    return gmb_crypto_verify_pem(public_pem, algorithm, data, len, sig, sig_len) ? 1 : 0;
}

int gmb_crypto_rsa_oaep_encrypt_pem_checked(const char* public_pem, int is_private, int kind,
                                            const unsigned char* data, size_t len,
                                            unsigned char** out, size_t* out_len)
{
    if (out) *out = NULL;
    if (out_len) *out_len = 0;
    if (is_private) return 1;
    if (kind != 2) return 2;
    if (!out || !out_len) return 3;
    return gmb_crypto_rsa_oaep_encrypt_pem(public_pem, data, len, out, out_len) ? 0 : 3;
}

int gmb_crypto_rsa_oaep_decrypt_pem_checked(const char* private_pem, int is_private, int kind,
                                            const unsigned char* data, size_t len,
                                            unsigned char** out, size_t* out_len)
{
    if (out) *out = NULL;
    if (out_len) *out_len = 0;
    if (!is_private) return 1;
    if (kind != 2) return 2;
    if (!out || !out_len) return 3;
    return gmb_crypto_rsa_oaep_decrypt_pem(private_pem, data, len, out, out_len) ? 0 : 3;
}

int gmb_crypto_chacha20_checked(const unsigned char* key, size_t key_len,
                                const unsigned char* nonce, size_t nonce_len,
                                const unsigned char* data, size_t len, unsigned char* out)
{
    if (!key || key_len != 32) return 1;
    if (!nonce || nonce_len != 12) return 2;
    if (!out) return 3;
    gmb_chacha20_xor(key, nonce, data, len, out);
    return 0;
}

int gmb_crypto_chacha20poly1305_encrypt_checked(const unsigned char* key, size_t key_len,
                                                const unsigned char* nonce, size_t nonce_len,
                                                const unsigned char* aad, size_t aad_len,
                                                const unsigned char* pt, size_t pt_len,
                                                unsigned char* ct, unsigned char* tag)
{
    if (!key || key_len != 32) return 1;
    if (!nonce || nonce_len != 12) return 2;
    if (!ct || !tag) return 4;
    return gmb_chacha20poly1305_encrypt(key, nonce, aad, aad_len, pt, pt_len, ct, tag) == 0 ? 0 : 4;
}

int gmb_crypto_chacha20poly1305_decrypt_checked(const unsigned char* key, size_t key_len,
                                                const unsigned char* nonce, size_t nonce_len,
                                                const unsigned char* aad, size_t aad_len,
                                                const unsigned char* ct, size_t ct_len,
                                                const unsigned char* tag, size_t tag_len,
                                                unsigned char* pt)
{
    if (!key || key_len != 32) return 1;
    if (!nonce || nonce_len != 12) return 2;
    if (!tag || tag_len != 16) return 3;
    if (!pt) return 5;
    return gmb_chacha20poly1305_decrypt(key, nonce, aad, aad_len, ct, ct_len, tag, pt) == 0 ? 0 : 5;
}

static char* crypto_error_dup(const char* text)
{
    size_t n = strlen(text);
    char* out = (char*)malloc(n + 1);
    if (out) memcpy(out, text, n + 1);
    return out;
}

static char* crypto_error_format(const char* fmt, const char* arg)
{
    const char* a = arg ? arg : "";
    size_t cap = strlen(fmt) + strlen(a) + 1;
    char* out = (char*)malloc(cap);
    if (out) snprintf(out, cap, fmt, a);
    return out;
}

char* gmb_crypto_error_text(int kind, const char* arg)
{
    switch (kind)
    {
        case 1:  return crypto_error_format("Unsupported hash algorithm: %s", arg);
        case 2:  return crypto_error_format("Could not find file '%s'.", arg);
        case 3:  return crypto_error_format("Could not read file '%s'.", arg);
        case 4:  return crypto_error_format("Unsupported HMAC algorithm: %s", arg);
        case 5:  return crypto_error_dup("AES-GCM encryption failed.");
        case 6:  return crypto_error_dup("Invalid encrypted data format or length.");
        case 7:  return crypto_error_dup("The input is not a valid Base-64 string.");
        case 8:  return crypto_error_dup("Invalid Base64URL string.");
        case 9:  return crypto_error_dup("The input is not a valid Hex string.");
        case 10: return crypto_error_dup("Unsupported key algorithm. Use 'RSA' or 'ECDSA'.");
        case 11: return crypto_error_dup("RSA key size must be at least 2048 bits.");
        case 12: return crypto_error_format("Curve ECDSA non supportata: %s", arg);
        case 13: return crypto_error_dup("Generazione coppia chiavi RSA fallita.");
        case 14: return crypto_error_dup("Generazione coppia chiavi ECDSA fallita.");
        case 15: return crypto_error_dup("Generazione coppia chiavi fallita.");
        case 16: return crypto_error_dup("Export PEM della chiave pubblica fallito.");
        case 17: return crypto_error_dup("Invalid or unsupported PEM format.");
        case 18: return crypto_error_dup("No valid key found in PEM data.");
        case 19: return crypto_error_dup("A private key is required for signing.");
        case 20: return crypto_error_dup("Signing failed.");
        case 21: return crypto_error_dup("A public key is required for verification.");
        case 22: return crypto_error_dup("A public key is required for encryption.");
        case 23: return crypto_error_dup("Asymmetric encryption is only supported for RSA keys.");
        case 24: return crypto_error_dup("Asymmetric encryption failed.");
        case 25: return crypto_error_dup("A private key is required for decryption.");
        case 26: return crypto_error_dup("Asymmetric decryption is only supported for RSA keys.");
        case 27: return crypto_error_dup("Asymmetric decryption failed.");
        case 28: return crypto_error_dup("Password hash failed.");
        case 29: return crypto_error_dup("ChaCha20 requires a 32-byte key.");
        case 30: return crypto_error_dup("ChaCha20 requires a 12-byte nonce.");
        case 31: return crypto_error_dup("ChaCha20 failed.");
        case 32: return crypto_error_dup("ChaCha20-Poly1305 requires a 32-byte key.");
        case 33: return crypto_error_dup("ChaCha20-Poly1305 requires a 12-byte nonce.");
        case 34: return crypto_error_dup("ChaCha20-Poly1305 encryption failed.");
        default: return crypto_error_dup("");
    }
}
