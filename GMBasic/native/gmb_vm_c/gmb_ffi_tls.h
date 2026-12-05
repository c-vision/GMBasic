/* FILE: native/gmb_vm_c/gmb_ffi_tls.h
 * Buffer per-thread condiviso dagli adattatori FFI `ofx_*` (gmb_cua_ffi.c, gmb_brains_ffi.c).
 *
 * PERCHÉ. Il runtime restituisce stringhe `char*` allocate (o `gmb_string_t` per valore),
 * mentre l'emettitore FFI di una `DECLARE ... AS STRING` chiama una funzione che ritorna
 * `const char*`. L'adattatore copia nel buffer, libera l'originale e restituisce il puntatore
 * al buffer; il chiamante FFI copia durante la chiamata, quindi il buffer si riusa alla
 * chiamata successiva (nessun leak, nessun tetto fisso: realloc).
 *
 * PERCHÉ UN HEADER E NON UNA COPIA. Due file di adattatori usano lo stesso meccanismo:
 * definirlo qui, `static` per TU, evita di duplicare la logica (§0bis) e mantiene il
 * per-thread anche su wasm32-wasi (verificato: `__thread` compila e il target è
 * single-thread, quindi il buffer è semplicemente globale).
 */
#ifndef GMB_FFI_TLS_H
#define GMB_FFI_TLS_H

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#define GMB_FFI_TLS __declspec(thread)
#else
#define GMB_FFI_TLS __thread
#endif

static GMB_FFI_TLS char*  g_ffi_tls_buf;
static GMB_FFI_TLS size_t g_ffi_tls_cap;

/* Assicura spazio per `n` byte (+NUL). Ritorna il buffer o NULL se la realloc fallisce
 * (in quel caso il buffer precedente resta valido). */
static char* gmb_ffi_tls_reserve(size_t n)
{
    if (n + 1 > g_ffi_tls_cap)
    {
        char* b = (char*)realloc(g_ffi_tls_buf, n + 1);
        if (!b) return NULL;
        g_ffi_tls_buf = b;
        g_ffi_tls_cap = n + 1;
    }
    return g_ffi_tls_buf;
}

/* Copia una stringa C (non posseduta) nel buffer TLS. */
static const char* gmb_ffi_tls_str(const char* src)
{
    size_t n = src ? strlen(src) : 0;
    char* b = gmb_ffi_tls_reserve(n);
    if (!b) return "";
    if (n) memcpy(b, src, n);
    b[n] = '\0';
    return b;
}

/* Copia una `char*` malloc'ed del runtime nel buffer TLS e la libera. */
static const char* gmb_ffi_tls_owned(char* p)
{
    const char* r = gmb_ffi_tls_str(p ? p : "");
    free(p);
    return r;
}

#endif /* GMB_FFI_TLS_H */
