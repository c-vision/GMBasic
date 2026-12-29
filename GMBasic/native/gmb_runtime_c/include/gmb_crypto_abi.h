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
int   gmb_crypto_abi_random_status(int count);
int   gmb_crypto_abi_ct_eq(const unsigned char* a, const unsigned char* b, size_t n);
int   gmb_crypto_abi_ct_eq_len(const unsigned char* a, size_t alen,
                               const unsigned char* b, size_t blen);
int   gmb_crypto_abi_b64_valid(const char* s);
void  gmb_crypto_abi_free(void* p);

/* Base64 standard: valida e decodifica in un solo passo (1 ok, 0 formato invalido). */
int   gmb_crypto_base64_decode_checked(const char* input, unsigned char** out, size_t* out_len);

/* ChaCha20 / Poly1305 con status di validazione: 0 ok, 1 key!=32, 2 nonce!=12,
 * 3 tag!=16, 4 cifratura fallita, 5 auth fallita. */
int   gmb_crypto_chacha20_checked(const unsigned char* key, size_t key_len,
                                  const unsigned char* nonce, size_t nonce_len,
                                  const unsigned char* data, size_t len, unsigned char* out);
int   gmb_crypto_chacha20poly1305_encrypt_checked(const unsigned char* key, size_t key_len,
                                                  const unsigned char* nonce, size_t nonce_len,
                                                  const unsigned char* aad, size_t aad_len,
                                                  const unsigned char* pt, size_t pt_len,
                                                  unsigned char* ct, unsigned char* tag);
int   gmb_crypto_chacha20poly1305_decrypt_checked(const unsigned char* key, size_t key_len,
                                                  const unsigned char* nonce, size_t nonce_len,
                                                  const unsigned char* aad, size_t aad_len,
                                                  const unsigned char* ct, size_t ct_len,
                                                  const unsigned char* tag, size_t tag_len,
                                                  unsigned char* pt);

/* Messaggi errore/validazione CommonLib.CryptoUtils (heap, liberare con
 * gmb_crypto_abi_free): kind 1..34, arg usato dai kind con segnaposto
 * (1/4 algoritmo, 2/3 path, 12 curva). Vedi gmb_crypto_abi.c per la tabella. */
char* gmb_crypto_error_text(int kind, const char* arg);

/* Selezione per nome (case-insensitive ASCII) di hash/HMAC: scrive in out (cap >= size)
 * e ritorna la lunghezza del digest, 0 se algoritmo sconosciuto o buffer insufficiente. */
int   gmb_crypto_hash_named(const char* algorithm, const unsigned char* data, size_t len,
                            unsigned char* out, size_t out_cap);
/* Elenco canonico degli hash supportati separato da virgole (stessa tabella di
 * gmb_crypto_hash_named): 0 ok, -1 buffer insufficiente. */
int   gmb_crypto_supported_hashes(char* out, size_t cap);
/* Policy CommonLib su CryptoKey (is_private/kind forniti dal wrapper host):
 * - export PEM: includi la privata se richiesto o se la chiave è già pubblica, altrimenti
 *   esporta la pubblica dalla privata (1 ok, 0 errore);
 * - algoritmo firma per kind (1=ECDSA -> SHA256withECDSA, altrimenti SHA256withRSA);
 * - sign/verify/RSA-OAEP con guardie di ruolo e tipo chiave restituiscono status espliciti
 *   (vedi commenti sotto), senza duplicare la policy nel managed. */
int   gmb_crypto_export_pem_checked(const char* pem, int is_private, int include_private,
                                    char** out_pem);
int   gmb_crypto_sigalg_for_kind(int kind, char* out, size_t cap);
/* 0 ok, 1 chiave non privata (serve privata), 2 firma fallita. */
int   gmb_crypto_sign_pem_checked(const char* private_pem, int is_private, const char* algorithm,
                                  const unsigned char* data, size_t len,
                                  unsigned char** out_sig, size_t* out_len);
/* 1 firmato valido, 0 non valido/errore, 2 chiave privata fornita (serve pubblica). */
int   gmb_crypto_verify_pem_checked(const char* public_pem, int is_private, const char* algorithm,
                                    const unsigned char* data, size_t len,
                                    const unsigned char* sig, size_t sig_len);
/* 0 ok, 1 chiave non pubblica (serve pubblica), 2 chiave non RSA, 3 cifratura fallita. */
int   gmb_crypto_rsa_oaep_encrypt_pem_checked(const char* public_pem, int is_private, int kind,
                                              const unsigned char* data, size_t len,
                                              unsigned char** out, size_t* out_len);
/* 0 ok, 1 chiave non privata (serve privata), 2 chiave non RSA, 3 decifratura fallita. */
int   gmb_crypto_rsa_oaep_decrypt_pem_checked(const char* private_pem, int is_private, int kind,
                                              const unsigned char* data, size_t len,
                                              unsigned char** out, size_t* out_len);
/* Hash di un file: 0 ok, 1 algoritmo sconosciuto, 2 file assente, 3 errore lettura. */
int   gmb_crypto_hash_file_named(const char* algorithm, const char* path,
                                 unsigned char* out, size_t out_cap, int* out_len);
int   gmb_crypto_hmac_named(const char* algorithm,
                            const unsigned char* key, size_t key_len,
                            const unsigned char* msg, size_t msg_len,
                            unsigned char* out, size_t out_cap);

/* AES-GCM password decrypt con status: 0 ok, 1 formato troppo corto/invalido, 2 auth fallita. */
int   gmb_crypto_aes_decrypt_checked(const unsigned char* enc, size_t len, const char* password,
                                     unsigned char** out, size_t* out_len);

/* Keygen con policy CommonLib: 0 ok, 1 alg sconosciuto, 2 RSA<2048, 3 curva non supportata,
 * 4/5 generazione fallita (RSA/ECDSA). out_kind: 1=ECDSA, 2=RSA. */
int   gmb_crypto_keygen_named(const char* algorithm, int key_size, const char* curve_name,
                              int* out_kind, char** out_private, char** out_public);
/* Variante con default CommonLib: se has_key_size == 0 usa 2048 (RSA). */
int   gmb_crypto_keygen_with_default(const char* algorithm, int key_size, int has_key_size,
                                     const char* curve_name, int* out_kind,
                                     char** out_private, char** out_public);

/* Hash/HMAC aggiunti per CommonLib.CryptoUtils (BouncyCastle rimosso da hash/HMAC). */
void  gmb_sha224(const unsigned char* data, size_t len, unsigned char* out28);
void  gmb_sha384(const unsigned char* data, size_t len, unsigned char* out48);
void  gmb_sha3_256(const unsigned char* data, size_t len, unsigned char* out32);
void  gmb_sha3_512(const unsigned char* data, size_t len, unsigned char* out64);
void  gmb_hmac_md5(const unsigned char* key, size_t key_len,
                   const unsigned char* msg, size_t msg_len, unsigned char* out16);
void  gmb_hmac_sha1(const unsigned char* key, size_t key_len,
                    const unsigned char* msg, size_t msg_len, unsigned char* out20);

/* Crittografia asimmetrica OpenSSL EVP (CommonLib.CryptoUtils): PEM/chiavi, firma e RSA-OAEP. */
int   gmb_crypto_curve_supported(const char* name);
int   gmb_crypto_keygen_pem(const char* algorithm, int key_size, const char* curve_name,
                            char** out_private, char** out_public);
int   gmb_crypto_key_info_pem(const char* pem, int* out_private, int* out_kind);
int   gmb_crypto_public_pem(const char* pem, char** out_public);
int   gmb_crypto_sign_pem(const char* private_pem, const char* algorithm,
                          const unsigned char* data, size_t len,
                          unsigned char** out_sig, size_t* out_len);
int   gmb_crypto_verify_pem(const char* public_pem, const char* algorithm,
                            const unsigned char* data, size_t len,
                            const unsigned char* sig, size_t sig_len);
int   gmb_crypto_rsa_oaep_encrypt_pem(const char* public_pem, const unsigned char* data, size_t len,
                                      unsigned char** out, size_t* out_len);
int   gmb_crypto_rsa_oaep_decrypt_pem(const char* private_pem, const unsigned char* data, size_t len,
                                      unsigned char** out, size_t* out_len);
int   gmb_crypto_bn_mod_inverse(const char* a_dec, const char* n_dec, char** out_dec);
int   gmb_crypto_import_pem_list(const char* pem, char*** out_items, int** out_privs,
                                 int** out_kinds, int* out_count);
void  gmb_crypto_free_pem_list(char** items, int* privs, int* kinds, int count);

#ifdef __cplusplus
}
#endif

#endif /* GMB_CRYPTO_ABI_H */
