/* ============================================================================
 * gmb_crypto_abi.c — helper piatti per CommonLib.CryptoNative.cs.
 * ============================================================================ */
#include "gmb_crypto_abi.h"
#include <stdlib.h>
#include <string.h>

void gmb_crypto_abi_random(unsigned char* out, int count) {
    if (out && count > 0) gmb_secure_random_bytes(out, (size_t)count);
}

int gmb_crypto_abi_ct_eq(const unsigned char* a, const unsigned char* b, size_t n) {
    unsigned char diff = 0;
    if (!a || !b) return 0;
    for (size_t i = 0; i < n; i++) diff |= (unsigned char)(a[i] ^ b[i]);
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
