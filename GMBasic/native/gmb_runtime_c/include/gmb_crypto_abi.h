/* ============================================================================
 * gmb_crypto_abi.h — helper ABI piatti per CommonLib.CryptoNative.cs
 * (random sicuro, constant-time compare, validazione base64, free dei buffer C).
 * ============================================================================ */
#ifndef GMB_CRYPTO_ABI_H
#define GMB_CRYPTO_ABI_H

#include "gmb_commonlib.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void  gmb_crypto_abi_random(unsigned char* out, int count);
int   gmb_crypto_abi_ct_eq(const unsigned char* a, const unsigned char* b, size_t n);
int   gmb_crypto_abi_b64_valid(const char* s);
void  gmb_crypto_abi_free(void* p);

/* Hash/HMAC aggiunti per CommonLib.CryptoUtils (BouncyCastle rimosso da hash/HMAC). */
void  gmb_sha224(const unsigned char* data, size_t len, unsigned char* out28);
void  gmb_sha384(const unsigned char* data, size_t len, unsigned char* out48);
void  gmb_sha3_256(const unsigned char* data, size_t len, unsigned char* out32);
void  gmb_sha3_512(const unsigned char* data, size_t len, unsigned char* out64);
void  gmb_hmac_md5(const unsigned char* key, size_t key_len,
                   const unsigned char* msg, size_t msg_len, unsigned char* out16);
void  gmb_hmac_sha1(const unsigned char* key, size_t key_len,
                    const unsigned char* msg, size_t msg_len, unsigned char* out20);

#ifdef __cplusplus
}
#endif

#endif /* GMB_CRYPTO_ABI_H */
