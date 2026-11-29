/* gmb_cua_ffi.c — adattatori ABI per il namespace FFI COMPUTER.
 *
 * PERCHÉ. Le funzioni CUA del runtime condiviso (gmb_agent_runtime/gmb_cua_runtime.c)
 * ritornano `gmb_string_t` (struct per valore), mentre l'emettitore FFI di una
 * `DECLARE ... AS STRING` chiama una funzione che ritorna `const char*`. Qui c'è SOLO
 * l'adattamento: copia in un buffer per-thread e `gmb_string_free` dell'originale.
 * NESSUNA logica duplicata (§0bis): la semantica resta in gmb_cua_runtime.c.
 *
 * DOVE VIVE. `libgmb_bsp` (target SHARED della VM/C) linka `gmb_vm`, che linka
 * `gmb_agent_runtime`: è la dylib già distribuita che esporta le `gmb_cua_computer_*`
 * ed è caricabile dal loader FFI. `shared/include/computer.inc` dichiara gli
 * `ofx_computer_*` con `LIB "gmb_bsp"`.
 *
 * Il buffer per-thread evita il leak dell'oggetto `gmb_string_t`: il chiamante FFI
 * copia la stringa durante la chiamata, quindi il buffer può essere riusato/creciuto
 * alla chiamata successiva. Lunghezza illimitata (realloc), non un tetto fisso.
 */
#include "gmb_cua_runtime.h"

#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#define GMB_CUA_TLS __declspec(thread)
#else
#define GMB_CUA_TLS __thread
#endif

static GMB_CUA_TLS char* g_cua_buf;
static GMB_CUA_TLS size_t g_cua_cap;

/* Copia `s` nel buffer TLS (NUL-terminato) e libera l'originale. */
static const char* cua_ret_str(gmb_string_t s)
{
    size_t n = (s.data && s.length > 0) ? s.length : 0;
    if (n + 1 > g_cua_cap)
    {
        char* b = (char*)realloc(g_cua_buf, n + 1);
        if (!b)
        {
            if (s.data) gmb_string_free(&s);
            return "";
        }
        g_cua_buf = b;
        g_cua_cap = n + 1;
    }
    if (n > 0) memcpy(g_cua_buf, s.data, n);
    g_cua_buf[n] = '\0';
    if (s.data) gmb_string_free(&s);
    return g_cua_buf;
}

/* ---- azioni (DOUBLE: 0 ok / -1 errore) ---- */
double ofx_computer_click(double x, double y)        { return gmb_cua_computer_click(x, y); }
double ofx_computer_double_click(double x, double y) { return gmb_cua_computer_double_click(x, y); }
double ofx_computer_move(double x, double y)         { return gmb_cua_computer_move(x, y); }
double ofx_computer_type(const char* text)           { return gmb_cua_computer_type(text ? text : ""); }
double ofx_computer_key(const char* keys)            { return gmb_cua_computer_key(keys ? keys : ""); }
double ofx_computer_hotkey(const char* combo)        { return gmb_cua_computer_hotkey(combo ? combo : ""); }

/* ---- cattura e registrazione (STRING: JSON o percorso) ---- */
const char* ofx_computer_screenshot(const char* path)
{
    return cua_ret_str(gmb_cua_computer_screenshot(path ? path : ""));
}
const char* ofx_computer_windows(void)
{
    return cua_ret_str(gmb_cua_computer_windows());
}
const char* ofx_computer_screenrecord(const char* path, double fps)
{
    return cua_ret_str(gmb_cua_computer_screenrecord(path ? path : "", fps));
}
const char* ofx_computer_screenrecord_start(const char* path, double fps)
{
    return cua_ret_str(gmb_cua_computer_screenrecord_start(path ? path : "", fps));
}
const char* ofx_computer_screenrecord_stop(void)
{
    return cua_ret_str(gmb_cua_computer_screenrecord_stop());
}
const char* ofx_computer_screenrecord_status(void)
{
    return cua_ret_str(gmb_cua_computer_screenrecord_status());
}
