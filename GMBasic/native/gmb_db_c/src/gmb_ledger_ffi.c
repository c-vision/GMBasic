/* gmb_ledger_ffi.c — adattatori FFI per il namespace LEDGER.
 *
 * PERCHÉ. Le 17 funzioni LEDGER erano builtin; il motore è già C
 * (`gmb_db_ledger_*` in libgmb_db) e su IL/PCode i comandi passano da
 * `NativeLedger`. Qui le funzioni diventano FFI (`shared/include/ledger.inc`)
 * sulla STESSA dylib `libgmb_db` (§0bis/una istanza per processo), così comandi
 * e funzioni vedono lo stesso journal/cursore.
 *
 * PONTE. Le funzioni che rendono collezioni passano JSON testuale (il wrapper
 * BASIC fa JSON.PARSE); ADD/EDIT ricevono il dict dei postings come JSON e lo
 * convertono negli array C. Stringhe = buffer per-thread.
 */
#include "gmb_db.h"
#include "gmb_runtime.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#define GMB_LED_TLS __declspec(thread)
#else
#define GMB_LED_TLS __thread
#endif

static GMB_LED_TLS char* g_led_buf;
static GMB_LED_TLS size_t g_led_cap;

/* Copia una stringa malloc-ata nel buffer TLS e libera l'originale. */
static const char* led_ret(char* s)
{
    size_t n = s ? strlen(s) : 0;
    if (n + 1 > g_led_cap)
    {
        char* nb = (char*)realloc(g_led_buf, n + 1);
        if (!nb) { free(s); return "[]"; }
        g_led_buf = nb;
        g_led_cap = n + 1;
    }
    if (n) memcpy(g_led_buf, s, n);
    g_led_buf[n] = 0;
    free(s);
    return g_led_buf;
}

/* gmb_string_t (stringa runtime) → buffer TLS; libera la stringa runtime. */
static const char* led_ret_str(gmb_string_t s)
{
    char* copy = strdup(s.data ? s.data : "[]");
    gmb_string_free(&s);
    return led_ret(copy);
}

/* val (lista/oggetto) → JSON nel buffer TLS; rilascia il val. */
static const char* led_ret_val(gmb_val_t v)
{
    gmb_string_t js = gmb_val_to_json(v);
    gmb_val_release(v);
    return led_ret_str(js);
}

/* Postings JSON ({ "conto": importo, ... }) → due array C (accounts, amounts).
 * Ritorna il numero di voci (0 se JSON non valido). */
static int led_postings(const char* json, const char*** out_acc, double** out_amt)
{
    *out_acc = NULL;
    *out_amt = NULL;
    gmb_val_t v = gmb_json_parse(json ? json : "{}");
    gmb_dict_t d = gmb_val_as_dict(v);
    int n = (int)d.count;
    if (n <= 0) { gmb_val_release(v); return 0; }
    const char** acc = (const char**)calloc((size_t)n, sizeof(char*));
    double* amt = (double*)calloc((size_t)n, sizeof(double));
    if (!acc || !amt) { free(acc); free(amt); gmb_val_release(v); return 0; }
    for (int i = 0; i < n; i++)
    {
        acc[i] = d.items[i].key ? d.items[i].key : "";
        amt[i] = gmb_val_to_double(d.items[i].value);
    }
    *out_acc = acc;
    *out_amt = amt;
    gmb_val_release(v);
    return n;
}

/* ── apertura / transazioni ───────────────────────────────────────────────── */
int64_t ofx_ledger_open(const char* path)
{
    return (path && *path) ? gmb_db_ledger_open(path) : 0;
}

int64_t ofx_ledger_add(int64_t h, const char* date, const char* desc, const char* postings_json)
{
    const char** acc = NULL;
    double* amt = NULL;
    int n = led_postings(postings_json, &acc, &amt);
    if (n <= 0) return 0;
    int64_t id = gmb_db_ledger_add(h, date ? date : "", desc ? desc : "", acc, amt, n);
    free(acc);
    free(amt);
    return id;
}

int64_t ofx_ledger_edit(int64_t h, int64_t tx_id, const char* date, const char* desc,
                        const char* postings_json)
{
    const char** acc = NULL;
    double* amt = NULL;
    int n = led_postings(postings_json, &acc, &amt);
    if (n <= 0) return 0;
    int64_t id = gmb_db_ledger_edit(h, tx_id, date ? date : "", desc ? desc : "", acc, amt, n);
    free(acc);
    free(amt);
    return id;
}

int64_t ofx_ledger_validate(int64_t h) { return (int64_t)gmb_db_ledger_validate(h); }
int64_t ofx_ledger_count(int64_t h)    { return (int64_t)gmb_db_ledger_count(h); }
int64_t ofx_ledger_recno(int64_t h)    { return (int64_t)gmb_db_ledger_recno(h); }
int64_t ofx_ledger_eof(int64_t h)      { return (int64_t)gmb_db_ledger_eof(h); }
int64_t ofx_ledger_bof(int64_t h)      { return (int64_t)gmb_db_ledger_bof(h); }
int64_t ofx_ledger_found(int64_t h)    { return (int64_t)gmb_db_ledger_found(h); }

/* ── letture (JSON) ───────────────────────────────────────────────────────── */
const char* ofx_ledger_accounts(int64_t h, const char* root)
{
    return led_ret_str(gmb_db_ledger_accounts_str(h, root ? root : ""));
}

const char* ofx_ledger_balance(int64_t h, const char* query)
{
    return led_ret_str(gmb_db_ledger_balance_str(h, query ? query : ""));
}

const char* ofx_ledger_register(int64_t h, const char* query)
{
    return led_ret_str(gmb_db_ledger_register_str(h, query ? query : ""));
}

const char* ofx_ledger_get(int64_t h, int64_t tx_id)
{
    return led_ret_val(gmb_db_ledger_get_val(h, tx_id));
}

/* ── varianza / grafico / import ──────────────────────────────────────────── */
double ofx_ledger_variance(int64_t h, const char* account, const char* period)
{
    double v = 0.0;
    return gmb_db_ledger_variance(h, account ? account : "", period ? period : "", &v) == 0 ? v : 0.0;
}

int64_t ofx_ledger_plot(int64_t h, const char* query)
{
    char labels[64][GMB_DB_LEDGER_NAME];
    double amounts[64];
    int n = 0;
    int rc = gmb_db_ledger_plot(h, query ? query : "", labels, amounts, 64, &n);
    return (int64_t)(rc == 0 ? n : 0);
}

int64_t ofx_ledger_import(int64_t h, const char* csv, const char* mapping)
{
    return (int64_t)gmb_db_ledger_import(h, csv ? csv : "", mapping ? mapping : "");
}
