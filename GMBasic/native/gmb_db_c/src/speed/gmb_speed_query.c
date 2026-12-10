/* gmb_speed_query.c — motore di query SPEED (JSON) condiviso dai 3 backend C.
 *
 * Port 1:1 di PCodeProcessor.SpeedQuery.cs (SpeedExecuteSelect) e di IlRuntime.SpeedSelect:
 * opera DIRETTAMENTE sul formato JSON scritto da SPEED.PUT (gmb_dict_to_json) e letto da
 * SPEED.GET — MAI sul formato binario schema-based di Database_ExecuteQuery/QueryPlan.c
 * (che si aspetta un UDT a schema fisso e fallirebbe silenziosamente sui record JSON).
 *
 * Supporta: scan FROM, JOIN (nested-loop su ON alias.key = alias.field), WHERE, GROUP BY,
 * HAVING, proiezione con aggregati (COUNT/SUM/AVG/MIN/MAX), ORDER BY, `SELECT *`.
 * L'evaluator di espressioni è gmb_expr_eval_filter (gmb_runtime) con un get-callback che
 * risolve i nomi (qualificati "Alias.Campo" o nudi) contro la riga JSON.
 *
 * Interfaccia (piano JSON, array di stringhe — niente strutture annidate lato emitter):
 *   { "from":"Clienti", "join":"Ordini", "joinCond":"Clienti.ID = Ordini.ID_Cliente",
 *     "where":"", "having":"", "star":false,
 *     "groupBy":["Clienti.Nome"], "orderBy":["Clienti.Nome"],   // "~expr" = DESC
 *     "selE":["Clienti.Nome","SUM(Ordini.Importo)"], "selA":["NomeCliente","TotaleImporto"] }
 * Ritorna in *outJson un array JSON di oggetti {colonna: valore}.
 */
#include "gmb_db_internal.h"
#include "gmb_runtime.h"
#include "gmb_eval_scope.h"
#include <ctype.h>
#include <strings.h>

#define SQ_MAX_SEL 32

/* ── riga: gmb_dict_t con chiavi nude + qualificate "Alias.Campo" ── */
typedef struct {
    gmb_dict_t* rows;
    int n, cap;
} sq_rows_t;

static void sq_rows_init(sq_rows_t* r) { r->rows = NULL; r->n = 0; r->cap = 0; }
static void sq_rows_free(sq_rows_t* r) {
    int i;
    for (i = 0; i < r->n; i++) gmb_dict_free(&r->rows[i]);
    free(r->rows);
    r->rows = NULL; r->n = 0; r->cap = 0;
}
static gmb_dict_t* sq_rows_add(sq_rows_t* r) {
    if (r->n >= r->cap) {
        r->cap = r->cap ? r->cap * 2 : 16;
        r->rows = (gmb_dict_t*)realloc(r->rows, (size_t)r->cap * sizeof(gmb_dict_t));
    }
    memset(&r->rows[r->n], 0, sizeof(gmb_dict_t));
    return &r->rows[r->n++];
}

/* ── accesso case-insensitive a un dict ── */
static gmb_val_t sq_dget(gmb_dict_t d, const char* key) {
    size_t i;
    if (!key) return gmb_val_nil();
    for (i = 0; i < d.count; i++)
        if (d.items[i].key && strcasecmp(d.items[i].key, key) == 0) return d.items[i].value;
    return gmb_val_nil();
}
static const char* sq_str(gmb_val_t v) {
    if (v.kind == GMB_TYPE_STRING && v.v_string.data) return v.v_string.data;
    return "";
}
static double sq_num(gmb_val_t v) {
    switch (v.kind) {
        case GMB_TYPE_INT: return (double)v.v_int;
        case GMB_TYPE_DOUBLE: return v.v_double;
        case GMB_TYPE_BOOL: return v.v_bool ? 1.0 : 0.0;
        case GMB_TYPE_STRING: return v.v_string.data ? atof(v.v_string.data) : 0.0;
        default: return 0.0;
    }
}
static int sq_truthy(gmb_val_t v) {
    switch (v.kind) {
        case GMB_TYPE_NIL: return 0;
        case GMB_TYPE_BOOL: return v.v_bool;
        case GMB_TYPE_INT: return v.v_int != 0;
        case GMB_TYPE_DOUBLE: return v.v_double != 0.0;
        case GMB_TYPE_STRING: return v.v_string.data && v.v_string.data[0];
        default: return 1;
    }
}

/* ── get-callback per gmb_expr_eval_filter: risolve il nome nella riga ── */
static int sq_get(void* env, const char* name, gmb_val_t* out) {
    gmb_dict_t* d = (gmb_dict_t*)env;
    *out = sq_dget(*d, name);
    return GMB_EXPR_OK;
}

/* Ultimo errore di VALUTAZIONE di un predicato (valutatore assente o frammento non
 * compilabile). Prima l'espressione fallita diventava semplicemente FALSA e la query
 * restituiva 0 righe IN SILENZIO: su wasm32-wasi il valutatore non esiste (dlopen non
 * c'e') e OGNI `SPEED SELECT ... WHERE/HAVING` era vuota senza dirlo. La query ora
 * fallisce con l'errore vero (`gmb_db_last_error`). Vedi
 * `Bugs/(open) - Wasm-C99-Senza-Valutatore-Espressioni.md`. */
static char g_sq_eval_err[384];

static gmb_val_t sq_eval(const char* expr, gmb_dict_t* row) {
    gmb_val_t res = gmb_val_nil();
    if (!expr || !expr[0]) return res;
    int rc = gmb_eval_filter_env(expr, sq_get, NULL, row, NULL,
                                  NULL, NULL, NULL, NULL, &res);
    if (rc != 0)
    {
        /* Nessun valutatore a runtime (libgmb_eval non caricabile): l'espressione NON è
         * stata valutata. Non si restituisce nil in silenzio — il chiamante (SELECT) deve
         * fallire in modo esplicito invece di produrre righe con valori nulli. */
        if (!g_sq_eval_err[0])
            snprintf(g_sq_eval_err, sizeof g_sq_eval_err, "%s", gmb_eval_last_error());
        gmb_db_set_err(gmb_eval_last_error());
        return gmb_val_nil();
    }
    return res;
}

/* ── confronto stile SpeedCompare (case-insensitive su stringhe) ── */
static int sq_cmp(gmb_val_t a, gmb_val_t b) {
    if (a.kind == GMB_TYPE_NIL && b.kind == GMB_TYPE_NIL) return 0;
    if (a.kind == GMB_TYPE_NIL) return -1;
    if (b.kind == GMB_TYPE_NIL) return 1;
    if (a.kind == GMB_TYPE_STRING && b.kind == GMB_TYPE_STRING)
        return strcasecmp(sq_str(a), sq_str(b));
    return (sq_num(a) < sq_num(b)) ? -1 : (sq_num(a) > sq_num(b) ? 1 : 0);
}

/* Normalizza i campi STRING appena letti dal record: `STRING*N` è memorizzato
 * RIEMPITO (`"A       "`), mentre i letterali BASIC non lo sono. Il facade C#
 * trimma in lettura (SpeedRecordJson.Unwrap → TrimEnd), quindi la query C deve
 * fare lo stesso, altrimenti `WHERE T.Cat = "A"` non trova nulla. Il dict è
 * appena stato creato dal parser (nessuna condivisione): si può accorciare in
 * place, terminatore compreso. */
static void sq_trim_record(gmb_dict_t* d)
{
    size_t i;
    if (!d) return;
    for (i = 0; i < d->count; i++) {
        gmb_val_t* v = &d->items[i].value;
        size_t n;
        if (v->kind != GMB_TYPE_STRING || !v->v_string.data) continue;
        n = v->v_string.length;
        while (n > 0 && (v->v_string.data[n - 1] == ' ' || v->v_string.data[n - 1] == '\0')) n--;
        if (n == v->v_string.length) continue;
        v->v_string.data[n] = 0;
        v->v_string.length = n;
    }
}

/* Chiave di GROUP BY di una riga: stessi pezzi e stesso formato della vecchia
 * implementazione (stringhe così come sono, numeri "%.10g", separatore '|'), così
 * i gruppi restano identici — cambia solo il COSTO (una valutazione per riga invece
 * che una per coppia di righe). */
/* Chiave di gruppo ALLOCATA. Prima ogni valore era copiato in `char part[128]` e la
 * chiave intera in 512 byte: due valori distinti piu' lunghi di 127 caratteri finivano
 * nello STESSO gruppo (aggregati sbagliati, nessun errore). Ritorna NULL solo su OOM. */
static char* sq_group_key_alloc(const char* const* exprs, int n, gmb_dict_t* row)
{
    size_t cap = 64, len = 0;
    char* out = (char*)malloc(cap);
    int k;
    if (!out) return NULL;
    out[0] = 0;
    for (k = 0; k < n; k++) {
        gmb_val_t gv = sq_eval(exprs[k], row);
        char num[64];
        const char* part;
        size_t plen;
        if (gv.kind == GMB_TYPE_STRING) part = sq_str(gv);
        else { snprintf(num, sizeof(num), "%.10g", sq_num(gv)); part = num; }
        plen = strlen(part);
        if (len + plen + 2 > cap) {
            char* nb;
            while (len + plen + 2 > cap) cap *= 2;
            nb = (char*)realloc(out, cap);
            if (!nb) { free(out); return NULL; }
            out = nb;
        }
        if (k) out[len++] = '|';
        memcpy(out + len, part, plen);
        len += plen;
        out[len] = 0;
    }
    return out;
}

typedef struct { char* key; int idx; } sq_gkey;
typedef struct { int first; int start; int end; } sq_grange;

static int sq_gkey_cmp(const void* a, const void* b)
{
    const sq_gkey* x = (const sq_gkey*)a;
    const sq_gkey* y = (const sq_gkey*)b;
    int c = strcmp(x->key, y->key);
    if (c != 0) return c;
    return (x->idx < y->idx) ? -1 : (x->idx > y->idx ? 1 : 0);
}

static int sq_grange_cmp(const void* a, const void* b)
{
    const sq_grange* x = (const sq_grange*)a;
    const sq_grange* y = (const sq_grange*)b;
    return x->first - y->first;
}

/* ── scansione di una tabella: ogni record JSON → dict qualificato con alias ── */
static void sq_qualify(gmb_dict_t* d, const char* alias) {
    size_t i, n;
    char q[160];
    if (!alias || !alias[0]) return;
    /* Snapshot del numero di campi PRIMA di aggiungere le chiavi qualificate:
     * `gmb_dict_set` ALLUNGA `d->items`, quindi `i < d->count` continuava a vedere le
     * chiavi appena inserite e le ri-qualificava (`T.T.ID`, `T.T.T.ID`, …) finché il
     * buffer da 160 byte saturava. Costo per riga enorme (misurato: 16 s per 20.000
     * righe) e dizionari sporcati di chiavi inutili. */
    n = d->count;
    for (i = 0; i < n; i++) {
        if (!d->items[i].key) continue;
        snprintf(q, sizeof(q), "%s.%s", alias, d->items[i].key);
        gmb_dict_set(d, q, d->items[i].value);
    }
}
/* Legge TUTTE le righe della tabella.
 *
 * PERCHÉ NON USA IL CURSORE. Prima iterava con `Database_GoTop` +
 * `Database_GetCurrent` + `Database_Skip(tid, 1)`: ogni `Skip` ri-scandisce la tabella
 * per ritrovare la chiave corrente, quindi una SELECT costava O(N²).
 * Misurato su 20.000 righe: 32.228 ms con goTop+skip(1) contro 4,5 ms con
 * `Database_Scan` (stesso database, `gmb_db_speed_scan_json`) — ~7.000x.
 * `Database_Scan` è uno snapshot non distruttivo: non sposta il cursore dell'utente
 * (prima una SELECT lasciava il cursore a EOF). */
static void sq_scan(Database* db, int tableId, const char* alias, sq_rows_t* out) {
    DatabaseScan* scan;
    uint8_t* key = NULL;
    uint8_t* val = NULL;
    int klen = 0, vlen = 0;
    if (!db || tableId < 0) return;
    scan = Database_Scan(db, tableId);
    if (!scan) return;
    while (Database_ScanNext(scan, &key, &klen, &val, &vlen)) {
        if (val && vlen > 0) {
            char* js = (char*)malloc((size_t)vlen + 1);
            if (js) {
                gmb_dict_t* d;
                memcpy(js, val, (size_t)vlen); js[vlen] = 0;
                d = sq_rows_add(out);
                gmb_json_parse_to_dict(js, d);
                sq_trim_record(d);
                sq_qualify(d, alias);
                free(js);
            }
        }
        free(key); key = NULL;
        free(val); val = NULL;
    }
    Database_ScanDispose(scan);
}

/* ── JOIN: merge di due dict (left + right, chiavi già qualificate) ── */
static void sq_merge(gmb_dict_t* dst, gmb_dict_t* src) {
    size_t i;
    for (i = 0; i < src->count; i++) gmb_dict_set(dst, src->items[i].key, src->items[i].value);
}

/* Chiave di JOIN in forma canonica, con la STESSA semantica di `sq_cmp`:
 * stringhe case-insensitive, numeri per VALORE (non per testo), NIL distinto.
 * Serve a sostituire il nested-loop O(n*m) con un sort+binary-search O(m log m + n log m). */
static void sq_join_key(gmb_val_t v, char* out, int cap)
{
    if (!out || cap <= 0) return;
    switch (v.kind) {
        case GMB_TYPE_NIL: snprintf(out, (size_t)cap, "\x01nil"); break;
        case GMB_TYPE_STRING: {
            int i;
            snprintf(out, (size_t)cap, "s%s", sq_str(v));
            for (i = 0; out[i]; i++) out[i] = (char)tolower((unsigned char)out[i]);
            break;
        }
        case GMB_TYPE_BOOL: snprintf(out, (size_t)cap, "n%d", v.v_bool ? 1 : 0); break;
        default: snprintf(out, (size_t)cap, "n%.17g", sq_num(v)); break;
    }
}

typedef struct { char* key; int idx; } sq_jkey;

static int sq_jkey_cmp(const void* a, const void* b)
{
    const sq_jkey* x = (const sq_jkey*)a;
    const sq_jkey* y = (const sq_jkey*)b;
    return strcmp(x->key, y->key);
}

/* Scompone la condizione di JOIN "X = Y" in (expr lato FROM, campo lato JOIN) —
 * come DecomposeJoinConditionRuntime: vince il lato che porta il prefisso fromAlias. */
static void sq_decompose_join(const char* cond, const char* fromAlias, const char* joinAlias,
                              char* leftOut, int leftCap, char* rightOut, int rightCap) {
    const char* eq; const char* p; const char* start;
    char lhs[160] = "", rhs[160] = "";
    leftOut[0] = 0; rightOut[0] = 0;
    if (!cond) return;
    /* Condizione fra PARENTESI: `(A.x = B.y)`. Il compilatore BASIC conserva le
     * parentesi del sorgente (IlProgramCompiler.CleanQueryExprText), mentre l'emitter
     * C le toglie: senza questo trim il lato sinistro restava "(Clienti.ID", l'eval
     * falliva e il JOIN non produceva righe (o le produceva senza filtro). */
    while (*cond && isspace((unsigned char)*cond)) cond++;
    if (*cond == '(') {
        size_t cl = strlen(cond);
        if (cl > 1 && cond[cl - 1] == ')') {
            static __thread char tmpCond[512];
            size_t n = cl - 2;
            if (n >= sizeof(tmpCond)) n = sizeof(tmpCond) - 1;
            memcpy(tmpCond, cond + 1, n);
            tmpCond[n] = 0;
            cond = tmpCond;
        }
    }
    eq = strchr(cond, '=');
    if (!eq) { snprintf(leftOut, leftCap, "%s", cond); return; }
    /* lato sinistro: trim */
    start = cond; while (start < eq && isspace((unsigned char)*start)) start++;
    p = eq; while (p > start && isspace((unsigned char)p[-1])) p--;
    { int n = (int)(p - start); if (n > 159) n = 159; memcpy(lhs, start, (size_t)n); lhs[n] = 0; }
    /* lato destro: trim */
    start = eq + 1; while (*start && isspace((unsigned char)*start)) start++;
    p = start + strlen(start); while (p > start && isspace((unsigned char)p[-1])) p--;
    { int n = (int)(p - start); if (n > 159) n = 159; memcpy(rhs, start, (size_t)n); rhs[n] = 0; }
    {
        char lpre[80], rpre[80];
        snprintf(lpre, sizeof(lpre), "%s.", fromAlias ? fromAlias : "");
        snprintf(rpre, sizeof(rpre), "%s.", joinAlias ? joinAlias : "");
        if (strncasecmp(lhs, lpre, strlen(lpre)) == 0) {
            snprintf(leftOut, leftCap, "%s", lhs);
            { const char* dot = strrchr(rhs, '.'); snprintf(rightOut, rightCap, "%s", dot ? dot + 1 : rhs); }
        } else if (strncasecmp(rhs, lpre, strlen(lpre)) == 0) {
            snprintf(leftOut, leftCap, "%s", rhs);
            { const char* dot = strrchr(lhs, '.'); snprintf(rightOut, rightCap, "%s", dot ? dot + 1 : lhs); }
        } else {
            snprintf(leftOut, leftCap, "%s", lhs);
            { const char* dot = strrchr(rhs, '.'); snprintf(rightOut, rightCap, "%s", dot ? dot + 1 : rhs); }
        }
    }
}

/* ── aggregati: riconosce FUNC(inner) come proiezione aggregata ── */
static int sq_detect_agg(const char* expr, char* funcOut, int funcCap, char* innerOut, int innerCap) {
    static const char* F[] = { "COUNT", "SUM", "AVG", "MIN", "MAX" };
    const char* lp; const char* nameStart; const char* nameEnd;
    size_t i, fl, nl;
    if (!expr) return 0;
    while (*expr && isspace((unsigned char)*expr)) expr++;
    /* Nome funzione = identificatore immediatamente prima di '(' (dopo l'ultimo '.'):
     * accetta anche la qualifica namespace (`MATH.Sum(...)` → "Sum"). */
    lp = strchr(expr, '(');
    if (!lp) return 0;
    nameEnd = lp;
    nameStart = nameEnd;
    while (nameStart > expr && (isalnum((unsigned char)nameStart[-1]) || nameStart[-1] == '_')) nameStart--;
    nl = (size_t)(nameEnd - nameStart);
    for (i = 0; i < sizeof(F) / sizeof(F[0]); i++) {
        fl = strlen(F[i]);
        if (nl == fl && strncasecmp(nameStart, F[i], fl) == 0) {
            const char* inner = lp + 1;
            size_t il = strlen(inner);
            while (il > 0 && (inner[il - 1] == ')' || isspace((unsigned char)inner[il - 1]))) il--;
            snprintf(funcOut, funcCap, "%s", F[i]);
            if (il > (size_t)(innerCap - 1)) il = (size_t)(innerCap - 1);
            memcpy(innerOut, inner, il); innerOut[il] = 0;
            return 1;
        }
    }
    return 0;
}
static gmb_val_t sq_aggregate(const char* func, gmb_dict_t* group, int groupN, const char* inner) {
    int i, cnt = 0, hasBest = 0;
    int isMin = (strcasecmp(func, "MIN") == 0);
    int isMax = (strcasecmp(func, "MAX") == 0);
    double acc = 0.0;
    gmb_val_t best = gmb_val_nil();
    if (strcasecmp(func, "COUNT") == 0 && (!inner || !inner[0] || strcmp(inner, "*") == 0))
        return gmb_make_val_double((double)groupN);
    for (i = 0; i < groupN; i++) {
        gmb_val_t v = sq_eval(inner, &group[i]);
        if (v.kind == GMB_TYPE_NIL) continue;
        if (isMin || isMax) {
            /* MIN/MAX usano `sq_cmp` (numerico per numeri, lessicografico per stringhe):
             * prima confrontavano solo come numeri e `MIN(T.Nome)` rendeva 0. */
            if (!hasBest || (isMin ? sq_cmp(v, best) < 0 : sq_cmp(v, best) > 0)) {
                best = v;
                hasBest = 1;
            }
            cnt++;
            continue;
        }
        acc += sq_num(v);
        cnt++;
    }
    if (strcasecmp(func, "SUM") == 0) return gmb_make_val_double(acc);
    /* COUNT(expr): conta i valori NON nil (semantica SQL); prima cadeva nel ramo
     * finale e restituiva NIL per qualunque argomento diverso da `*`. */
    if (strcasecmp(func, "COUNT") == 0) return gmb_make_val_double((double)cnt);
    if (strcasecmp(func, "AVG") == 0) return gmb_make_val_double(cnt > 0 ? acc / cnt : 0.0);
    if (isMin || isMax) return hasBest ? best : gmb_val_nil();
    return gmb_val_nil();
}

/* nome colonna di default da un'espressione: ultimo segmento dopo '.' */
static void sq_display_name(const char* expr, char* out, int cap) {
    const char* dot;
    if (!expr || !expr[0]) { snprintf(out, cap, "expr"); return; }
    dot = strrchr(expr, '.');
    snprintf(out, cap, "%s", dot ? dot + 1 : expr);
}

/* ── ORDER BY: qsort con chiavi PRECALCOLATE (decorate-sort-undecorate) ──
 * Prima era un insertion sort che valutava le espressioni A OGNI CONFRONTO:
 * O(n²) confronti e O(n² log n) valutazioni del motore di espressioni (20.000
 * righe = minuti). Ora ogni riga valuta le chiavi UNA volta (O(n·k)) e il
 * confronto legge solo i valori cache; l'indice originale fa da tie-break, così
 * l'ordinamento resta STABILE come prima (output identico a parità di chiavi). */
typedef struct { gmb_val_t* keys; int idx; } sq_sort_ent;

static const char** sq_sort_exprs;
static const int* sq_sort_descs;
static int sq_sort_n;

static int sq_sort_cmp(const void* a, const void* b)
{
    const sq_sort_ent* x = (const sq_sort_ent*)a;
    const sq_sort_ent* y = (const sq_sort_ent*)b;
    int i;
    for (i = 0; i < sq_sort_n; i++) {
        int c = sq_cmp(x->keys[i], y->keys[i]);
        if (c != 0) return sq_sort_descs[i] ? -c : c;
    }
    return (x->idx < y->idx) ? -1 : (x->idx > y->idx ? 1 : 0);
}

static void sq_sort_rows(sq_rows_t* rows, const char** exprs, const int* descs, int n)
{
    sq_sort_ent* ent;
    gmb_dict_t* copy;
    int i, k;
    if (!rows || rows->n < 2 || n <= 0) return;
    ent = (sq_sort_ent*)calloc((size_t)rows->n, sizeof(sq_sort_ent));
    if (!ent) return;
    for (i = 0; i < rows->n; i++) {
        ent[i].keys = (gmb_val_t*)calloc((size_t)n, sizeof(gmb_val_t));
        ent[i].idx = i;
        if (!ent[i].keys) { int t; for (t = 0; t <= i; t++) free(ent[t].keys); free(ent); return; }
        for (k = 0; k < n; k++) ent[i].keys[k] = sq_eval(exprs[k], &rows->rows[i]);
    }
    sq_sort_exprs = exprs; sq_sort_descs = descs; sq_sort_n = n;
    qsort(ent, (size_t)rows->n, sizeof(sq_sort_ent), sq_sort_cmp);
    copy = (gmb_dict_t*)calloc((size_t)rows->n, sizeof(gmb_dict_t));
    if (copy) {
        for (i = 0; i < rows->n; i++) copy[i] = rows->rows[ent[i].idx];
        for (i = 0; i < rows->n; i++) rows->rows[i] = copy[i];
        free(copy);
    }
    for (i = 0; i < rows->n; i++) free(ent[i].keys);
    free(ent);
}

/* ── Pianificatore: uguaglianza su campo indicizzato ────────────────────────
 * Riconosce il predicato `[Alias.]Campo = <letterale>` (stringa fra virgolette o
 * numero) e, se la tabella ha un indice secondario su quel campo, legge SOLO le
 * entry di quel valore (`Database_ScanRange` sul prefisso) invece di scansionare
 * tutta la tabella. Il WHERE viene comunque riapplicato dopo: se il predicato è
 * più complesso (AND/OR, altri operatori) la funzione rinuncia e si torna allo
 * scan completo. Senza questo, un indice non veniva usato MAI dalle query. */

static int sq_is_ident_start(int c) { return isalpha(c) || c == '_'; }
static int sq_is_ident(int c) { return isalnum(c) || c == '_'; }

/* where = `[alias.]campo <op> valore` → 1 se riconosciuto. `opOut` riceve
 * '=' '>' 'g'(>=) '<' 'l'(<=). `aliasOut` vuoto se il campo non era qualificato. */
static int sq_parse_pred(const char* where, char* aliasOut, int aliasCap,
                         char* fieldOut, int fieldCap, char* opOut,
                         char* valOut, int valCap)
{
    const char* p = where;
    int n;
    if (aliasOut && aliasCap) aliasOut[0] = 0;
    if (fieldOut && fieldCap) fieldOut[0] = 0;
    if (valOut && valCap) valOut[0] = 0;
    if (opOut) *opOut = 0;
    if (!where || !fieldOut || !valOut) return 0;
    while (*p == ' ' || *p == '\t') p++;
    if (!sq_is_ident_start((unsigned char)*p)) return 0;
    n = 0;
    while (sq_is_ident((unsigned char)*p)) {
        if (n + 1 < (aliasOut ? aliasCap : 0)) { aliasOut[n] = *p; n++; }
        p++;
    }
    if (aliasOut) aliasOut[n < aliasCap ? n : aliasCap - 1] = 0;
    if (*p == '.') {
        char alias[64];
        snprintf(alias, sizeof(alias), "%s", aliasOut ? aliasOut : "");
        p++;
        if (!sq_is_ident_start((unsigned char)*p)) return 0;
        n = 0;
        while (sq_is_ident((unsigned char)*p)) {
            if (n + 1 < fieldCap) fieldOut[n] = *p, n++;
            p++;
        }
        fieldOut[n] = 0;
        if (aliasOut) snprintf(aliasOut, (size_t)aliasCap, "%s", alias);
    } else {
        snprintf(fieldOut, (size_t)fieldCap, "%s", aliasOut ? aliasOut : "");
        if (aliasOut) aliasOut[0] = 0;
    }
    while (*p == ' ' || *p == '\t') p++;
    if (p[0] == '>' && p[1] == '=') { if (opOut) *opOut = 'g'; p += 2; }
    else if (p[0] == '<' && p[1] == '=') { if (opOut) *opOut = 'l'; p += 2; }
    else if (p[0] == '>') { if (opOut) *opOut = '>'; p += 1; }
    else if (p[0] == '<') { if (opOut) *opOut = '<'; p += 1; }
    else if (p[0] == '=') { if (opOut) *opOut = '='; p += 1; }
    else return 0;
    while (*p == ' ' || *p == '\t') p++;
    n = 0;
    if (*p == '"' || *p == '\'') {
        char q = *p++;
        while (*p && *p != q) {
            char c = *p++;
            if (c == '\\' && *p) c = *p++;
            if (n + 1 < valCap) valOut[n++] = c;
        }
        if (*p != q) return 0;
        p++;
    } else {
        while (*p && *p != ' ' && *p != '\t' && *p != ')' && *p != '(') {
            if (n + 1 < valCap) valOut[n++] = *p;
            p++;
        }
    }
    valOut[n < valCap ? n : valCap - 1] = 0;
    while (*p == ' ' || *p == '\t') p++;
    if (*p) return 0;   /* AND/OR/altro: predicato non elementare */
    return fieldOut[0] && valOut[0];
}

/* Copia il termine `idx` di una congiunzione `A AND B AND C` in `out` (rispettando
 * virgolette e parentesi). Ritorna 1 se il termine esiste. */
static int sq_and_term(const char* where, int idx, char* out, int cap)
{
    const char* p = where;
    int term = 0, depth = 0, n = 0;
    char quote = 0;
    if (!where || !out || cap <= 0) return 0;
    out[0] = 0;
    while (*p) {
        if (quote) {
            if (*p == '\\' && p[1]) { if (term == idx && n + 1 < cap) out[n++] = *p; p++; if (term == idx && n + 1 < cap) out[n++] = *p; p++; continue; }
            if (*p == quote) quote = 0;
            if (term == idx && n + 1 < cap) out[n++] = *p;
            p++;
            continue;
        }
        if (*p == '"' || *p == '\'') { quote = *p; if (term == idx && n + 1 < cap) out[n++] = *p; p++; continue; }
        if (*p == '(') { depth++; if (term == idx && n + 1 < cap) out[n++] = *p; p++; continue; }
        if (*p == ')') { if (depth > 0) depth--; if (term == idx && n + 1 < cap) out[n++] = *p; p++; continue; }
        if (depth == 0 && (p == where || p[-1] == ' ' || p[-1] == ')') &&
            strncasecmp(p, "AND", 3) == 0 && (p[3] == ' ' || p[3] == 0)) {
            if (term == idx) break;          /* fine del termine cercato */
            term++;
            p += 3;
            while (*p == ' ') p++;
            continue;
        }
        if (term == idx && n + 1 < cap) out[n++] = *p;
        p++;
    }
    out[n < cap ? n : cap - 1] = 0;
    /* trim */
    {
        int a = 0, b = (int)strlen(out);
        while (a < b && (out[a] == ' ' || out[a] == '\t')) a++;
        while (b > a && (out[b - 1] == ' ' || out[b - 1] == '\t')) b--;
        memmove(out, out + a, (size_t)(b - a));
        out[b - a] = 0;
    }
    return term == idx && out[0] != 0;
}

/* Scan della tabella usando l'indice sul campo del predicato.
 * Ritorna 1 se l'indice è stato usato (con almeno una riga), 0 per lo scan completo.
 *
 * Selezione: fra i termini della congiunzione AND si preferisce un'UGUAGLIANZA su campo
 * indicizzato, poi un RANGE. La chiave d'indice porta un TAG (numerico sortable / testo)
 * e i due range sono disgiunti: si provano entrambi, così non serve conoscere il tipo
 * del campo dal manifesto (su VM/C e PCode i tipi non sono affidabili). Il WHERE
 * completo viene comunque riapplicato, quindi il risultato resta quello dello scan. */
static int sq_scan_indexed(Database* db, int tableId, const char* alias,
                           const char* where, sq_rows_t* out)
{
    char field[64], val[256];
    char op = 0;
    int idxId = -1, tag;
    if (!db || !where || !where[0]) return 0;

    /* 1) scelta del termine: prima le uguaglianze, poi i range */
    {
        int rank;
        for (rank = 0; rank < 2 && idxId < 0; rank++) {
            char term[512];
            int t;
            for (t = 0; sq_and_term(where, t, term, (int)sizeof(term)); t++) {
                char qa[64], fl[64], vl[256], o2 = 0;
                if (!sq_parse_pred(term, qa, (int)sizeof(qa), fl, (int)sizeof(fl),
                                   &o2, vl, (int)sizeof(vl)))
                    continue;
                if (qa[0] && strcasecmp(qa, alias) != 0) continue;
                if (rank == 0 && o2 != '=') continue;
                if (rank == 1 && o2 == '=') continue;
                if (Database_FindSecondaryIndexField(db, tableId, fl, NULL, 0, &idxId) < 0) {
                    idxId = -1;
                    continue;
                }
                snprintf(field, sizeof(field), "%s", fl);
                snprintf(val, sizeof(val), "%s", vl);
                op = o2;
                break;
            }
        }
        if (idxId < 0) return 0;
    }

    /* 2) si prova l'encoding numerico e poi quello testuale */
    for (tag = 1; tag <= 2; tag++) {
        uint8_t *kb = NULL, *start = NULL, *end = NULL, *k = NULL, *v = NULL;
        int kbl = 0, sl = 0, el = 0, kl = 0, vl = 0;
        DatabaseScan* sc;
        if (!Database_IndexKeyBytes(val, (int)strlen(val), tag, &kb, &kbl)) continue;
        if (!Database_IndexRange(kb, kbl, op, &start, &sl, &end, &el)) { free(kb); continue; }
        free(kb);
        sc = Database_ScanRange(db, idxId, start, sl, end, el);
        free(start);
        free(end);
        if (!sc) continue;
        while (Database_ScanNext(sc, &k, &kl, &v, &vl)) {
            if (v && vl > 0) {
                uint8_t* rec = NULL;
                int rlen = 0;
                if (Database_Get(db, tableId, v, vl, &rec, &rlen) && rec && rlen > 0) {
                    char* js = (char*)malloc((size_t)rlen + 1);
                    if (js) {
                        gmb_dict_t* d;
                        memcpy(js, rec, (size_t)rlen);
                        js[rlen] = 0;
                        d = sq_rows_add(out);
                        gmb_json_parse_to_dict(js, d);
                        sq_trim_record(d);
                        sq_qualify(d, alias);
                        free(js);
                    }
                }
                free(rec);
            }
            free(k); free(v);
            k = NULL; v = NULL;
        }
        Database_ScanDispose(sc);
        if (out->n > 0) return 1;
    }
    /* Nessuna riga: si RIPETE con lo scan completo (un encoding diverso da quello
     * indicizzato costa prestazioni, mai righe mancanti). */
    return 0;
}

int gmb_db_speed_select(int64_t h, const char* planJson, gmb_string_t* outJson)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    Database* db;
    gmb_dict_t plan;
    /* Clausole e alias puntano DIRETTAMENTE al piano JSON (vive fino a
     * gmb_dict_free(&plan)): prima venivano copiati in buffer da 64/256 byte e una
     * WHERE piu' lunga di 255 caratteri veniva TRONCATA — le condizioni in coda
     * sparivano (righe in piu') o la clausola tagliata a meta' letterale non
     * valutava piu' nulla (righe mancanti). */
    const char *fromAlias, *joinAlias, *joinCond, *where, *having;
    char joinLeft[160], joinRight[64];
    int fromTable, joinTable, star;
    const char* selE[SQ_MAX_SEL]; const char* selA[SQ_MAX_SEL]; int nSel = 0;
    const char* groupBy[SQ_MAX_SEL]; int nGroup = 0;
    const char* orderE[SQ_MAX_SEL]; int orderD[SQ_MAX_SEL]; int nOrder = 0;
    sq_rows_t rows, joined, result;
    int i, j, hasAgg = 0;
    char aggFunc[SQ_MAX_SEL][16]; char aggInner[SQ_MAX_SEL][128]; int isAgg[SQ_MAX_SEL];
    gmb_val_t vSelE, vSelA, vGroup, vOrder;

    if (outJson) *outJson = gmb_string_alloc("");
    if (!hh || !hh->u.speed.db || !planJson) return GMB_DB_ERR;
    db = hh->u.speed.db;
    g_sq_eval_err[0] = 0;   /* l'errore di valutazione è PER QUESTA query */

    memset(&plan, 0, sizeof(plan));
    gmb_json_parse_to_dict(planJson, &plan);

    fromAlias = sq_str(sq_dget(plan, "from"));
    joinAlias = sq_str(sq_dget(plan, "join"));
    joinCond = sq_str(sq_dget(plan, "joinCond"));
    where = sq_str(sq_dget(plan, "where"));
    having = sq_str(sq_dget(plan, "having"));
    star = sq_truthy(sq_dget(plan, "star"));

    fromTable = gmb_db_speed_table_by_alias(fromAlias);
    /* La risoluzione dell'alias può aver COMMUTATO il database corrente (alias che
     * appartiene a un ALTRO database): l'handle va riletto DOPO. Prima, con due
     * database aperti, `SELECT ... FROM TA` leggeva la tabella omonima dell'ULTIMO
     * aperto (due DB con una tabella "T": conteggi scambiati). */
    h = gmb_db_current_speed();
    hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) { gmb_dict_free(&plan); return GMB_DB_ERR; }
    db = hh->u.speed.db;
    joinTable = joinAlias[0] ? gmb_db_speed_table_by_alias(joinAlias) : -1;
    if (fromTable < 0) fromTable = gmb_db_speed_curtable(h);
    if (fromTable < 0) { gmb_dict_free(&plan); return GMB_DB_ERR; }

    vSelE = sq_dget(plan, "selE"); vSelA = sq_dget(plan, "selA");
    vGroup = sq_dget(plan, "groupBy"); vOrder = sq_dget(plan, "orderBy");
    {
        gmb_list_t le = gmb_val_as_list(vSelE), la = gmb_val_as_list(vSelA);
        int ne = (int)gmb_list_count(le), na = (int)gmb_list_count(la);
        for (i = 0; i < ne && nSel < SQ_MAX_SEL; i++) {
            const char* e = sq_str(gmb_list_get(le, i));
            selE[nSel] = e;
            selA[nSel] = (i < na) ? sq_str(gmb_list_get(la, i)) : "";
            nSel++;
        }
    }
    {
        gmb_list_t lg = gmb_val_as_list(vGroup);
        int ng = (int)gmb_list_count(lg);
        for (i = 0; i < ng && nGroup < SQ_MAX_SEL; i++) groupBy[nGroup++] = sq_str(gmb_list_get(lg, i));
    }
    {
        gmb_list_t lo = gmb_val_as_list(vOrder);
        int no = (int)gmb_list_count(lo);
        for (i = 0; i < no && nOrder < SQ_MAX_SEL; i++) {
            const char* e = sq_str(gmb_list_get(lo, i));
            if (e[0] == '~') { orderD[nOrder] = 1; orderE[nOrder] = e + 1; }
            else { orderD[nOrder] = 0; orderE[nOrder] = e; }
            nOrder++;
        }
    }

    for (i = 0; i < nSel; i++) {
        char fn[16], in[128];
        isAgg[i] = sq_detect_agg(selE[i], fn, (int)sizeof(fn), in, (int)sizeof(in));
        if (isAgg[i]) { snprintf(aggFunc[i], sizeof(aggFunc[i]), "%s", fn); snprintf(aggInner[i], sizeof(aggInner[i]), "%s", in); hasAgg = 1; }
    }

    sq_rows_init(&rows); sq_rows_init(&joined); sq_rows_init(&result);
    /* Piano: se il WHERE è un'uguaglianza su un campo INDICIZZATO si legge solo
     * quel valore; altrimenti (o con JOIN) scansione completa. */
    if (joinAlias[0] || !sq_scan_indexed(db, fromTable, fromAlias, where, &rows))
        sq_scan(db, fromTable, fromAlias, &rows);

    if (joinAlias[0] && joinTable >= 0) {
        sq_rows_t right;
        sq_rows_init(&right);
        sq_scan(db, joinTable, joinAlias, &right);
        sq_decompose_join(joinCond, fromAlias, joinAlias, joinLeft, (int)sizeof(joinLeft), joinRight, (int)sizeof(joinRight));
        /* JOIN ordinato: si indicizza il lato DESTRO per chiave (testo canonico) e si
         * cerca in binario per ogni riga sinistra — O(m log m + n log m) invece del
         * nested-loop O(n*m). Stessa semantica di `sq_cmp` (stringhe case-insensitive,
         * numeri per valore). */
        if (right.n > 0) {
            sq_jkey* keys = (sq_jkey*)calloc((size_t)right.n, sizeof(sq_jkey));
            if (keys) {
                for (j = 0; j < right.n; j++) {
                    char kb[256];
                    sq_join_key(sq_dget(right.rows[j], joinRight), kb, (int)sizeof(kb));
                    keys[j].key = strdup(kb);
                    keys[j].idx = j;
                }
                qsort(keys, (size_t)right.n, sizeof(sq_jkey), sq_jkey_cmp);
                for (i = 0; i < rows.n; i++) {
                    char lkb[256];
                    int lo = 0, hi = right.n;
                    gmb_val_t lk = sq_eval(joinLeft, &rows.rows[i]);
                    sq_join_key(lk, lkb, (int)sizeof(lkb));
                    while (lo < hi) {
                        int mid = lo + (hi - lo) / 2;
                        if (strcmp(keys[mid].key, lkb) < 0) lo = mid + 1;
                        else hi = mid;
                    }
                    for (j = lo; j < right.n && keys[j].key && strcmp(keys[j].key, lkb) == 0; j++) {
                        if (sq_cmp(lk, sq_dget(right.rows[keys[j].idx], joinRight)) != 0) continue;
                        {
                            gmb_dict_t* m = sq_rows_add(&joined);
                            sq_merge(m, &rows.rows[i]);
                            sq_merge(m, &right.rows[keys[j].idx]);
                        }
                    }
                }
                for (j = 0; j < right.n; j++) free(keys[j].key);
                free(keys);
            }
        }
        sq_rows_free(&right);
    } else {
        for (i = 0; i < rows.n; i++) {
            gmb_dict_t* m = sq_rows_add(&joined);
            sq_merge(m, &rows.rows[i]);
        }
    }

    /* WHERE */
    if (where[0]) {
        int w = 0;
        for (i = 0; i < joined.n; i++)
            if (sq_truthy(sq_eval(where, &joined.rows[i]))) joined.rows[w++] = joined.rows[i];
        joined.n = w;
    }

    if (nGroup > 0 || hasAgg) {
        /* GROUP BY in O(n log n): una chiave per riga, ordinamento, run contigui.
         * Prima era O(n²) (per ogni gruppo si ri-scansionavano tutte le righe
         * successive, ricalcolando le chiavi): 20.000 righe unite = 12 s. */
        sq_gkey* gk = (sq_gkey*)calloc((size_t)(joined.n > 0 ? joined.n : 1), sizeof(sq_gkey));
        sq_grange* gr = (sq_grange*)calloc((size_t)(joined.n > 0 ? joined.n : 1), sizeof(sq_grange));
        int nGr = 0;
        if (gk && gr) {
            int t;
            for (t = 0; t < joined.n; t++) {
                gk[t].key = sq_group_key_alloc(groupBy, nGroup, &joined.rows[t]);
                if (!gk[t].key) gk[t].key = strdup("");
                gk[t].idx = t;
            }
            qsort(gk, (size_t)joined.n, sizeof(sq_gkey), sq_gkey_cmp);
            for (t = 0; t < joined.n; ) {
                int u = t + 1;
                while (u < joined.n && gk[u].key && gk[t].key && strcmp(gk[u].key, gk[t].key) == 0) u++;
                gr[nGr].first = gk[t].idx;   /* dentro il run gli idx sono crescenti */
                gr[nGr].start = t;
                gr[nGr].end = u;
                nGr++;
                t = u;
            }
            qsort(gr, (size_t)nGr, sizeof(sq_grange), sq_grange_cmp);  /* ordine di prima occorrenza */
            for (t = 0; t < nGr; t++) {
                sq_rows_t grp;
                gmb_dict_t* outRow;
                int kk;
                sq_rows_init(&grp);
                for (kk = gr[t].start; kk < gr[t].end; kk++)
                    sq_merge(sq_rows_add(&grp), &joined.rows[gk[kk].idx]);
                outRow = sq_rows_add(&result);
                for (kk = 0; kk < nSel; kk++) {
                    char name[160];
                    if (selA[kk] && selA[kk][0]) snprintf(name, sizeof(name), "%s", selA[kk]);
                    else sq_display_name(selE[kk], name, (int)sizeof(name));
                    if (isAgg[kk]) gmb_dict_set(outRow, name, sq_aggregate(aggFunc[kk], grp.rows, grp.n, aggInner[kk]));
                    else if (grp.n > 0) gmb_dict_set(outRow, name, sq_eval(selE[kk], &grp.rows[0]));
                }
                sq_rows_free(&grp);
            }
        }
        if (gk) { int t; for (t = 0; t < joined.n; t++) free(gk[t].key); free(gk); }
        free(gr);
        /* HAVING */
        if (having[0]) {
            int w = 0;
            for (i = 0; i < result.n; i++)
                if (sq_truthy(sq_eval(having, &result.rows[i]))) result.rows[w++] = result.rows[i];
            result.n = w;
        }
    } else {
        /* Ramo NON aggregato: l'ordinamento va fatto sul dict COMPLETO (chiavi nude
         * + qualificate) PRIMA della proiezione — `ORDER BY T.Nome` sui dict
         * proiettati valeva nil e l'ordine restava quello di scansione. */
        if (nOrder > 0) sq_sort_rows(&joined, orderE, orderD, nOrder);
        if (star || nSel == 0) {
            for (i = 0; i < joined.n; i++) {
                gmb_dict_t* outRow = sq_rows_add(&result);
                for (j = 0; (size_t)j < joined.rows[i].count; j++) {
                    const char* k = joined.rows[i].items[j].key;
                    if (strchr(k, '.')) continue; /* salta le chiavi qualificate */
                    gmb_dict_set(outRow, k, joined.rows[i].items[j].value);
                }
            }
        } else {
            for (i = 0; i < joined.n; i++) {
                gmb_dict_t* outRow = sq_rows_add(&result);
                for (j = 0; j < nSel; j++) {
                    char name[160];
                    if (selA[j] && selA[j][0]) snprintf(name, sizeof(name), "%s", selA[j]);
                    else sq_display_name(selE[j], name, (int)sizeof(name));
                    gmb_dict_set(outRow, name, sq_eval(selE[j], &joined.rows[i]));
                }
            }
        }
    }

    /* ORDER BY degli AGGREGATI: si ordina il risultato (le espressioni qui sono gli
     * alias del SELECT, es. `ORDER BY TotaleImporto`). */
    if ((nGroup > 0 || hasAgg) && nOrder > 0)
        sq_sort_rows(&result, orderE, orderD, nOrder);

    /* serializza array JSON di oggetti */
    if (outJson) {
        char* buf = NULL; size_t cap = 0, pos = 0;
        buf = (char*)malloc(64); cap = 64;
        if (buf) {
            buf[pos++] = '['; buf[pos] = 0;
            for (i = 0; i < result.n; i++) {
                if (i) {
                    if (pos + 2 > cap) { cap = (pos + 2) * 2; buf = (char*)realloc(buf, cap); }
                    buf[pos++] = ',';
                }
                gmb_json_append_dict(&result.rows[i], &buf, &cap, &pos);
            }
            if (pos + 2 > cap) { cap = (pos + 2) * 2; buf = (char*)realloc(buf, cap); }
            buf[pos++] = ']'; buf[pos] = 0;
            *outJson = gmb_string_alloc(buf);
            free(buf);
        }
    }

    sq_rows_free(&rows); sq_rows_free(&joined); sq_rows_free(&result);
    gmb_dict_free(&plan);
    /* Una clausola NON valutata non è "zero righe": è un errore. Si restituisce l'esito
     * vero, così ogni chiamante (VM/C, C99Native, wasm) lo può dire all'utente invece di
     * mostrare una query vuota che sembra corretta. */
    if (g_sq_eval_err[0]) { gmb_db_set_err(g_sq_eval_err); return GMB_DB_ERR; }
    return GMB_DB_OK;
}
