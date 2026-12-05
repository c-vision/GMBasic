/* gmb_doc_ffi.c — adattatori FFI per il namespace CONVERT (documenti).
 *
 * PERCHÉ. La conversione documentale vive già in C (`native/gmb_doc_c`, `gmb_doc.h`):
 * `gmb_doc_convert/batch/web/formats`, l'API a handle `gmb_doc_open/close/page_count/
 * extract_*` e `gmb_doc_extract/extract_engine`. Prima le funzioni BASIC erano builtin:
 * IL/PCode passavano da `IlRuntime.Doc*` + `NativeDocPdf`/`ConversionLazy`, VM/C e
 * C99Native chiamavano il C. Qui diventano un modulo FFI (`shared/include/convert.inc`)
 * con UNA sola implementazione per le 4 gambe (§0bis).
 *
 * DOVE VIVE. `libgmb_bsp` (linka `gmb_vm`, che include `gmb_doc`).
 *
 * ABI. Le stringhe del runtime C sono `char*` malloc-ato: qui vengono copiate in un
 * buffer per-thread e liberate (nessun leak, nessun tetto fisso). Handle documento =
 * int (>0; 0 = errore).
 */
#include "gmb_doc.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#define GMB_DOC_TLS __declspec(thread)
#else
#define GMB_DOC_TLS __thread
#endif

static GMB_DOC_TLS char* g_doc_buf;
static GMB_DOC_TLS size_t g_doc_cap;

/* Copia una stringa malloc-ata nel buffer TLS (NUL-terminato) e libera l'originale. */
static const char* doc_ret(char* s)
{
    size_t n = s ? strlen(s) : 0;
    if (n + 1 > g_doc_cap)
    {
        char* nb = (char*)realloc(g_doc_buf, n + 1);
        if (!nb) { free(s); return ""; }
        g_doc_buf = nb;
        g_doc_cap = n + 1;
    }
    if (n) memcpy(g_doc_buf, s, n);
    g_doc_buf[n] = 0;
    free(s);
    return g_doc_buf;
}

/* ── conversione file → md/html/text ───────────────────────────────────────── */
const char* ofx_doc_tomd(const char* path)   { return doc_ret(gmb_doc_convert(path, "md")); }
const char* ofx_doc_tohtml(const char* path) { return doc_ret(gmb_doc_convert(path, "html")); }
const char* ofx_doc_totext(const char* path) { return doc_ret(gmb_doc_convert(path, "text")); }

const char* ofx_doc_batch(const char* dir, const char* fmt, int64_t rec)
{
    return doc_ret(gmb_doc_batch(dir, (fmt && fmt[0]) ? fmt : "md", (int)rec));
}

const char* ofx_doc_web(const char* url)  { return doc_ret(gmb_doc_web(url, "md")); }
const char* ofx_doc_formats(void)         { return doc_ret(gmb_doc_formats_s()); }

/* ── API a handle (PDF) ────────────────────────────────────────────────────── */
int64_t ofx_doc_open(const char* path) { return (path && path[0]) ? gmb_doc_open(path) : 0; }
int64_t ofx_doc_close(int64_t h)       { gmb_doc_close((int)h); return 0; }
int64_t ofx_doc_page_count(int64_t h)  { return gmb_doc_page_count((int)h); }

const char* ofx_doc_text(int64_t h, int64_t page)
{ return doc_ret(gmb_doc_extract_text((int)h, (int)page)); }

const char* ofx_doc_markdown(int64_t h, int64_t page)
{ return doc_ret(gmb_doc_extract_markdown((int)h, (int)page)); }

const char* ofx_doc_html(int64_t h, int64_t page)
{ return doc_ret(gmb_doc_extract_html((int)h, (int)page)); }

const char* ofx_doc_metadata(int64_t h)
{ return doc_ret(gmb_doc_metadata((int)h)); }

const char* ofx_doc_search(int64_t h, const char* pattern)
{ return doc_ret(gmb_doc_search((int)h, pattern ? pattern : "")); }

int64_t ofx_doc_images(int64_t h, int64_t page, const char* dir)
{ return gmb_doc_extract_images((int)h, (int)page, dir ? dir : ""); }

int64_t ofx_doc_render(int64_t h, int64_t page, int64_t dpi, const char* out)
{ return gmb_doc_render_png((int)h, (int)page, (int)dpi, out ? out : ""); }

/* ── estrazione / engine / comandi ─────────────────────────────────────────── */
const char* ofx_doc_extract(const char* path)        { return doc_ret(gmb_doc_extract(path)); }
const char* ofx_doc_extract_engine(const char* path) { return doc_ret(gmb_doc_extract_engine(path)); }

int64_t ofx_doc_extract_to(const char* src, const char* dest)
{ return gmb_doc_extract_to(src, dest); }

int64_t ofx_doc_render_to(const char* src, const char* dest)
{ return gmb_doc_render_to(src, dest); }
