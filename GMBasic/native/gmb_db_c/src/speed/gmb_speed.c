/* FILE: gmb_speed.c — ABI gmb_db_speed_* delega a Database (port 1:1) */
#include "gmb_db_internal.h"
#include "gmb_runtime.h"
#include <ctype.h>
#include <stdlib.h>

/* forward declarations for filter functions (defined below) */
static int  speed_filter_pass(int64_t h, int tableId);
static void speed_filter_advance(int64_t h, int tableId, int direction);

/* Chiusura all'USCITA del processo: un programma che finisce senza
 * `SPEED CLOSE DATABASES` non chiamava mai Database_Dispose e il manifest restava
 * all'ultimo salvataggio (RowCount stantio: 3 righe reali, 1 dichiarata). */
static void gmb_speed_atexit_close(void)
{
    (void)gmb_db_speed_close_all();
}
static int g_speed_atexit_ok = 0;

int64_t gmb_db_speed_open(const char* dir)
{
    int64_t h;
    gmb_handle_t* hh;
    if (!dir) {
        gmb_db_set_err("null speed path");
        return -1;
    }
    if (!g_speed_atexit_ok) { atexit(gmb_speed_atexit_close); g_speed_atexit_ok = 1; }
    h = gmb_db_alloc(GMB_H_SPEED);
    if (h < 0) return -1;
    hh = &g_handles[h];
    hh->u.speed.db = Database_Open(dir);
    if (!hh->u.speed.db) {
        hh->kind = GMB_H_FREE;
        gmb_db_set_err("cannot open speed db");
        return -1;
    }
    /* L'area APERTA diventa quella CORRENTE (stesso fix dei rami DBF/ISAM/LEDGER):
     * senza, gmb_db_current_speed() restava sull'handle precedente e ogni chiamata
     * diretta (C99Native) lavorava su un'area inesistente. */
    gmb_db_set_current_speed(h);
    return h;
}

/* Chiude TUTTI i database SPEED aperti (e salva il manifest di ognuno via
 * Database_Dispose). `SPEED CLOSE DATABASES` chiudeva solo l'area CORRENTE: con due
 * database aperti il primo restava aperto e il suo manifest non veniva mai salvato
 * (RowCount/indici persi alla chiusura). Parità IL: IlRuntime.SpeedCloseAll. */
int gmb_db_speed_close_all(void)
{
    int i, n = 0;
    for (i = 1; i < GMB_DB_MAX_HANDLES; i++) {
        if (g_handles[i].kind != GMB_H_SPEED) continue;
        if (gmb_db_speed_close(i) == GMB_DB_OK) n++;
    }
    gmb_db_set_current_speed(0);
    return n;
}

int gmb_db_speed_close(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh) return GMB_DB_ERR;
    if (hh->u.speed.filter) { free(hh->u.speed.filter); hh->u.speed.filter = NULL; }
    if (hh->u.speed.db) {
        Database_Dispose(hh->u.speed.db);
        hh->u.speed.db = NULL;
    }
    hh->kind = GMB_H_FREE;
    return GMB_DB_OK;
}

/* Decodifica un double "sortable" (8 byte, big-endian order-preserving). Ritorna 1
 * solo se i byte sono un encoding CANONICO (re-encode identico): così una chiave di
 * testo lunga 8 byte non viene scambiata per un double. */
static int spd_decode_sortable(const uint8_t* b, int len, double* out)
{
    uint64_t u = 0;
    int64_t bits;
    double d;
    uint8_t chk[8];
    int i;
    if (!b || len != 8 || !out) return 0;
    for (i = 0; i < 8; i++) u = (u << 8) | (uint64_t)b[i];
    bits = (int64_t)u;
    if (bits < 0) bits ^= INT64_MIN;
    else bits = ~bits;
    memcpy(&d, &bits, sizeof(d));
    gmb_speed_sortable_double_bytes(d, chk);
    if (memcmp(chk, b, 8) != 0) return 0;
    *out = d;
    return 1;
}

/* Testo numerico CANONICO (identico a ciò che produce "%g"): evita di convertire
 * chiavi come "007" o "5.0", che non sono la stessa entità di 7 / 5. */
static int spd_parse_canonical_number(const uint8_t* b, int len, double* out)
{
    char txt[64], chk[64];
    char* endp = NULL;
    double d;
    int n;
    if (!b || len <= 0 || len >= (int)sizeof(txt) || !out) return 0;
    memcpy(txt, b, (size_t)len);
    txt[len] = 0;
    d = strtod(txt, &endp);
    if (endp == txt || !endp || *endp != 0) return 0;
    n = snprintf(chk, sizeof(chk), "%g", d);
    if (n != len || memcmp(chk, txt, (size_t)len) != 0) return 0;
    *out = d;
    return 1;
}

int gmb_db_speed_set(int64_t h, int table_id, const void* key, int klen, const void* val, int vlen)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db || !key || klen < 0 || vlen < 0) return GMB_DB_ERR;
    /* CHIAVE UNICA fra le gambe: numerico = double sortable a 8 byte (memcmp-ordering,
     * dimensione fissa), testo = UTF-8. Un database scritto da una gamba con l'encoding
     * storico (testo `%g`) viene MIGRATO pigramente: se esiste il record equivalente
     * nell'altro encoding, lo si elimina prima di scrivere (un solo record per entità,
     * indici e conteggi aggiornati da Database_Delete). */
    if (Database_IsMainDataTable(hh->u.speed.db, table_id) && klen > 0) {
        double dv;
        if (spd_decode_sortable((const uint8_t*)key, klen, &dv)) {
            char txt[64];
            int tl = snprintf(txt, sizeof(txt), "%g", dv);
            if (tl > 0 && Database_Get(hh->u.speed.db, table_id, (const uint8_t*)txt, tl, NULL, NULL))
                Database_Delete(hh->u.speed.db, table_id, (const uint8_t*)txt, tl);
        } else if (spd_parse_canonical_number((const uint8_t*)key, klen, &dv)) {
            uint8_t sb[8];
            gmb_speed_sortable_double_bytes(dv, sb);
            if (Database_Get(hh->u.speed.db, table_id, sb, 8, NULL, NULL))
                Database_Delete(hh->u.speed.db, table_id, sb, 8);
        }
    }
    if (Database_Set(hh->u.speed.db, table_id, (const uint8_t*)key, klen,
                     (const uint8_t*)val, vlen) != GMB_DB_OK) {
        gmb_db_set_err("speed set failed");
        return GMB_DB_ERR;
    }
    return GMB_DB_OK;
}

int gmb_db_speed_get(int64_t h, int table_id, const void* key, int klen, void* val, int* vlen)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    uint8_t* got = NULL;
    int glen = 0;
    if (!hh || !hh->u.speed.db || !key || !vlen) return GMB_DB_ERR;
    if (!Database_Get(hh->u.speed.db, table_id, (const uint8_t*)key, klen, &got, &glen))
        return GMB_DB_NOTFOUND;
    if (val && *vlen >= glen && glen > 0)
        memcpy(val, got, (size_t)glen);
    *vlen = glen;
    free(got);
    return GMB_DB_OK;
}

int gmb_db_speed_delete(int64_t h, int table_id, const void* key, int klen)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    uint8_t* got = NULL;
    int glen = 0;
    if (!hh || !hh->u.speed.db || !key) return GMB_DB_ERR;
    if (!Database_Get(hh->u.speed.db, table_id, (const uint8_t*)key, klen, &got, &glen))
        return GMB_DB_NOTFOUND;
    free(got);
    if (Database_Delete(hh->u.speed.db, table_id, (const uint8_t*)key, klen) != GMB_DB_OK)
        return GMB_DB_ERR;
    return GMB_DB_OK;
}

int gmb_db_speed_compact(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    if (Database_CompactAll(hh->u.speed.db) < 0) return GMB_DB_ERR;
    return GMB_DB_OK;
}


/* --- FASE 3: ABI SPEED estesa (parita' con i syscall C#) --- */

/* ── SPEED SET RELATION: registry figlio->padre (la chiave del padre = key di seek
 * del figlio). Sync su navigazione del padre. ── */
#define GMB_SPEED_MAX_RELATIONS 16
static struct { int64_t child; int64_t parent; int childTable; int parentTable; char keyExpr[128]; } g_speed_relations[GMB_SPEED_MAX_RELATIONS];
static int g_speed_relations_n = 0;

/* ── Tabella alias -> tableId (popolato da SPEED USE/SELECT). ── */
#define GMB_SPEED_MAX_ALIAS 32
/* Alias di TABELLA → (database, tableId). Il tableId è LOCALE al database: con due
 * database aperti `Clienti` (id 1 in MioDb) e una tabella di AltroDb con lo stesso id
 * sono cose diverse. Tenere anche l'handle del database fa sì che risolvere un alias
 * riporti il motore sul database a cui l'alias appartiene (prima ogni comando usava
 * l'ULTIMO database aperto e `EOF`/`GET`/`SKIP` leggevano la tabella sbagliata). */
static struct { char alias[64]; int tableId; int64_t db; } g_speed_table_alias[GMB_SPEED_MAX_ALIAS];
static int g_speed_table_alias_n = 0;

int gmb_db_speed_register_table_alias(const char* alias, int tableId)
{
    int i;
    int64_t db = gmb_db_current_speed();
    if (!alias || !*alias) return GMB_DB_ERR;
    for (i = 0; i < g_speed_table_alias_n; i++) {
        if (strcasecmp(g_speed_table_alias[i].alias, alias) == 0) {
            g_speed_table_alias[i].tableId = tableId;
            g_speed_table_alias[i].db = db;
            return GMB_DB_OK;
        }
    }
    if (g_speed_table_alias_n >= GMB_SPEED_MAX_ALIAS) return GMB_DB_ERR;
    snprintf(g_speed_table_alias[g_speed_table_alias_n].alias, 64, "%s", alias);
    g_speed_table_alias[g_speed_table_alias_n].tableId = tableId;
    g_speed_table_alias[g_speed_table_alias_n].db = db;
    g_speed_table_alias_n++;
    return GMB_DB_OK;
}

void gmb_db_speed_make_current(int64_t h)
{
    if (h > 0) gmb_db_set_current_speed(h);
}

/* ── Alias di DATABASE (SPEED OPEN … ALIAS <x>) ──────────────────────────────
 * Il motore ha UN handle "corrente": con due database aperti (`MioDb` + `AltroDb`)
 * ogni comando finiva sull'ultimo aperto, ignorando `FROM <dbAlias>` di SPEED USE.
 * Qui si registra alias→handle all'OPEN e lo si applica all'USE. */
#define GMB_SPEED_MAX_DBS 16
static struct { char alias[64]; int64_t h; } g_speed_db_alias[GMB_SPEED_MAX_DBS];
static int g_speed_db_alias_n = 0;

void gmb_db_speed_register_db_alias(const char* alias, int64_t h)
{
    int i;
    if (!alias || !*alias || h <= 0) return;
    for (i = 0; i < g_speed_db_alias_n; i++) {
        if (strcasecmp(g_speed_db_alias[i].alias, alias) == 0) { g_speed_db_alias[i].h = h; return; }
    }
    if (g_speed_db_alias_n >= GMB_SPEED_MAX_DBS) return;
    snprintf(g_speed_db_alias[g_speed_db_alias_n].alias, 64, "%s", alias);
    g_speed_db_alias[g_speed_db_alias_n].h = h;
    g_speed_db_alias_n++;
}

int64_t gmb_db_speed_db_by_alias(const char* alias)
{
    int i;
    if (!alias || !*alias) return -1;
    for (i = 0; i < g_speed_db_alias_n; i++)
        if (strcasecmp(g_speed_db_alias[i].alias, alias) == 0) return g_speed_db_alias[i].h;
    return -1;
}

int gmb_db_speed_table_by_alias(const char* alias)
{
    int i;
    if (!alias) return -1;
    for (i = 0; i < g_speed_table_alias_n; i++) {
        if (strcasecmp(g_speed_table_alias[i].alias, alias) != 0) continue;
        /* La tabella appartiene a UN database: riporta il motore su quello. */
        if (g_speed_table_alias[i].db > 0 && g_speed_table_alias[i].db != gmb_db_current_speed())
            gmb_db_set_current_speed(g_speed_table_alias[i].db);
        return g_speed_table_alias[i].tableId;
    }
    return -1;
}

/* Handle del database dell'alias, DOPO aver risolto l'alias (che commuta il database
 * corrente). Serve alle chiamate del tipo `op(alias_handle(a), table_by_alias(a))`: le due
 * funzioni sono idempotenti, quindi l'ordine di valutazione degli argomenti (non
 * specificato in C) non cambia il risultato. Prima si emetteva
 * `op(gmb_db_current_speed(), table_by_alias(a))` e l'handle veniva letto PRIMA della
 * commutazione, lasciando il comando sul database sbagliato. */
int64_t gmb_db_speed_alias_handle(const char* alias)
{
    (void)gmb_db_speed_table_by_alias(alias);
    return gmb_db_current_speed();
}

/* Getter per il valutatore: risolve il nome (nudo o "Alias.Campo") nel record JSON
 * del padre. Stessa tolleranza del motore di query (case-insensitive, alias ignorato). */
static int spd_rel_get(void* env, const char* name, gmb_val_t* out)
{
    gmb_dict_t* d = (gmb_dict_t*)env;
    size_t i;
    const char* dot;
    if (out) *out = gmb_val_nil();
    if (!d || !name || !out) return 0;
    for (i = 0; i < d->count; i++)
        if (d->items[i].key && strcasecmp(d->items[i].key, name) == 0) { *out = d->items[i].value; return 0; }
    dot = strrchr(name, '.');
    if (dot && dot[1]) {
        for (i = 0; i < d->count; i++)
            if (d->items[i].key && strcasecmp(d->items[i].key, dot + 1) == 0) { *out = d->items[i].value; return 0; }
    }
    return 0;
}

/* Valuta `expr` sul record JSON del padre. Ritorna 1 e il valore in *out. */
static int spd_eval_relation_value(const uint8_t* rec, int recLen, const char* expr, gmb_val_t* out)
{
    char stackbuf[4096];
    char* js;
    gmb_dict_t d;
    int ok = 0;
    char exprBuf[256];
    if (out) *out = gmb_val_nil();
    if (!rec || recLen <= 0 || !expr || !expr[0] || !out) return 0;
    /* `TO "Campo"` (letterale): il testo dell'espressione è `"Campo"`, che il
     * valutatore tratterebbe come STRINGA costante. Si usa il contenuto come nome. */
    {
        size_t L = strlen(expr);
        if (L >= 2 && (expr[0] == '"' || expr[0] == '\'') && expr[L - 1] == expr[0]) {
            snprintf(exprBuf, sizeof(exprBuf), "%.*s", (int)(L - 2), expr + 1);
            expr = exprBuf;
        }
    }
    js = (recLen + 1 <= (int)sizeof(stackbuf)) ? stackbuf : (char*)malloc((size_t)recLen + 1);
    if (!js) return 0;
    memcpy(js, rec, (size_t)recLen);
    js[recLen] = 0;
    memset(&d, 0, sizeof(d));
    gmb_json_parse_to_dict(js, &d);
    if (gmb_eval_filter_env(expr, spd_rel_get, NULL, &d, NULL, NULL, NULL, NULL, NULL, out) == 0)
        ok = (out->kind != GMB_TYPE_NIL);
    gmb_dict_free(&d);
    if (js != stackbuf) free(js);
    return ok;
}

/* Cerca il figlio per VALORE della chiave provando ENTRAMBI gli encoding: TESTO
 * (`%g`/stringa — è quello che scrive la PUT di C99Native) e, se non trova, il
 * double "sortable" a 8 byte (IL/PCode/VM/C per i campi numerici). */
static int spd_seek_relation_value(Database* db, int tableId, const gmb_val_t* v)
{
    if (!db || !v || v->kind == GMB_TYPE_NIL) return 0;
    if (v->kind == GMB_TYPE_STRING && v->v_string.data) {
        int n = (int)v->v_string.length;
        if (n > 0 && Database_Seek(db, tableId, (const uint8_t*)v->v_string.data, n, NULL)) return 1;
        return 0;
    }
    if (v->kind == GMB_TYPE_BOOL) {
        const char* t = v->v_bool ? "1" : "0";
        return Database_Seek(db, tableId, (const uint8_t*)t, 1, NULL) ? 1 : 0;
    }
    {
        char txt[64];
        int n = snprintf(txt, sizeof(txt), "%g", gmb_val_to_double(*v));
        uint8_t b[8];
        if (n > 0 && Database_Seek(db, tableId, (const uint8_t*)txt, n, NULL)) return 1;
        gmb_speed_sortable_double_bytes(gmb_val_to_double(*v), b);
        return Database_Seek(db, tableId, b, 8, NULL) ? 1 : 0;
    }
}

int gmb_db_speed_set_relation_table(int64_t h, int parentTable, int childTable, const char* keyExpr)
{
    int i;
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (h <= 0 || !hh) return GMB_DB_ERR;
    /* childTable < 0 = RIMOZIONE (`SET RELATION ON <padre>` senza INTO/TO): si tolgono
     * le relazioni uscenti da quel padre. Prima si AGGIUNGEVA una relazione con
     * childTable = -1 e quella vera restava attiva (la rimozione non funzionava). */
    if (childTable < 0) {
        for (i = 0; i < g_speed_relations_n; ) {
            if (g_speed_relations[i].child == h && g_speed_relations[i].parentTable == parentTable) {
                if (i < g_speed_relations_n - 1)
                    g_speed_relations[i] = g_speed_relations[g_speed_relations_n - 1];
                g_speed_relations_n--;
                continue;
            }
            i++;
        }
        return GMB_DB_OK;
    }
    for (i = 0; i < g_speed_relations_n; i++) {
        if (g_speed_relations[i].child == h && g_speed_relations[i].parentTable == parentTable) {
            g_speed_relations[i].childTable = childTable;
            snprintf(g_speed_relations[i].keyExpr, sizeof(g_speed_relations[i].keyExpr), "%s",
                     keyExpr ? keyExpr : "");
            return GMB_DB_OK;
        }
    }
    if (g_speed_relations_n >= GMB_SPEED_MAX_RELATIONS) return GMB_DB_ERR;
    g_speed_relations[g_speed_relations_n].child = h;
    g_speed_relations[g_speed_relations_n].parent = h;
    g_speed_relations[g_speed_relations_n].childTable = childTable;
    g_speed_relations[g_speed_relations_n].parentTable = parentTable;
    snprintf(g_speed_relations[g_speed_relations_n].keyExpr, sizeof(g_speed_relations[0].keyExpr), "%s",
             keyExpr ? keyExpr : "");
    g_speed_relations_n++;
    return GMB_DB_OK;
}

/* ── VISTE SPEED (materializzate) ────────────────────────────────────────────
 * `SPEED CREATE VIEW <nome> OF <Tipo> AS SELECT ...` crea una tabella FISICA nel
 * database e la riempie eseguendo la query sul motore di query C
 * (`gmb_db_speed_select`): stesso risultato su tutte e quattro le gambe.
 *
 * Prima era un registro nome→tabella sorgente senza alcun popolamento (e
 * `refresh_view` un no-op che rispondeva "OK"): la vista esisteva solo come nome,
 * `SPEED USE <vista>` leggeva una tabella vuota e `REFRESH VIEW` non aggiornava
 * nulla. La definizione della query resta in memoria per processo (è un concetto
 * del programma BASIC: il motore salva la tabella, non la SELECT).
 *
 * Colonne della vista: inferite dalla PRIMA riga del risultato (`Double` per i
 * numeri, `Bit` per i booleani, `String*200` per il testo); senza righe si usano
 * i nomi di `selA` del piano come colonne String*200.
 * ------------------------------------------------------------------------- */
#define GMB_SPEED_MAX_VIEWS 32
typedef struct {
    char name[64];
    int tableId;
    char* plan;      /* piano JSON del motore di query (malloc) */
} SpeedViewSlot;

static SpeedViewSlot g_speed_views[GMB_SPEED_MAX_VIEWS];
static int g_speed_views_n = 0;

static SpeedViewSlot* speed_view_find(const char* name)
{
    int i;
    if (!name || !*name) return NULL;
    for (i = 0; i < g_speed_views_n; i++)
        if (strcasecmp(g_speed_views[i].name, name) == 0) return &g_speed_views[i];
    return NULL;
}

/* Nomi delle colonne da `selA` del piano (vista senza righe). */
static int speed_view_plan_columns(const char* plan, const char* names[], int max)
{
    int n = 0;
    const char* p;
    if (!plan) return 0;
    p = strstr(plan, "\"selA\":[");
    if (!p) return 0;
    p += strlen("\"selA\":[");
    while (*p && *p != ']' && n < max) {
        static __thread char buf[GMB_SPEED_MAX_VIEWS][64];
        int i = 0;
        if (*p == '"') {
            p++;
            while (*p && *p != '"' && i < 63) {
                buf[n][i++] = *p++;
            }
            buf[n][i] = 0;
            if (*p == '"') p++;
            if (i > 0) names[n++] = buf[n];
        } else p++;
        while (*p && *p != ',' && *p != ']') p++;
        if (*p == ',') p++;
    }
    return n;
}

/* Riempie la tabella della vista con le righe del risultato JSON. */
static int speed_view_fill(Database* db, int tableId, gmb_list_t list)
{
    gmb_int_t n = gmb_list_count(list), i;
    int written = 0;
    for (i = 0; i < n; i++) {
        gmb_val_t rv = gmb_list_get(list, i);
        gmb_dict_t rd;
        gmb_string_t json;
        uint8_t keybuf[256];
        int klen = 0;
        if (rv.kind != GMB_TYPE_OBJECT) continue;
        rd = gmb_val_as_dict(rv);
        if (rd.count == 0) continue;
        /* Chiave = PRIMO campo della riga (convenzione SPEED, come i record). */
        {
            gmb_val_t kv = rd.items[0].value;
            if (kv.kind == GMB_TYPE_INT || kv.kind == GMB_TYPE_DOUBLE) {
                gmb_speed_sortable_double_bytes(gmb_val_to_double(kv), keybuf);
                klen = 8;
            } else {
                gmb_string_t t = gmb_val_to_text(kv);
                if (t.data && t.length > 0) {
                    klen = (int)(t.length < sizeof(keybuf) ? t.length : sizeof(keybuf));
                    memcpy(keybuf, t.data, (size_t)klen);
                }
                gmb_string_free(&t);
            }
        }
        if (klen <= 0) continue;
        json = gmb_val_to_json(rv);
        if (json.data && json.length > 0 &&
            Database_Set(db, tableId, keybuf, klen, (const uint8_t*)json.data, (int)json.length) == GMB_DB_OK)
            written++;
        gmb_string_free(&json);
    }
    return written;
}

/* Ricrea (drop + create + fill) la tabella della vista dal piano salvato. */
static int speed_view_materialize(int64_t h, SpeedViewSlot* v)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    Database* db;
    gmb_string_t out = {0};
    gmb_val_t arr, first;
    gmb_list_t rows;
    gmb_int_t n;
    const char* names[64];
    const char* types[64];
    int lens[64];
    static char nameBuf[64][64];
    static char typeBuf[64][16];
    int nf = 0, tid;
    if (!hh || !hh->u.speed.db || !v || !v->plan) return GMB_DB_ERR;
    db = hh->u.speed.db;

    /* 1. la tabella fisica precedente (se c'è) va rimossa: la vista si ricalcola. */
    Database_DropTableInternal(db, v->name);
    v->tableId = 0;

    /* 2. esegue la query sul motore di query C. */
    if (gmb_db_speed_select(h, v->plan, &out) != GMB_DB_OK) { gmb_string_free(&out); return GMB_DB_ERR; }
    arr = gmb_json_parse(out.data ? out.data : "[]");
    rows = gmb_val_as_list(arr);
    n = gmb_list_count(rows);

    /* 3. colonne: dalla PRIMA riga (tipi reali), altrimenti dai nomi di selA. */
    first = n > 0 ? gmb_list_get(rows, 0) : gmb_val_nil();
    if (first.kind == GMB_TYPE_OBJECT) {
        gmb_dict_t d0 = gmb_val_as_dict(first);
        size_t k;
        for (k = 0; k < d0.count && nf < 64; k++) {
            gmb_val_t cv = d0.items[k].value;
            snprintf(nameBuf[nf], sizeof(nameBuf[nf]), "%s", d0.items[k].key ? d0.items[k].key : "");
            if (!nameBuf[nf][0]) continue;
            snprintf(typeBuf[nf], sizeof(typeBuf[nf]), "%s",
                     (cv.kind == GMB_TYPE_INT || cv.kind == GMB_TYPE_DOUBLE) ? "Double"
                     : (cv.kind == GMB_TYPE_BOOL) ? "Bit" : "String");
            lens[nf] = (cv.kind == GMB_TYPE_STRING) ? 200 : (cv.kind == GMB_TYPE_BOOL ? 2 : 8);
            names[nf] = nameBuf[nf];
            types[nf] = typeBuf[nf];
            nf++;
        }
    }
    if (nf == 0) {
        static char planCols[GMB_SPEED_MAX_VIEWS][64];
        const char* colNames[GMB_SPEED_MAX_VIEWS];
        int nc = speed_view_plan_columns(v->plan, colNames, GMB_SPEED_MAX_VIEWS), i;
        for (i = 0; i < nc && nf < 64; i++) {
            snprintf(planCols[nf], sizeof(planCols[nf]), "%s", colNames[i]);
            snprintf(typeBuf[nf], sizeof(typeBuf[nf]), "String");
            lens[nf] = 200;
            names[nf] = planCols[nf];
            types[nf] = typeBuf[nf];
            nf++;
        }
    }
    if (nf == 0) { gmb_val_release(arr); gmb_string_free(&out); return GMB_DB_ERR; }

    /* 4. tabella + righe. */
    tid = Database_CreateTableWithFields(db, v->name, names, types, lens, nf);
    if (tid <= 0) { gmb_val_release(arr); gmb_string_free(&out); return GMB_DB_ERR; }
    v->tableId = tid;
    speed_view_fill(db, tid, rows);
    gmb_val_release(arr);
    gmb_string_free(&out);
    return GMB_DB_OK;
}

int gmb_db_speed_create_view(int64_t h, const char* viewName, const char* planJson)
{
    SpeedViewSlot* v;
    char* planCopy;
    if (!viewName || !*viewName || !planJson || !*planJson) return GMB_DB_ERR;
    planCopy = strdup(planJson);
    if (!planCopy) return GMB_DB_ERR;
    v = speed_view_find(viewName);
    if (v) {
        free(v->plan);
        v->plan = planCopy;
    } else {
        if (g_speed_views_n >= GMB_SPEED_MAX_VIEWS) { free(planCopy); return GMB_DB_ERR; }
        v = &g_speed_views[g_speed_views_n++];
        snprintf(v->name, sizeof(v->name), "%s", viewName);
        v->tableId = 0;
        v->plan = planCopy;
    }
    return speed_view_materialize(h, v);
}

int gmb_db_speed_refresh_view(int64_t h, const char* viewName)
{
    SpeedViewSlot* v = speed_view_find(viewName);
    if (!v || !v->plan) return GMB_DB_ERR;
    return speed_view_materialize(h, v);
}

int gmb_db_speed_drop_view(int64_t h, const char* viewName)
{
    SpeedViewSlot* v = speed_view_find(viewName);
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    int rc = GMB_DB_OK;
    /* La vista è una TABELLA FISICA: va rimossa anche dal motore (prima si toglieva
     * solo la registrazione e la tabella restava, con i suoi dati). */
    if (hh && hh->u.speed.db) rc = Database_DropTableInternal(hh->u.speed.db, viewName);
    if (v) {
        int i = (int)(v - g_speed_views);
        free(v->plan);
        if (i < g_speed_views_n - 1) g_speed_views[i] = g_speed_views[g_speed_views_n - 1];
        g_speed_views_n--;
    }
    return rc;
}

int gmb_db_speed_view_table(const char* viewName)
{
    int i;
    if (!viewName) return -1;
    for (i = 0; i < g_speed_views_n; i++)
        if (strcasecmp(g_speed_views[i].name, viewName) == 0) return g_speed_views[i].tableId;
    return -1;
}

int gmb_db_speed_set_relation(int64_t child, int64_t parent)
{
    int i;
    gmb_handle_t* ch = gmb_db_get(child, GMB_H_SPEED);
    if (child <= 0 || parent <= 0 || !ch) return GMB_DB_ERR;
    for (i = 0; i < g_speed_relations_n; i++) {
        if (g_speed_relations[i].child == child) {
            g_speed_relations[i].parent = parent;
            g_speed_relations[i].childTable = ch->u.speed.curTable;
            g_speed_relations[i].parentTable = -1;
            return GMB_DB_OK;
        }
    }
    if (g_speed_relations_n >= GMB_SPEED_MAX_RELATIONS) return GMB_DB_ERR;
    g_speed_relations[g_speed_relations_n].child = child;
    g_speed_relations[g_speed_relations_n].parent = parent;
    g_speed_relations[g_speed_relations_n].childTable = ch->u.speed.curTable;
    g_speed_relations[g_speed_relations_n].parentTable = -1;
    g_speed_relations_n++;
    return GMB_DB_OK;
}

int gmb_db_speed_clear_relation(int64_t child)
{
    int i;
    for (i = 0; i < g_speed_relations_n; i++) {
        if (g_speed_relations[i].child == child) {
            if (i < g_speed_relations_n - 1)
                g_speed_relations[i] = g_speed_relations[g_speed_relations_n - 1];
            g_speed_relations_n--;
            return GMB_DB_OK;
        }
    }
    return GMB_DB_OK;
}

int gmb_db_speed_sync_relations(int64_t parent)
{
    int i, rc = GMB_DB_OK;
    for (i = 0; i < g_speed_relations_n; i++) {
        if (g_speed_relations[i].parent == parent) {
            gmb_handle_t* ph = gmb_db_get(parent, GMB_H_SPEED);
            gmb_handle_t* ch = gmb_db_get(g_speed_relations[i].child, GMB_H_SPEED);
            const uint8_t* key = NULL; int klen = 0;
            int pt = g_speed_relations[i].parentTable >= 0 ? g_speed_relations[i].parentTable : (ph ? ph->u.speed.curTable : -1);
            if (!ph || !ch || !ph->u.speed.db || !ch->u.speed.db) continue;
            if (!Database_GetCurrentKey(ph->u.speed.db, pt, &key, &klen) || !key || klen <= 0)
                { rc = GMB_DB_ERR; continue; }
            if (g_speed_relations[i].keyExpr[0]) {
                /* `TO <espressione>`: si valuta sul RECORD DEL PADRE e si cerca il figlio
                 * sulla propria chiave primaria. Prima le gambe C ignoravano
                 * l'espressione e usavano la chiave di tabella del padre. */
                uint8_t* prec = NULL;
                int prlen = 0;
                gmb_val_t rv = gmb_val_nil();
                int evok = 0;
                if (Database_GetCurrent(ph->u.speed.db, pt, &prec, &prlen) && prec && prlen > 0)
                    evok = spd_eval_relation_value(prec, prlen, g_speed_relations[i].keyExpr, &rv);
                free(prec);
                if (!evok) { rc = GMB_DB_ERR; continue; }
                if (!spd_seek_relation_value(ch->u.speed.db, g_speed_relations[i].childTable, &rv))
                    rc = GMB_DB_ERR;
                continue;
            }
            if (!Database_Seek(ch->u.speed.db, g_speed_relations[i].childTable, key, klen, NULL))
                rc = GMB_DB_ERR;
        }
    }
    return rc;
}

int gmb_db_speed_set_durability(int64_t h, const char* mode)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh) return GMB_DB_ERR;
    int is_full = (mode && strcasecmp(mode, "FULL") == 0) ? 1 : 0;
    hh->u.speed.durability = is_full ? 0 : 1;
    /* Cabla la durability nel MOTORE (prima si scriveva solo un campo mai letto →
     * fsync per ogni set indipendentemente dalla modalità). */
    if (hh->u.speed.db) Database_SetDurability(hh->u.speed.db, is_full);
    return GMB_DB_OK;
}

int gmb_db_speed_flush_durability(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    Database_FlushDurability(hh->u.speed.db);
    return GMB_DB_OK;
}

int gmb_db_speed_begin_group_commit(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    Database_BeginGroupCommit(hh->u.speed.db);
    return GMB_DB_OK;
}

int gmb_db_speed_end_group_commit(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    return Database_EndGroupCommit(hh->u.speed.db);
}

/* Variante stringa (canone StdLib: SETDURABILITY ritorna la modalita applicata). */
gmb_string_t gmb_db_speed_set_durability_str(int64_t h, const char* mode)
{
    if (gmb_db_speed_set_durability(h, mode) != GMB_DB_OK) return gmb_string_alloc("");
    return gmb_string_alloc((mode && strcasecmp(mode, "FULL") == 0) ? "Full" : "Buffered");
}

/* SPEED.INFO([alias]) — riepilogo deterministico dello stato del database SPEED. */
gmb_string_t gmb_db_speed_info_str(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    char buf[512];
    int full = 1, gc = 0, table = -1;
    if (hh) {
        table = hh->u.speed.curTable;
        full = hh->u.speed.durability == 0 ? 1 : 0;
        if (hh->u.speed.db) {
            full = Database_GetDurabilityFull(hh->u.speed.db);
            gc = Database_GetGroupCommitDepth(hh->u.speed.db);
        }
    }
    snprintf(buf, sizeof(buf),
        "{\"durability_mode\":\"%s\",\"group_commit\":%s,\"cur_table\":%d}",
        full ? "Full" : "Buffered", gc > 0 ? "true" : "false", table);
    return gmb_string_alloc(buf);
}

int gmb_db_speed_curtable(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    return (hh) ? hh->u.speed.curTable : -1;
}

int gmb_db_speed_use(int64_t h, int tableId)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    hh->u.speed.curTable = tableId;
    return GMB_DB_OK;
}

int gmb_db_speed_create_table(int64_t h, const char* typeName, const char* fieldsCsv)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    char parts[GMB_DB_MAX_FIELDS][256];
    const char* names[GMB_DB_MAX_FIELDS];
    const char* types[GMB_DB_MAX_FIELDS];
    int lens[GMB_DB_MAX_FIELDS];
    int n, i;
    if (!hh || !hh->u.speed.db || !typeName) return GMB_DB_ERR;
    n = fieldsCsv ? gmb_db_split_csv(fieldsCsv, parts, GMB_DB_MAX_FIELDS) : 0;
    for (i = 0; i < n; i++) {
        /* formato "Nome:Tipo:Len" per campo; Tipo = codice 1-lettera o nome tipo */
        char* p = parts[i];
        char* colon1 = strchr(p, ':');
        char* colon2 = colon1 ? strchr(colon1 + 1, ':') : NULL;
        static const char* TYPMAP[256] = {0};
        char code;
        if (!TYPMAP['C']) {
            TYPMAP['C'] = "String"; TYPMAP['M'] = "String";
            TYPMAP['N'] = "Long";   TYPMAP['I'] = "Integer";
            TYPMAP['F'] = "Double"; TYPMAP['L'] = "Bit";
            TYPMAP['D'] = "Date";   TYPMAP['J'] = "Json";
        }
        if (!colon1) { names[i] = p; types[i] = "String"; lens[i] = 20; continue; }
        *colon1 = 0;
        names[i] = p;
        if (colon2) { *colon2 = 0; lens[i] = atoi(colon2 + 1); }
        else lens[i] = 20;
        code = colon1[1];
        if (code && TYPMAP[(unsigned char)code] && colon1[2] == 0)
            types[i] = TYPMAP[(unsigned char)code];
        else
            types[i] = colon1[1] ? colon1 + 1 : "String";
    }
    return Database_CreateTableWithFields(hh->u.speed.db, typeName, names, types, lens, n);
}

int gmb_db_speed_drop_table(int64_t h, const char* tableName)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db || !tableName) return GMB_DB_ERR;
    return Database_DropTableInternal(hh->u.speed.db, tableName);
}

int gmb_db_speed_create_index(int64_t h, int tableId, const char* indexName,
                              const char* keyExpression, int keyLength)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    return Database_CreateSecondaryIndex(hh->u.speed.db, tableId, indexName, keyExpression, keyLength) ? GMB_DB_OK : GMB_DB_ERR;
}

int gmb_db_speed_drop_index(int64_t h, int tableId, const char* indexName)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    return Database_DropIndex(hh->u.speed.db, tableId, indexName) ? GMB_DB_OK : GMB_DB_ERR;
}

int gmb_db_speed_set_order(int64_t h, int tableId, const char* indexName)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    return Database_SetOrder(hh->u.speed.db, tableId, indexName) ? GMB_DB_OK : GMB_DB_ERR;
}

int gmb_db_speed_go_top(int64_t h, int tableId)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    if (!Database_GoTop(hh->u.speed.db, tableId)) return GMB_DB_ERR;
    speed_filter_advance(h, tableId, 1);
    /* Il figlio si riposiziona DOPO lo spostamento del padre: prima sincronizzava con
     * la chiave PRECEDENTE (off-by-one: GO TOP → figlio 0, SKIP → figlio del padre
     * precedente). */
    gmb_db_speed_sync_relations(h);
    return GMB_DB_OK;
}

int gmb_db_speed_go_bottom(int64_t h, int tableId)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    if (!Database_GoBottom(hh->u.speed.db, tableId)) return GMB_DB_ERR;
    speed_filter_advance(h, tableId, -1);
    gmb_db_speed_sync_relations(h);
    return GMB_DB_OK;
}

int gmb_db_speed_skip(int64_t h, int tableId, int recordCount)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    if (!Database_Skip(hh->u.speed.db, tableId, recordCount)) return GMB_DB_ERR;
    speed_filter_advance(h, tableId, recordCount >= 0 ? 1 : -1);
    gmb_db_speed_sync_relations(h);
    return GMB_DB_OK;
}

int gmb_db_speed_seek(int64_t h, int tableId, const void* key, int keyLen, const char* indexName)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db || !key || keyLen <= 0) return GMB_DB_ERR;
    if (Database_Seek(hh->u.speed.db, tableId, (const uint8_t*)key, keyLen, indexName)) {
        gmb_db_speed_sync_relations(h);
        return GMB_DB_OK;
    }
    /* Chiave LOGICA numerica passata come TESTO (`SPEED SEEK T, 102` su una primary key
     * numerica): la chiave del record è un double "sortable" a 8 byte, non il testo.
     * Tutte le gambe passano il TESTO (IL/PCode dal valore BASIC, VM/C dalla stringa,
     * C99 dall'emitter): qui si riprova con l'encoding numerico, così `SEEK` funziona
     * anche sulle primary key numeriche senza che ogni backend debba conoscerlo. */
    {
        char txt[64];
        int n = keyLen < (int)sizeof(txt) - 1 ? keyLen : (int)sizeof(txt) - 1;
        int i, numeric = n > 0;
        memcpy(txt, key, (size_t)n);
        txt[n] = 0;
        for (i = 0; i < n; i++) {
            unsigned char c = (unsigned char)txt[i];
            if (c == 0 || (!isdigit(c) && c != '-' && c != '+' && c != '.' && c != 'e' && c != 'E')) {
                numeric = 0;
                break;
            }
        }
        if (numeric) {
            uint8_t buf[8];
            gmb_speed_sortable_double_bytes(atof(txt), buf);
            if (Database_Seek(hh->u.speed.db, tableId, buf, 8, indexName)) {
                gmb_db_speed_sync_relations(h);
                return GMB_DB_OK;
            }
        }
    }
    return GMB_DB_ERR;
}

int gmb_db_speed_get_current(int64_t h, int tableId, void* val, int* vlen)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    uint8_t* got = NULL;
    int glen = 0;
    if (!hh || !hh->u.speed.db || !vlen) return GMB_DB_ERR;
    if (!Database_GetCurrent(hh->u.speed.db, tableId, &got, &glen)) return GMB_DB_ERR;
    if (val && *vlen >= glen && glen > 0)
        memcpy(val, got, (size_t)glen);
    *vlen = glen;
    free(got);
    return GMB_DB_OK;
}

int gmb_db_speed_eof(int64_t h, int tableId)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return 1;
    return Database_Eof(hh->u.speed.db, tableId) ? 1 : 0;
}

int gmb_db_speed_bof(int64_t h, int tableId)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return 1;
    return Database_Bof(hh->u.speed.db, tableId) ? 1 : 0;
}

/* Copia (se la capacità lo consente) la chiave corrente; *klen riceve sempre la
 * lunghezza REALE, così il chiamante può riprovare con un buffer adeguato. */
static int gmb_db_speed_copy_cursor_key(int64_t h, int tableId, void* key, int* klen, int useIndex)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    const uint8_t* k = NULL;
    int kl = 0;
    int ok;
    if (!hh || !hh->u.speed.db || !klen) return GMB_DB_ERR;
    ok = useIndex
        ? Database_GetCurrentIndexKey(hh->u.speed.db, tableId, &k, &kl)
        : Database_GetCurrentKey(hh->u.speed.db, tableId, &k, &kl);
    if (!ok) { *klen = 0; return GMB_DB_NOTFOUND; }
    if (useIndex) {
        /* La chiave dell'indice è COMPOSITA (`valore 0x00 0x00 pk`): al chiamante si
         * restituisce la chiave LOGICA (solo il valore, con l'escape 0x00 0x01 -> 0x00).
         * Serve al facade C#: `_currentKey` non deve mai diventare la chiave d'indice,
         * o un PUT dopo GET scriverebbe sotto una chiave sbagliata. */
        int i, o = 0;
        for (i = 0; i < kl; i++) {
            if (k[i] == 0) {
                if (i + 1 < kl && k[i + 1] == 0) break;      /* terminatore: fine chiave */
                if (i + 1 < kl) { o++; i++; continue; }      /* 0x00 0x01 = un byte 0x00 */
            }
            o++;
        }
        if (key && *klen >= o && o > 0) {
            uint8_t* out = (uint8_t*)key;
            int j, w = 0;
            for (j = 0; j < kl; j++) {
                if (k[j] == 0) {
                    if (j + 1 < kl && k[j + 1] == 0) break;
                    if (j + 1 < kl) { out[w++] = 0; j++; continue; }
                }
                out[w++] = k[j];
            }
            *klen = w;
            return GMB_DB_OK;
        }
        *klen = o;
        return GMB_DB_OK;
    }
    if (key && *klen >= kl && kl > 0) memcpy(key, k, (size_t)kl);
    *klen = kl;
    return GMB_DB_OK;
}

int gmb_db_speed_get_current_key(int64_t h, int tableId, void* key, int* klen)
{
    return gmb_db_speed_copy_cursor_key(h, tableId, key, klen, 0);
}

int gmb_db_speed_get_current_index_key(int64_t h, int tableId, void* key, int* klen)
{
    return gmb_db_speed_copy_cursor_key(h, tableId, key, klen, 1);
}

#if defined(_MSC_VER)
#define GMB_SPEED_TLS __declspec(thread)
#else
#define GMB_SPEED_TLS __thread
#endif

static GMB_SPEED_TLS char* g_speed_scan_buf;
static GMB_SPEED_TLS size_t g_speed_scan_cap;

static void scan_buf_append(size_t* n, const char* s, size_t len)
{
    if (*n + len + 1 > g_speed_scan_cap) {
        size_t ncap = (*n + len + 1) * 2;
        char* nb = (char*)realloc(g_speed_scan_buf, ncap);
        if (!nb) return;
        g_speed_scan_buf = nb;
        g_speed_scan_cap = ncap;
    }
    memcpy(g_speed_scan_buf + *n, s, len);
    *n += len;
    g_speed_scan_buf[*n] = 0;
}

const char* gmb_db_speed_scan_json(int64_t h, int tableId)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    DatabaseScan* scan;
    uint8_t *k = NULL, *v = NULL;
    int kl = 0, vl = 0;
    size_t n = 0;
    int first = 1;
    if (!hh || !hh->u.speed.db) return NULL;
    if (g_speed_scan_cap < 16) {
        char* nb = (char*)realloc(g_speed_scan_buf, 4096);
        if (!nb) return NULL;
        g_speed_scan_buf = nb;
        g_speed_scan_cap = 4096;
    }
    n = 0;
    g_speed_scan_buf[0] = 0;
    scan_buf_append(&n, "[", 1);
    scan = Database_Scan(hh->u.speed.db, tableId);
    if (scan) {
        while (Database_ScanNext(scan, &k, &kl, &v, &vl)) {
            char* bk = (kl > 0) ? gmb_base64_encode(k, (size_t)kl) : NULL;
            char* bv = (vl > 0) ? gmb_base64_encode(v, (size_t)vl) : NULL;
            size_t need = (size_t)((bk ? strlen(bk) : 0) + (bv ? strlen(bv) : 0) + 32);
            char* item = (char*)malloc(need);
            if (item) {
                int w = snprintf(item, need, "%s{\"k\":\"%s\",\"v\":\"%s\"}",
                                 first ? "" : ",", bk ? bk : "", bv ? bv : "");
                if (w > 0) scan_buf_append(&n, item, (size_t)w);
                free(item);
            }
            free(bk);
            free(bv);
            free(k); k = NULL;
            free(v); v = NULL;
            first = 0;
        }
        Database_ScanDispose(scan);
    }
    scan_buf_append(&n, "]", 1);
    return g_speed_scan_buf;
}

int gmb_db_speed_zap(int64_t h, int tableId)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    DatabaseScan* scan;
    uint8_t *k = NULL, *v = NULL;
    int kl = 0, vl = 0;
    int removed = 0;
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    scan = Database_Scan(hh->u.speed.db, tableId);
    if (!scan) return 0;
    while (Database_ScanNext(scan, &k, &kl, &v, &vl)) {
        if (v && vl > 0) {
            Database_Delete(hh->u.speed.db, tableId, k, kl);
            removed++;
        }
        free(k); k = NULL;
        free(v); v = NULL;
    }
    Database_ScanDispose(scan);
    return removed;
}

static int speed_validate_impl(int64_t h, int full, char* out, int outCap)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    char msg[512] = "";
    int rc;
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    rc = full ? Database_ValidateIntegrityFull(hh->u.speed.db, msg, (int)sizeof(msg))
              : Database_ValidateIntegrity(hh->u.speed.db, msg, (int)sizeof(msg));
    if (out && outCap > 0) {
        char safe[512];
        int i, n = 0;
        for (i = 0; msg[i] && n < (int)sizeof(safe) - 2; i++)
            safe[n++] = msg[i] == '"' ? '\\' : msg[i];
        safe[n] = 0;
        snprintf(out, outCap, "{\"valid\":%s,\"message\":\"%s\"}",
            rc ? "true" : "false", safe);
    }
    return rc ? GMB_DB_OK : GMB_DB_ERR;
}

/* Validazione RAPIDA: metadati (SST + conteggi del manifest) e, per le tabelle fino a
 * 10.000 righe, confronto indice/righe reali. */
int gmb_db_speed_validate(int64_t h, char* out, int outCap)
{
    return speed_validate_impl(h, 0, out, outCap);
}

/* Validazione COMPLETA (`SPEED.VALIDATE(..., -1)`): scansione di TUTTE le tabelle e
 * indici senza limite di righe, con verifica e riallineamento del RowCount del manifest. */
int gmb_db_speed_validate_full(int64_t h, char* out, int outCap)
{
    return speed_validate_impl(h, 1, out, outCap);
}

/* SPEED.SETMANY(alias, list): bulk set da LIST OF UDT boxate. PK = primo campo del
 * layout UDT (INDEXED BY <pk>, ...), valore = JSON dell'intero record, chiave = sortable
 * double (parità SpeedSortableDoubleBytes). */
int gmb_db_speed_set_many(int64_t h, gmb_list_t list, const char* alias)
{
    if (h < 0) return 0;
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return 0;
    int tableId = alias && alias[0] ? gmb_db_speed_table_by_alias(alias) : 0;
    if (tableId < 0) tableId = 0;
    int ok = 0;
    for (size_t i = 0; i < list.count; i++) {
        gmb_val_t v = gmb_list_get(list, (gmb_int_t)i);
        if (v.kind != GMB_TYPE_OBJECT || !v.v_ptr) continue;
        gmb_obj_t* o = (gmb_obj_t*)v.v_ptr;
        const char* tn = o->type_name;
        if (!tn || !*tn) continue;
        const char* udt = strstr(tn, "gmb_udt_");
        udt = udt ? udt + strlen("gmb_udt_") : tn;
        const uint8_t* base = (const uint8_t*)o->data;
        /* Chiave = primo campo layout (PK), valore = JSON dell'INTERO record (dict). */
        const char* pkName = NULL; long pkOff = 0; int pkType = 0;
        char pkVal[1024]; pkVal[0] = 0;
        if (gmb_type_udt_first_field(udt, &pkName, &pkOff, &pkType))
            gmb_type_udt_read_field(base, pkOff, pkType, pkVal, sizeof(pkVal));
        gmb_dict_t* d = gmb_type_udt_to_dict(udt, base);
        gmb_string_t json = d ? gmb_dict_to_json(d) : gmb_string_alloc("");
        if (d) { free(d); }
        uint8_t keybuf[8];
        gmb_speed_sortable_double_bytes(atof(pkVal), keybuf);
        int rc = gmb_db_speed_set(h, tableId, keybuf, 8, json.data ? json.data : "", (int)json.length);
        if (rc == 0) ok++;
    }
    return ok;
}

/* ── SPEED SET FILTER: applicazione reale (parità IL/PCode) ──
 * Memoria: RuntimeExpressionEvaluator_Eval(expr, speed_filter_get, ctx) valuta
 * l'espressione contro i campi del record corrente SPEED (via gmb_expr_eval_filter).
 * Il filtro viene applicato navigando: GO/SKIP avanza finché il record corrente
 * soddisfa il predicato o si raggiunge EOF/BOF (stesso pattern di PCode SpeedApplyFilter). */

typedef struct { int64_t h; int tableId; } speed_filter_ctx_t;

/* Tipo del campo `fieldName` della tabella (nome canonico, es. "LongType"). */
static int speed_filter_field_type(Manifest* man, int tableId, const char* fieldName, char* out, int cap)
{
    int n, i;
    if (!man || !fieldName || !out || cap <= 0) return 0;
    n = Manifest_FieldCount(man, tableId);
    for (i = 0; i < n; i++) {
        char fn[64];
        if (!Manifest_GetField(man, tableId, i, fn, (int)sizeof(fn), out, cap, NULL)) return 0;
        if (gmb_strcasecmp(fn, fieldName) == 0) return 1;
    }
    return 0;
}

/* Record nel formato BINARIO UDT del marshaller C# (`[len32][bytes]` per campo,
 * nell'ordine del manifest): è il formato scritto da IL/PCode (SpeedDriver), mentre
 * VM/C e C99Native scrivono JSON. Qui il campo viene decodificato secondo il TIPO
 * dichiarato nello schema, così il filtro `SPEED SET FILTER` funziona su entrambi i
 * formati — prima su IL/PCode il record binario non era JSON e il filtro scartava
 * ogni riga. */
static int speed_filter_get_binary(Manifest* man, int tableId, const uint8_t* raw, int rawLen,
                                   const char* name, char* out, int cap)
{
    char typeName[64] = "";
    SpeedDataTypeKind kind;
    uint8_t* ex = NULL;
    int elen = 0;
    if (!speed_filter_field_type(man, tableId, name, typeName, (int)sizeof(typeName))) return GMB_DB_ERR;
    if (!SpeedMarshaller_ExtractField(man, tableId, raw, rawLen, name, &ex, &elen) || !ex) return GMB_DB_ERR;
    kind = SpeedDataType_Parse(typeName);
    switch (kind) {
        case SpeedDataType_Long:
        case SpeedDataType_Quad: {
            int64_t v = 0;
            if (elen >= 8) memcpy(&v, ex, 8); else if (elen >= 4) { int32_t w = 0; memcpy(&w, ex, 4); v = w; }
            snprintf(out, (size_t)cap, "%lld", (long long)v);
            break;
        }
        case SpeedDataType_Integer:
        case SpeedDataType_UInteger: {
            int16_t w = 0; uint16_t uw = 0;
            if (elen >= 2) { memcpy(&w, ex, 2); memcpy(&uw, ex, 2); }
            if (kind == SpeedDataType_Integer) snprintf(out, (size_t)cap, "%d", (int)w);
            else snprintf(out, (size_t)cap, "%u", (unsigned)uw);
            break;
        }
        case SpeedDataType_ULong:
        case SpeedDataType_UQuad: {
            uint64_t v = 0;
            if (elen >= 8) memcpy(&v, ex, 8);
            snprintf(out, (size_t)cap, "%llu", (unsigned long long)v);
            break;
        }
        case SpeedDataType_Byte: out[0] = 0; if (cap > 1) snprintf(out, (size_t)cap, "%u", (unsigned)ex[0]); break;
        case SpeedDataType_SByte: snprintf(out, (size_t)cap, "%d", (int)(int8_t)ex[0]); break;
        case SpeedDataType_Single: { float f = 0.0f; if (elen >= 4) memcpy(&f, ex, 4); snprintf(out, (size_t)cap, "%g", (double)f); break; }
        case SpeedDataType_Double: { double d = 0.0; if (elen >= 8) memcpy(&d, ex, 8); snprintf(out, (size_t)cap, "%g", d); break; }
        case SpeedDataType_Bit: snprintf(out, (size_t)cap, "%d", (elen > 0 && ex[0]) ? 1 : 0); break;
        case SpeedDataType_Date:
        case SpeedDataType_DateTime: { int64_t ticks = 0; if (elen >= 8) memcpy(&ticks, ex, 8); snprintf(out, (size_t)cap, "%lld", (long long)ticks); break; }
        case SpeedDataType_Currency: {
            /* decimal C#: 4 int32 little-endian (lo, mid, hi, flags); scala nei bit 16..23 di flags. */
            int32_t bits[4] = {0, 0, 0, 0};
            double d;
            int scale;
            if (elen >= 16) memcpy(bits, ex, 16);
            d = (double)bits[0] + (double)bits[1] * 4294967296.0 + (double)bits[2] * 18446744073709551616.0;
            scale = (bits[3] >> 16) & 0xFF;
            while (scale-- > 0) d /= 10.0;
            if (bits[3] < 0) d = -d;
            snprintf(out, (size_t)cap, "%.10g", d);
            break;
        }
        default: {
            int n = elen < cap - 1 ? elen : cap - 1;
            if (n < 0) n = 0;
            memcpy(out, ex, (size_t)n);
            out[n] = 0;
            break;
        }
    }
    free(ex);
    return GMB_DB_OK;
}

static int speed_filter_get(void* ctx, const char* name, char* out, int cap)
{
    /* Legge il campo per nome dal record corrente SPEED.
     * La PUT SPEED (VM/C e C#) serializza il valore come JSON (gmb_db_speed_set con
     * gmb_dict_to_json); la GET lo ri-parsa con gmb_json_parse_to_dict. Quindi qui si
     * legge il campo DAL JSON — NON con SpeedMarshaller_ExtractField, che assume il
     * formato binario UDT e non riconosce il JSON scritto dalla VM/C (era la causa del
     * filtro che non discriminava mai: ExtractField falliva → eval falliva → avanza a EOF). */
    speed_filter_ctx_t* fc = (speed_filter_ctx_t*)ctx;
    gmb_handle_t* hh = fc->h > 0 ? gmb_db_get(fc->h, GMB_H_SPEED) : NULL;
    uint8_t* raw = NULL; int rawLen = 0;
    if (!hh || !hh->u.speed.db || !name || !out || cap <= 0) return GMB_DB_ERR;
    out[0] = 0;
    if (!Database_GetCurrent(hh->u.speed.db, fc->tableId, &raw, &rawLen) || !raw || rawLen <= 0)
        return GMB_DB_ERR;
    {
        char jsbuf[16384];
        int n = rawLen < (int)sizeof(jsbuf) - 1 ? rawLen : (int)sizeof(jsbuf) - 1;
        memcpy(jsbuf, raw, (size_t)n); jsbuf[n] = 0;
        gmb_dict_t d = gmb_dict_new();
        gmb_json_parse_to_dict(jsbuf, &d);
        gmb_val_t v = gmb_dict_get(d, name);
        int r = GMB_DB_ERR;
        if (v.kind == GMB_TYPE_STRING && v.v_string.data) {
            int len = v.v_string.length < cap - 1 ? v.v_string.length : cap - 1;
            memcpy(out, v.v_string.data, (size_t)len);
            out[len] = 0;
            r = GMB_DB_OK;
        } else if (v.kind == GMB_TYPE_INT || v.kind == GMB_TYPE_DOUBLE) {
            snprintf(out, (size_t)cap, "%g", gmb_val_to_double(v));
            r = GMB_DB_OK;
        }
        gmb_dict_free(&d);
        if (r == GMB_DB_OK) { free(raw); return r; }
    }
    /* Non è JSON (o il campo non c'è): il record è nel formato BINARIO UDT di IL/PCode. */
    {
        int r = speed_filter_get_binary(Database_GetManifest(hh->u.speed.db), fc->tableId, raw, rawLen,
                                        name, out, cap);
        free(raw);
        return r;
    }
}

static int speed_filter_pass(int64_t h, int tableId)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db || !hh->u.speed.filter || !hh->u.speed.filter[0]) return 1; /* nessun filtro → passa */
    speed_filter_ctx_t fc = { h, tableId };
    /* RuntimeExpressionEvaluator_Eval ritorna già un BOOLEANO di verità (0/1, vedi
     * rt_val_truth), non un codice d'errore stile GMB_DB_OK — confrontarlo con GMB_DB_OK
     * (0) invertiva pass/reject (parità con engine_evaluate_filter ISAM/DBF, che
     * ritornano il valore direttamente). */
    return RuntimeExpressionEvaluator_Eval(hh->u.speed.filter, speed_filter_get, &fc);
}

static void speed_filter_advance(int64_t h, int tableId, int direction)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db || !hh->u.speed.filter || !hh->u.speed.filter[0]) return;
    Database* db = hh->u.speed.db;
    for (int guard = 0; guard < 1000000; guard++) {
        int atEnd = direction > 0 ? Database_Eof(db, tableId) : Database_Bof(db, tableId);
        if (atEnd) return;
        if (speed_filter_pass(h, tableId)) return;
        if (!Database_Skip(db, tableId, direction)) return;
    }
}

/* SPEED SET FILTER <condition>: memorizza il predicato e lo applica alla navigazione. */
int gmb_db_speed_set_filter(int64_t h, const char* filterExpr)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_SPEED);
    if (!hh || !hh->u.speed.db) return GMB_DB_ERR;
    if (!filterExpr) filterExpr = "";
    if (hh->u.speed.filter) { free(hh->u.speed.filter); hh->u.speed.filter = NULL; }
    if (filterExpr[0]) hh->u.speed.filter = strdup(filterExpr);
    return GMB_DB_OK;
}
