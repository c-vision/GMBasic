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

#ifdef __cplusplus
}
#endif

#endif /* GMB_CRYPTO_ABI_H */
