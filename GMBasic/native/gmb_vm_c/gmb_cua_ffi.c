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
#include "gmb_compress.h"   /* ARCHIVE: ZIP/UNZIP store-format (gmb_compress.c) */
#include "gmb_grep.h"       /* GREP: motore di ricerca (gmb_grep.c) */

#include <stdio.h>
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

/* Copia una stringa C (non gmb_string_t) nel buffer TLS. Non libera la sorgente. */
static const char* cua_ret_cstr(const char* src)
{
    size_t n = src ? strlen(src) : 0;
    if (n + 1 > g_cua_cap)
    {
        char* b = (char*)realloc(g_cua_buf, n + 1);
        if (!b) return "";
        g_cua_buf = b;
        g_cua_cap = n + 1;
    }
    if (n) memcpy(g_cua_buf, src, n);
    g_cua_buf[n] = '\0';
    return g_cua_buf;
}

/* Copia nel TLS e libera la stringa malloc'ed del runtime (char* di gmb_*). */
static const char* cua_ret_owned(char* p)
{
    const char* r = cua_ret_cstr(p ? p : "");
    free(p);
    return r;
}

/* ---- BRAINS: grafo del cervello (gmb_secondbrain.c) ------------------------
 * `gmb_graph_query_multi`, `gmb_graph_brain_query`, `gmb_graph_active_name` sono
 * esportati da libgmb_bsp. Le funzioni sono di sola lettura (caricano il grafo JSON
 * del brain): nessuno stato condiviso, nessun comando da allineare. */
const char* ofx_brains_query_multi(const char* query, const char* brains)
{
    return cua_ret_owned(gmb_graph_query_multi(query ? query : "", brains ? brains : ""));
}
const char* ofx_brains_query(const char* brain, const char* op, const char* a1, const char* a2)
{
    if (!brain || !*brain) return "Error: BRAINS richiede il nome del cervello";
    return cua_ret_owned(gmb_graph_brain_query(brain, op ? op : "", a1, a2, 0));
}
double ofx_brains_is_valid(const char* brain)
{
    if (!brain || !*brain) return 0.0;
    char* r = gmb_graph_brain_query(brain, "ISVALID", NULL, NULL, 0);
    double v = r ? atof(r) : 0.0;
    free(r);
    return v;
}

/* ---- azioni (DOUBLE: 0 ok / -1 errore) ---- */
double ofx_computer_click(double x, double y)        { return gmb_cua_computer_click(x, y); }
double ofx_computer_double_click(double x, double y) { return gmb_cua_computer_double_click(x, y); }
double ofx_computer_move(double x, double y)         { return gmb_cua_computer_move(x, y); }
double ofx_computer_type(const char* text)           { return gmb_cua_computer_type(text ? text : ""); }
double ofx_computer_key(const char* keys)            { return gmb_cua_computer_key(keys ? keys : ""); }
double ofx_computer_hotkey(const char* combo)        { return gmb_cua_computer_hotkey(combo ? combo : ""); }

/* ---- BROWSER (21 funzioni, tutte STRING dalla superficie: parità del builtin) ----
 * I parametri numerici/booleani sono dichiarati STRING nella superficie storica: qui si
 * convertono con le stesse regole dei backend (atoi; truthy = non vuoto e non "0"/"false"). */
static int cua_ieq(const char* a, const char* b)
{
    while (*a && *b) {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a - 'A' + 'a') : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b - 'A' + 'a') : *b;
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == 0 && *b == 0;
}
static int cua_arg_bool(const char* s)
{
    if (!s || !*s) return 0;
    if (strcmp(s, "0") == 0) return 0;
    if (cua_ieq(s, "false") || cua_ieq(s, "no")) return 0;
    return 1;
}

const char* ofx_browser_navigate(const char* url)                 { return cua_ret_str(gmb_cua_browser_navigate(url ? url : "")); }
const char* ofx_browser_snapshot(void)                           { return cua_ret_str(gmb_cua_browser_snapshot()); }
const char* ofx_browser_click(const char* selector)              { return cua_ret_str(gmb_cua_browser_click(selector ? selector : "")); }
const char* ofx_browser_fill(const char* selector, const char* value)
{
    return cua_ret_str(gmb_cua_browser_fill(selector ? selector : "", value ? value : ""));
}
const char* ofx_browser_evaluate(const char* expr)               { return cua_ret_str(gmb_cua_browser_evaluate(expr ? expr : "")); }
const char* ofx_browser_start(const char* engine, const char* port, const char* profile)
{
    return cua_ret_str(gmb_cua_browser_start(engine && *engine ? engine : "auto",
                                             port ? atoi(port) : 0, profile ? profile : ""));
}
const char* ofx_browser_access_tree(void)                        { return cua_ret_str(gmb_cua_browser_access_tree()); }
const char* ofx_browser_screenshot(const char* path)             { return cua_ret_str(gmb_cua_browser_screenshot(path ? path : "")); }
const char* ofx_browser_get_cookies(void)                        { return cua_ret_str(gmb_cua_browser_get_cookies()); }
const char* ofx_browser_set_cookie(const char* name, const char* value, const char* url)
{
    return cua_ret_str(gmb_cua_browser_set_cookie(name ? name : "", value ? value : "", url ? url : ""));
}
const char* ofx_browser_clear_cookies(void)                      { return cua_ret_str(gmb_cua_browser_clear_cookies()); }
const char* ofx_browser_set_header(const char* name, const char* value)
{
    return cua_ret_str(gmb_cua_browser_set_header(name ? name : "", value ? value : ""));
}
const char* ofx_browser_set_user_agent(const char* ua)           { return cua_ret_str(gmb_cua_browser_set_user_agent(ua ? ua : "")); }
const char* ofx_browser_human_click(const char* selector)        { return cua_ret_str(gmb_cua_browser_human_click(selector ? selector : "")); }
const char* ofx_browser_human_fill(const char* selector, const char* value)
{
    return cua_ret_str(gmb_cua_browser_human_fill(selector ? selector : "", value ? value : ""));
}
const char* ofx_browser_human_scroll(const char* dy)             { return cua_ret_str(gmb_cua_browser_human_scroll(dy ? atoi(dy) : 0)); }
const char* ofx_browser_observe(const char* preset)              { return cua_ret_str(gmb_cua_browser_observe(preset ? preset : "")); }
const char* ofx_browser_find(const char* text, const char* regex)
{
    return cua_ret_str(gmb_cua_browser_find(text ? text : "", cua_arg_bool(regex)));
}
const char* ofx_browser_netlog(const char* clear)                { return cua_ret_str(gmb_cua_browser_netlog(cua_arg_bool(clear))); }
const char* ofx_browser_console(const char* clear)               { return cua_ret_str(gmb_cua_browser_console(cua_arg_bool(clear))); }
const char* ofx_browser_auth(const char* op, const char* name)
{
    return cua_ret_str(gmb_cua_browser_auth(op ? op : "", name ? name : ""));
}

/* ---- GREP: motore C gmb_grep.c (count_path / matches_arr / files_arr) ----
 * MATCHES/FILES ritornano ARRAY OF STRING (ABI C99: gmb_string_t* __out + canale
 * stringa). Il wrapper BASIC chiede il numero di elementi e poi ognuno: la ricerca è
 * memorizzata in una cache per-thread keyed su (kind,pattern,path), così n+1 chiamate
 * non rieseguono la scansione n volte. */
typedef struct { gmb_string_t* a; gmb_int_t n; char* key; } cua_grep_cache_t;
static GMB_CUA_TLS cua_grep_cache_t g_grep;

static void cua_grep_clear(void)
{
    if (g_grep.a)
    {
        for (gmb_int_t i = 0; i < g_grep.n; i++)
            if (g_grep.a[i].data) free(g_grep.a[i].data);
        free(g_grep.a);
    }
    free(g_grep.key);
    g_grep.a = NULL;
    g_grep.n = 0;
    g_grep.key = NULL;
}

static gmb_string_t* cua_grep_cached(const char* pattern, const char* path, int kind, gmb_int_t* n)
{
    char key[8192];
    snprintf(key, sizeof(key), "%d|%s|%s", kind, pattern ? pattern : "", path ? path : "");
    if (g_grep.key && strcmp(g_grep.key, key) == 0) { *n = g_grep.n; return g_grep.a; }
    cua_grep_clear();
    g_grep.a = (kind == 1)
        ? gmb_grep_files_arr(pattern ? pattern : "", path ? path : "", &g_grep.n)
        : gmb_grep_matches_arr(pattern ? pattern : "", path ? path : "", &g_grep.n);
    g_grep.key = strdup(key);
    *n = g_grep.n;
    return g_grep.a;
}

int64_t ofx_grep_count(const char* pattern, const char* path)
{
    return (int64_t)gmb_grep_count_path(pattern ? pattern : "", path ? path : "");
}
int64_t ofx_grep_matches_n(const char* pattern, const char* path)
{
    gmb_int_t n = 0;
    cua_grep_cached(pattern, path, 0, &n);
    return (int64_t)n;
}
const char* ofx_grep_matches_i(const char* pattern, const char* path, int64_t idx)
{
    gmb_int_t n = 0;
    gmb_string_t* a = cua_grep_cached(pattern, path, 0, &n);
    if (!a || idx < 0 || idx >= n) return "";
    return cua_ret_cstr(a[idx].data ? a[idx].data : "");
}
int64_t ofx_grep_files_n(const char* pattern, const char* path)
{
    gmb_int_t n = 0;
    cua_grep_cached(pattern, path, 1, &n);
    return (int64_t)n;
}
const char* ofx_grep_files_i(const char* pattern, const char* path, int64_t idx)
{
    gmb_int_t n = 0;
    gmb_string_t* a = cua_grep_cached(pattern, path, 1, &n);
    if (!a || idx < 0 || idx >= n) return "";
    return cua_ret_cstr(a[idx].data ? a[idx].data : "");
}

/* ---- ARCHIVE (ZIP/UNZIP): motore C gmb_compress.c, gia' in libgmb_bsp ----
 * `gmb_zip_files_semicolon` accetta la lista di sorgenti separata da ';' (stessa forma
 * della superficie storica). Convenzione C: 0 = OK, -1 = errore; la superficie BASIC
 * ritorna BIT (-1 = TRUE), come il builtin e come la versione managed. */
double ofx_archive_zip(const char* sources, const char* dest)
{
    return gmb_zip_files_semicolon(sources ? sources : "", dest ? dest : "") == 0 ? -1.0 : 0.0;
}
double ofx_archive_unzip(const char* archive, const char* dir)
{
    return gmb_unzip_files(archive ? archive : "", dir ? dir : "") == 0 ? -1.0 : 0.0;
}

/* ---- TOOL / AGENT (motore canonico = C: gmb_cua_runtime.c) ---- */
const char* ofx_tool_search(const char* query)
{
    return cua_ret_str(gmb_cua_tool_search(query ? query : ""));
}
double ofx_tool_register(const char* name, const char* description)
{
    return (double)gmb_cua_tool_register(name ? name : "", description ? description : "", "native");
}
const char* ofx_agent_run(const char* goal, double max_steps)
{
    return cua_ret_str(gmb_cua_agent_run(goal ? goal : "", (int)max_steps));
}

/* ---- COMPUTER: cattura e registrazione (STRING: JSON o percorso) ---- */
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
