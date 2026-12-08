/* FILE: gmb_dbf_index.c — ABI index_on/set_order/seek/reindex → DbfEngine */
#include "gmb_db_internal.h"
#include "gmb_db_port.h"
#include "gmb_db.h"

static int field_index(gmb_dbf_t* d, const char* name)
{
    int i;
    for (i = 0; i < d->field_count; i++)
        if (strcasecmp(d->fields[i].name, name) == 0)
            return i;
    return -1;
}

static int dbf_index_on_impl(int64_t h, const char* field, const char* index_path, int unique,
                             const char* tag, const char* condition)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    int fi, keyLen;
    DbfEngine* e;
    char norm[512];
    const char* expr = field;
    char resolved[1024];
    if (!hh || !hh->u.dbf.engine || !field || !index_path) return GMB_DB_ERR;
    /* Path indice RELATIVO: si risolve col DEFAULT dir, la stessa regola di DBF USE/CREATE.
     * Prima il file indice finiva nella CWD del processo invece che nella dir di default
     * (e `DBF SET DEFAULT` non aveva effetto sui TO <file>). */
    gmb_dbf_resolve_path(index_path, resolved, (int)sizeof(resolved));
    index_path = resolved;
    /* Normalizza l'espressione: spazi esterni e PARENTESI ESTERNE BILANCIATE.
     * L'AST del compilatore A1 (consumato dalla VM/C) serializza il campo come
     * "(Citta + Nome)"; il lookup dei campi qui sotto (token "(Citta") e il produttore
     * canonico di chiavi (eng_extract_field_key, split su '+') non gestivano le parentesi →
     * "unknown index field", indice COMPOSTO mai creato → SET ORDER/SEEK su quell'ordine
     * fallivano (ClipperDbfLateBinding gamba VM/C: secondo elenco in ordine naturale
     * invece che per Citta+Nome). L'emitter C99 passa il testo senza parentesi: con
     * questa normalizzazione le due gambe producono lo STESSO indice. */
    {
        size_t n = strlen(field), s = 0;
        while (n > 0 && (field[n - 1] == ' ' || field[n - 1] == '\t')) n--;
        while (s < n && (field[s] == ' ' || field[s] == '\t')) s++;
        for (;;) {
            int depth = 0, balanced = 1;
            size_t k;
            if (n - s < 2 || field[s] != '(' || field[n - 1] != ')') break;
            for (k = s; k < n; k++) {
                if (field[k] == '(') depth++;
                else if (field[k] == ')') { depth--; if (depth == 0 && k != n - 1) { balanced = 0; break; } }
            }
            if (!balanced || depth != 0) break;
            s++; n--;
            while (s < n && (field[s] == ' ' || field[s] == '\t')) s++;
            while (n > s && (field[n - 1] == ' ' || field[n - 1] == '\t')) n--;
        }
        if (n > s && n - s < sizeof(norm)) { memcpy(norm, field + s, n - s); norm[n - s] = 0; expr = norm; }
    }
    e = hh->u.dbf.engine;
    fi = field_index(&hh->u.dbf, expr);
    if (fi >= 0) {
        keyLen = hh->u.dbf.fields[fi].length;
    } else {
        /* ESPRESSIONE COMPOSTA (`Citta + Nome`): il produttore di chiavi canonico sa già
         * concatenare i campi (eng_extract_field_key splitta su '+'); qui serve solo la
         * lunghezza totale. Prima `field_index` falliva → "unknown index field" e l'indice
         * non veniva creato (SET ORDER su quel nome falliva → TOTAL/SEEK sbagliati). */
        const char* p = expr;
        keyLen = 0;
        /* RECNO()/STR(RECNO()): chiave = numero del record (50 byte, come il vecchio
         * key provider del PCode); non c'e' un campo da misurare. */
        if (DbfEngine_IsRecnoKeyExpression(expr))
            keyLen = 50;
        else while (*p) {
            const char* q = strchr(p, '+');
            size_t tl = q ? (size_t)(q - p) : strlen(p);
            char tok[64];
            int ti;
            while (tl > 0 && *p == ' ') { p++; tl--; }
            while (tl > 0 && (p[tl - 1] == ' ' || p[tl - 1] == '\t')) tl--;
            if (tl > 0 && tl < sizeof(tok)) {
                memcpy(tok, p, tl); tok[tl] = 0;
                for (ti = 0; ti < hh->u.dbf.field_count; ti++)
                    if (strcasecmp(hh->u.dbf.fields[ti].name, tok) == 0) { keyLen += hh->u.dbf.fields[ti].length; break; }
            }
            if (!q) break;
            p = q + 1;
        }
        if (keyLen <= 0) {
            gmb_db_set_err("unknown index field");
            return GMB_DB_ERR;
        }
    }
    /* SET UNIQUE ON: l'indice nasce UNIQUE anche se il chiamante passa unique=0. */
    if (hh->u.dbf.unique_index) unique = 1;
    if (DbfEngine_IndexOnCond(e, index_path, expr, keyLen, unique,
                              (tag && *tag) ? tag : NULL, NULL, NULL,
                              (condition && *condition) ? condition : NULL) != GMB_DB_OK)
        return GMB_DB_ERR;
    hh->u.dbf.index_count = DbfEngine_GetIndexCount(e);
    hh->u.dbf.active_order = hh->u.dbf.index_count;
    if (hh->u.dbf.index_count > 0 && hh->u.dbf.index_count <= GMB_DBF_AREA_MAX_INDEXES) {
        strncpy(hh->u.dbf.index_path[hh->u.dbf.index_count - 1], index_path, 1023);
        hh->u.dbf.index_key_field[hh->u.dbf.index_count - 1] = fi;
        hh->u.dbf.index_key_len[hh->u.dbf.index_count - 1] = keyLen;
    }
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

int gmb_db_dbf_index_on(int64_t h, const char* field, const char* index_path, int unique)
{
    return dbf_index_on_impl(h, field, index_path, unique, NULL, NULL);
}

/* `INDEX ON <key> TAG <nome> OF <file.mdx|file.cdx>`: stessa creazione, con il TAG. Il
 * motore C lo supportava (DbfEngine_IndexOn con tagName) ma l'ABI non lo passava: senza,
 * i file compound non si creavano (MdxTagIndex_CreateOrReplace richiede il tag). */
int gmb_db_dbf_index_on_tag(int64_t h, const char* field, const char* index_path, int unique,
                            const char* tag)
{
    if (!tag || !*tag) return GMB_DB_ERR;
    return dbf_index_on_impl(h, field, index_path, unique, tag, NULL);
}

/* Apre un file indice ESISTENTE (.ntx/.cdx/...) e lo aggiunge all'area — `SET INDEX TO`
 * a runtime. Prima il mondo gestito lo faceva da sé (`OpenIndexFile`); il motore C sapeva
 * solo CREARE un indice (`index_on`). L'indice appena aperto diventa CONTROLLANTE (Clipper)
 * e i cache dell'handle (path/key field/key len) vanno tenuti allineati, altrimenti
 * SET ORDER BY NAME e SEEK (che leggono hh->u.dbf.active_order/index_path) non lo vedono. */
/* INDEX ON ... FOR <cond> (indice parziale). `tag` NULL per NTX/NDX. */
int gmb_db_dbf_index_on_cond(int64_t h, const char* field, const char* index_path, int unique,
                             const char* tag, const char* condition)
{
    return dbf_index_on_impl(h, field, index_path, unique, tag, condition);
}

int gmb_db_dbf_open_index(int64_t h, const char* indexPath)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    int before, after, j;
    char resolved[1024];
    if (!hh || !hh->u.dbf.engine || !indexPath) return GMB_DB_ERR;
    /* Stessa risoluzione col DEFAULT dir di index_on (path relativi). */
    gmb_dbf_resolve_path(indexPath, resolved, (int)sizeof(resolved));
    indexPath = resolved;
    /* Un file COMPOUND (.mdx/.cdx) apre un handle PER TAG: i cache dell'area vanno riempiti
     * per OGNI handle aggiunto, non solo per l'ultimo. Prima restava registrato solo il
     * path dell'ultimo slot: `SET ORDER TO "<primo tag>"` non trovava l'indice (slot con
     * path vuoto) e la ricerca restava sull'ordine precedente. */
    before = DbfEngine_GetIndexCount(hh->u.dbf.engine);
    if (DbfEngine_AddIndexPath(hh->u.dbf.engine, indexPath) != GMB_DB_OK) return GMB_DB_ERR;
    after = DbfEngine_GetIndexCount(hh->u.dbf.engine);
    if (after > before && after <= GMB_DBF_AREA_MAX_INDEXES) {
        for (j = before; j < after; j++) {
            const IndexHandle* ih = DbfEngine_GetIndex(hh->u.dbf.engine, j);
            const char* expr = ih ? IndexHandle_GetKeyExpressionString(ih) : NULL;
            int kf = -1;
            if (expr && *expr) kf = field_index(&hh->u.dbf, expr);
            snprintf(hh->u.dbf.index_path[j], sizeof(hh->u.dbf.index_path[0]), "%s", indexPath);
            hh->u.dbf.index_key_field[j] = kf;
            hh->u.dbf.index_key_len[j] = ih ? IndexHandle_get_KeyLength(ih) : 0;
        }
        hh->u.dbf.index_count = after;
        if (DbfEngine_SetActiveOrderNumber(hh->u.dbf.engine, after) != GMB_DB_OK) return GMB_DB_ERR;
        hh->u.dbf.active_order = after;
    }
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

/* `SET INDEX TO <lista>` (Clipper): chiude gli indici dell'area e apre quelli indicati.
 * Il PRIMO della lista e' l'ordine controllante (active_order=1); le chiamate successive
 * della stessa istruzione (closeFirst=0) non cambiano l'ordine. Senza path: chiude tutto
 * e torna all'ordine fisico. */
int gmb_db_dbf_set_index(int64_t h, const char* path, int closeFirst)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    if (closeFirst || !path || !*path) {
        while (hh->u.dbf.index_count > 0) {
            if (gmb_db_dbf_close_index(h, hh->u.dbf.index_path[0]) != GMB_DB_OK) break;
        }
    }
    if (!path || !*path) return GMB_DB_OK;
    if (gmb_db_dbf_open_index(h, path) != GMB_DB_OK) return GMB_DB_ERR;
    /* Primo indice della lista = controllante (open_index rende attivo l'ULTIMO). */
    if (!closeFirst && hh->u.dbf.index_count > 0) {
        if (DbfEngine_SetActiveOrderNumber(hh->u.dbf.engine, 1) == GMB_DB_OK) {
            hh->u.dbf.active_order = 1;
            gmb_dbf_sync(hh);
        }
    }
    return GMB_DB_OK;
}

/* Espressione chiave dell'ordine attivo ("" se nessuno): INDEXKEY()/CurrentKey del driver. */
int gmb_db_dbf_index_key_expression(int64_t h, char* buf, int cap)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    const char* e;
    if (!buf || cap <= 0) return GMB_DB_ERR;
    buf[0] = 0;
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    e = DbfEngine_GetActiveKeyExpression(hh->u.dbf.engine);
    if (e && *e) snprintf(buf, (size_t)cap, "%s", e);
    return GMB_DB_OK;
}

/* Ordine attivo (0 = nessuno, 1 = primario, 2+i = secondaria i). */
int gmb_db_dbf_get_order(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return 0;
    return (int)hh->u.dbf.active_order;
}

int gmb_db_dbf_set_order(int64_t h, int order)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    if (DbfEngine_SetActiveOrderNumber(hh->u.dbf.engine, order) != GMB_DB_OK) return GMB_DB_ERR;
    hh->u.dbf.active_order = order;
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

/* `DBF SET ORDER TO "<file>.ntx"` (o al nome senza estensione): risolve l'indice per NOME tra
 * quelli creati/aperti sull'area. Prima gli emitter passavano 0 (nessun ordine attivo) → TOTAL
 * ON (che richiede un ordine) falliva con file vuoto e SEEK cadeva sulla scansione lineare. */
int gmb_db_dbf_set_order_by_name(int64_t h, const char* name)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    int i;
    if (!hh || !hh->u.dbf.engine || !name || !*name) return GMB_DB_ERR;
    for (i = 0; i < hh->u.dbf.index_count; i++) {
        const char* p = hh->u.dbf.index_path[i];
        const char* b = p ? strrchr(p, '/') : NULL;
        const char* base = b ? b + 1 : p;
        char stem[1024];
        size_t sl;
        if (!base || !*base) continue;
        snprintf(stem, sizeof(stem), "%s", base);
        sl = strlen(stem);
        /* Il nome puo' arrivare come path completo, basename, basename con estensione o
         * SOLO stem. Prima si toglieva solo ".ntx": `SET ORDER TO "<stem>"` su un .ndx/.cdx
         * non trovava l'indice (il P-Code non prova le varianti, il servizio IL si') e
         * l'ordine restava quello precedente in silenzio (§ sample DbfIndexNtxNdx). */
        {
            const char* dot = strrchr(stem, '.');
            if (dot && (strcasecmp(dot, ".ntx") == 0 || strcasecmp(dot, ".ndx") == 0
                        || strcasecmp(dot, ".cdx") == 0 || strcasecmp(dot, ".mdx") == 0)) {
                sl = (size_t)(dot - stem);
                stem[sl] = 0;
            }
        }
        {
            /* I TAG di un compound (.mdx/.cdx) si cercano per NOME TAG, non per file:
             * `SET ORDER TO "BY_SHAPE"` / `CLOSE INDEX "BY_SHAPE"`. */
            const IndexHandle* ih = DbfEngine_GetIndex(hh->u.dbf.engine, i);
            const char* hname = ih ? IndexHandle_get_Name(ih) : NULL;
        if ((p && strcasecmp(name, p) == 0) || strcasecmp(name, base) == 0
            || strcasecmp(name, stem) == 0 || (hname && strcasecmp(name, hname) == 0)) {
            if (DbfEngine_SetActiveOrderNumber(hh->u.dbf.engine, i + 1) != GMB_DB_OK) return GMB_DB_ERR;
            hh->u.dbf.active_order = i + 1;
            gmb_dbf_sync(hh);
            return GMB_DB_OK;
        }
        }
    }
    gmb_db_set_err("index not found");
    return GMB_DB_NOTFOUND;
}

static int dbf_seek_raw(int64_t h, const char* key);

/* SEEK pubblico: dopo il posizionamento propaga le RELAZIONI (padre -> figli -> nipoti),
 * come GO/SKIP. Prima un SEEK sul padre non riposizionava i figli. */
int gmb_db_dbf_seek(int64_t h, const char* key)
{
    int rc = dbf_seek_raw(h, key);
    if (rc == GMB_DB_OK) (void)gmb_db_dbf_sync_relations(h);
    return rc;
}

static int dbf_seek_raw(int64_t h, const char* key)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    DbfEngine* e;
    const IndexHandle* ih;
    uint8_t padded[256];
    int klen, ncopy;
    if (!hh || !hh->u.dbf.engine || !key) return GMB_DB_ERR;
    e = hh->u.dbf.engine;
    hh->u.dbf.found = 0;
    if (hh->u.dbf.active_order > 0) {
        ih = DbfEngine_GetIndex(e, hh->u.dbf.active_order - 1);
        klen = ih ? IndexHandle_get_KeyLength(ih) : 0;
        if (klen <= 0 || klen > (int)sizeof(padded)) return GMB_DB_ERR;
        ncopy = (int)strlen(key);
        if (ncopy > klen) ncopy = klen;
        {
            int kf = hh->u.dbf.index_key_field[hh->u.dbf.active_order - 1];
            char ftype = (kf >= 0 && kf < hh->u.dbf.field_count) ? hh->u.dbf.fields[kf].type : 0;
            if (ftype == 'I' || ftype == '+') {
                /* INTEGER: la chiave dell'indice sono i 4 byte BINARI del campo
                 * (eng_extract_field_key copia il record), quindi il testo di SEEK va
                 * convertito in int32 little-endian. Prima il seek su un campo INTEGER
                 * non trovava mai nulla (chiave testuale vs binaria): FOUND() falso e
                 * cursore a EOF. */
                int32_t iv;
                if (klen != 4) return GMB_DB_ERR;
                memset(padded, ' ', (size_t)klen);
                iv = (int32_t)strtol(key, NULL, 10);
                memcpy(padded, &iv, 4);
                if (DbfEngine_Seek(e, padded, klen) != GMB_DB_OK) {
                    gmb_dbf_sync(hh);
                    return GMB_DB_NOTFOUND;
                }
                gmb_dbf_sync(hh);
                return hh->u.dbf.found ? GMB_DB_OK : GMB_DB_NOTFOUND;
            }
            if (ftype != 0) {
                /* Campo singolo: numerici RIGHT-aligned, testo left-aligned. */
                int numeric = ftype != 'C' && ftype != 'M';
                memset(padded, ' ', (size_t)klen);
                if (numeric) memcpy(padded + (klen - ncopy), key, (size_t)ncopy);
                else memcpy(padded, key, (size_t)ncopy);
                if (DbfEngine_Seek(e, padded, klen) != GMB_DB_OK) {
                    gmb_dbf_sync(hh);
                    return GMB_DB_NOTFOUND;
                }
                gmb_dbf_sync(hh);
                return hh->u.dbf.found ? GMB_DB_OK : GMB_DB_NOTFOUND;
            }
        }
        /* ESPRESSIONE (nessun campo singolo, es. `STR(RECNO())`): l'allineamento dipende
         * dalla funzione che ha prodotto la chiave. Si prova LEFT e poi RIGHT (le chiavi
         * `STR(n)` scritte dal motore gestito sono allineate a destra, le nostre RECNO()
         * a sinistra). Prima le chiavi STR(...) di un indice esistente non si trovavano. */
        {
            int attempt;
            for (attempt = 0; attempt < 2; attempt++) {
                memset(padded, ' ', (size_t)klen);
                if (attempt == 0) memcpy(padded, key, (size_t)ncopy);
                else memcpy(padded + (klen - ncopy), key, (size_t)ncopy);
                if (DbfEngine_Seek(e, padded, klen) != GMB_DB_OK) {
                    gmb_dbf_sync(hh);
                    return GMB_DB_NOTFOUND;
                }
                gmb_dbf_sync(hh);
                if (hh->u.dbf.found) return GMB_DB_OK;
            }
        }
        return hh->u.dbf.found ? GMB_DB_OK : GMB_DB_NOTFOUND;
    }
    /* Clipper: senza ordine controllante SEEK fallisce (FOUND()=.F.); il primo indice
     * diventa controllante quando viene aperto/creato, mentre `SET ORDER TO 0` lo azzera.
     * Nessuna scansione lineare del file (il vecchio fallback sul campo 0 confrontava
     * l'ID con un testo). */
    hh->u.dbf.eof = 1;
    hh->u.dbf.recno = (int)hh->u.dbf.rec_count + 1;
    return GMB_DB_NOTFOUND;
}

int gmb_db_dbf_reindex(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    if (DbfEngine_Reindex(hh->u.dbf.engine) != GMB_DB_OK) return GMB_DB_ERR;
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

/* RDD CLOSE INDEX <name> / DbfEngine.CloseIndexFile: chiude l'indice e lo toglie dall'area.
 * Il motore C non l'aveva (solo creazione/apertura) mentre il gestito lo faceva: senza,
 * un indice chiuso restava controllante su VM/C e C99. */
int gmb_db_dbf_close_index(int64_t h, const char* name)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    int i, slot = -1;
    if (!hh || !hh->u.dbf.engine || !name || !*name) return GMB_DB_ERR;
    /* Trova lo slot: nome del file (con/senza estensione) o nome del tag. */
    for (i = 0; i < hh->u.dbf.index_count; i++) {
        const char* p = hh->u.dbf.index_path[i];
        const char* b = p ? strrchr(p, '/') : NULL;
        const char* base = b ? b + 1 : p;
        char stem[1024];
        size_t sl;
        if (!base || !*base) continue;
        snprintf(stem, sizeof(stem), "%s", base);
        sl = strlen(stem);
        /* Il nome puo' arrivare come path completo, basename, basename con estensione o
         * SOLO stem. Prima si toglieva solo ".ntx": `SET ORDER TO "<stem>"` su un .ndx/.cdx
         * non trovava l'indice (il P-Code non prova le varianti, il servizio IL si') e
         * l'ordine restava quello precedente in silenzio (§ sample DbfIndexNtxNdx). */
        {
            const char* dot = strrchr(stem, '.');
            if (dot && (strcasecmp(dot, ".ntx") == 0 || strcasecmp(dot, ".ndx") == 0
                        || strcasecmp(dot, ".cdx") == 0 || strcasecmp(dot, ".mdx") == 0)) {
                sl = (size_t)(dot - stem);
                stem[sl] = 0;
            }
        }
        {
            /* I TAG di un compound (.mdx/.cdx) si cercano per NOME TAG, non per file:
             * `SET ORDER TO "BY_SHAPE"` / `CLOSE INDEX "BY_SHAPE"`. */
            const IndexHandle* ih = DbfEngine_GetIndex(hh->u.dbf.engine, i);
            const char* hname = ih ? IndexHandle_get_Name(ih) : NULL;
        if ((p && strcasecmp(name, p) == 0) || strcasecmp(name, base) == 0
            || strcasecmp(name, stem) == 0 || (hname && strcasecmp(name, hname) == 0)) { slot = i; break; }
        }
    }
    if (slot < 0) return GMB_DB_NOTFOUND;
    {
        const IndexHandle* ih = DbfEngine_GetIndex(hh->u.dbf.engine, slot);
        const char* nm = ih ? IndexHandle_get_Name(ih) : NULL;
        if (!nm || DbfEngine_CloseIndexName(hh->u.dbf.engine, nm) != GMB_DB_OK)
            return GMB_DB_ERR;
    }
    if (slot + 1 < hh->u.dbf.index_count) {
        int move = hh->u.dbf.index_count - slot - 1;
        memmove(&hh->u.dbf.index_path[slot], &hh->u.dbf.index_path[slot + 1],
                (size_t)move * sizeof(hh->u.dbf.index_path[0]));
        memmove(&hh->u.dbf.index_key_field[slot], &hh->u.dbf.index_key_field[slot + 1],
                (size_t)move * sizeof(hh->u.dbf.index_key_field[0]));
        memmove(&hh->u.dbf.index_key_len[slot], &hh->u.dbf.index_key_len[slot + 1],
                (size_t)move * sizeof(hh->u.dbf.index_key_len[0]));
    }
    hh->u.dbf.index_count--;
    if (hh->u.dbf.active_order - 1 == slot)
        hh->u.dbf.active_order = hh->u.dbf.index_count > 0 ? 1 : 0;
    else if (hh->u.dbf.active_order - 1 > slot)
        hh->u.dbf.active_order--;
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}
