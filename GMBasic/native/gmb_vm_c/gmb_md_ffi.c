/* gmb_md_ffi.c — adattatori FFI per il Markdown AST del namespace CONVERT.
 *
 * PERCHÉ. Il motore C esiste già (`native/gmb_runtime_c/src/gmb_md.c`, `gmb_md.h`):
 * `gmb_md_parse/headings/links/images/tables/codeblocks/query/tree/to_html/to_text/
 * validate/strip/format` lavorano su `gmb_val_t` (dict/list boxati). L'ABI FFI non
 * trasporta `gmb_val_t`, quindi qui il valore viaggia come **testo JSON**
 * (`gmb_val_to_json` / `gmb_json_parse`): le wrapper BASIC in `shared/include/
 * convert.inc` ricostruiscono il valore con `JSON.PARSE(...)` (e serializzano il doc
 * con `JSON.STRINGIFY`). Il motore resta UNO (C) per tutte e 4 le gambe (§0bis).
 *
 * DOVE VIVE. `libgmb_bsp` (linka la core condivisa). Stringhe = buffer per-thread.
 */
#include "gmb_md.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#define GMB_MD_TLS __declspec(thread)
#else
#define GMB_MD_TLS __thread
#endif

static GMB_MD_TLS char* g_md_buf;
static GMB_MD_TLS size_t g_md_cap;

static const char* md_ret(char* s)
{
    size_t n = s ? strlen(s) : 0;
    if (n + 1 > g_md_cap)
    {
        char* nb = (char*)realloc(g_md_buf, n + 1);
        if (!nb) { free(s); return ""; }
        g_md_buf = nb;
        g_md_cap = n + 1;
    }
    if (n) memcpy(g_md_buf, s, n);
    g_md_buf[n] = 0;
    free(s);
    return g_md_buf;
}

/* gmb_string_t (JSON) → buffer TLS. */
static const char* md_ret_json(gmb_string_t js)
{
    char* copy = strdup(js.data ? js.data : "");
    gmb_string_free(&js);
    return md_ret(copy);
}

/* doc JSON (testo) → gmb_val_t; NULL se non valido. */
static gmb_val_t md_doc(const char* doc_json)
{
    return gmb_json_parse(doc_json ? doc_json : "");
}

/* ── parse + estrazioni (val → JSON) ──────────────────────────────────────── */
const char* ofx_md_parse(const char* text)
{
    gmb_val_t v = gmb_md_parse(text ? text : "");
    const char* r = md_ret_json(gmb_val_to_json(v));
    gmb_val_release(v);
    return r;
}

const char* ofx_md_headings(const char* doc_json, int64_t level)
{
    gmb_val_t d = md_doc(doc_json);
    gmb_val_t v = gmb_md_headings(d, (int)level);
    const char* r = md_ret_json(gmb_val_to_json(v));
    gmb_val_release(v);
    gmb_val_release(d);
    return r;
}

const char* ofx_md_links(const char* doc_json)
{
    gmb_val_t d = md_doc(doc_json);
    gmb_val_t v = gmb_md_links(d);
    const char* r = md_ret_json(gmb_val_to_json(v));
    gmb_val_release(v);
    gmb_val_release(d);
    return r;
}

const char* ofx_md_images(const char* doc_json)
{
    gmb_val_t d = md_doc(doc_json);
    gmb_val_t v = gmb_md_images(d);
    const char* r = md_ret_json(gmb_val_to_json(v));
    gmb_val_release(v);
    gmb_val_release(d);
    return r;
}

const char* ofx_md_tables(const char* doc_json)
{
    gmb_val_t d = md_doc(doc_json);
    gmb_val_t v = gmb_md_tables(d);
    const char* r = md_ret_json(gmb_val_to_json(v));
    gmb_val_release(v);
    gmb_val_release(d);
    return r;
}

const char* ofx_md_codeblocks(const char* doc_json)
{
    gmb_val_t d = md_doc(doc_json);
    gmb_val_t v = gmb_md_codeblocks(d);
    const char* r = md_ret_json(gmb_val_to_json(v));
    gmb_val_release(v);
    gmb_val_release(d);
    return r;
}

const char* ofx_md_query(const char* doc_json, const char* selector)
{
    gmb_val_t d = md_doc(doc_json);
    gmb_val_t v = gmb_md_query(d, selector ? selector : "");
    const char* r = md_ret_json(gmb_val_to_json(v));
    gmb_val_release(v);
    gmb_val_release(d);
    return r;
}

/* ── renderer (val → stringa) ─────────────────────────────────────────────── */
const char* ofx_md_tree(const char* doc_json)
{
    gmb_val_t d = md_doc(doc_json);
    const char* r = md_ret(gmb_md_tree(d));
    gmb_val_release(d);
    return r;
}

const char* ofx_md_to_html(const char* doc_json)
{
    gmb_val_t d = md_doc(doc_json);
    const char* r = md_ret(gmb_md_to_html(d));
    gmb_val_release(d);
    return r;
}

const char* ofx_md_to_text(const char* doc_json)
{
    gmb_val_t d = md_doc(doc_json);
    const char* r = md_ret(gmb_md_to_text(d));
    gmb_val_release(d);
    return r;
}

const char* ofx_md_format(const char* doc_json)
{
    gmb_val_t d = md_doc(doc_json);
    const char* r = md_ret(gmb_md_format(d));
    gmb_val_release(d);
    return r;
}

/* ── testo → testo ────────────────────────────────────────────────────────── */
const char* ofx_md_validate(const char* text) { return md_ret(gmb_md_validate(text ? text : "")); }
const char* ofx_md_strip(const char* text)    { return md_ret(gmb_md_strip(text ? text : "")); }
