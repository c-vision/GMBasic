/* IsamUndoLog.c — WAL di UNDO per le transazioni ISAM del motore C.
 *
 * PROBLEMA. Le transazioni tenengono l'undo SOLO in memoria (undoGridOff/undoHeapOff):
 * se il processo muore a metà transazione, alla riapertura i record non committati
 * restano nel file (atomicità violata; misurato: BEGIN + 1000 insert + _exit →
 * count=1100). Inoltre il motore faceva solo `fflush`, mai `fsync`: un blackout può
 * perdere/corruttare anche i commit.
 *
 * SOLUZIONE. Undo log su file `<db>.undo` (nome distinto dal `.wal` del motore
 * gestito, che ha un formato diverso e non va toccato):
 *   - a BEGIN si crea il log con il magic;
 *   - PRIMA di ogni scrittura nel DB (record, header, pagine B+, spostamento heap)
 *     si appendono i byte VECCHI della regione [offset, offset+len) (len=0 se la
 *     regione è oltre la EOF: non c'è nulla da ripristinare);
 *   - a COMMIT: fsync del DB (fatto da Engine_Commit), poi marker di commit nel log
 *     e unlink; a ROLLBACK: undo in memoria + unlink;
 *   - all'APERTURA, se il log esiste ed è nostro: si riapplicano le voci in ordine
 *     INVERSO e si elimina il log. Un marker di commit come ultima voce = transazione
 *     committata (il DB era già fsyncato) → niente undo, solo unlink.
 *
 * Un crash durante l'append lascia un'ultima voce parziale: si scarta (la scrittura
 * nel DB avviene DOPO l'append, quindi non c'è nulla da annullare per quella voce).
 *
 * Formato (little-endian): magic "GMBUND1\0" | { int64 off; int32 len; uint32 crc32;
 * bytes[len] }...  len = -1 → marker di commit.
 */
#include "gmb_db_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif
#include <sys/stat.h>

#define UNDO_MAGIC "GMBUND1\0"
#define UNDO_MAGIC_LEN 8
#define UNDO_MAX_ENTRY (256 * 1024 * 1024) /* una singola regione: 256 MB */
#define UNDO_MAX_TOTAL (1024LL * 1024 * 1024) /* undo totale in memoria: 1 GB */

/* Set degli OFFSET già fotografati nella transazione: la prima immagine di una
 * regione è quella PRE-transazione, quindi le successive si possono saltare. Senza
 * dedup ogni insert riloggava la pagina B+ intera (4 KB): WAL enorme e lento. */
typedef struct { int64_t* keys; uint8_t* used; size_t cap, n; } undo_seen_t;

static int seen_init(undo_seen_t** out)
{
    undo_seen_t* s = (undo_seen_t*)calloc(1, sizeof(*s));
    if (!s) return 0;
    s->cap = 256;
    s->keys = (int64_t*)malloc(s->cap * sizeof(int64_t));
    s->used = (uint8_t*)calloc(s->cap, 1);
    if (!s->keys || !s->used) { free(s->keys); free(s->used); free(s); return 0; }
    *out = s;
    return 1;
}
static void seen_free(undo_seen_t** sp)
{
    undo_seen_t* s = *sp;
    if (!s) return;
    free(s->keys);
    free(s->used);
    free(s);
    *sp = NULL;
}
/* 1 = nuovo (da loggare), 0 = già visto */
static int seen_add(undo_seen_t* s, int64_t k)
{
    size_t mask, i;
    if (!s) return 1;
    mask = s->cap - 1;
    if ((s->n + 1) * 10 >= s->cap * 7) {
        size_t nc = s->cap * 2, j;
        int64_t* nk = (int64_t*)malloc(nc * sizeof(int64_t));
        uint8_t* nu = (uint8_t*)calloc(nc, 1);
        if (!nk || !nu) { free(nk); free(nu); return 1; }
        for (j = 0; j < s->cap; j++)
            if (s->used[j]) {
                size_t p = (size_t)((uint64_t)s->keys[j] * 11400714819323198485ull) & (nc - 1);
                while (nu[p]) p = (p + 1) & (nc - 1);
                nu[p] = 1;
                nk[p] = s->keys[j];
            }
        free(s->keys); free(s->used);
        s->keys = nk; s->used = nu; s->cap = nc;
        mask = nc - 1;
    }
    i = (size_t)((uint64_t)k * 11400714819323198485ull) & mask;
    while (s->used[i]) {
        if (s->keys[i] == k) return 0;
        i = (i + 1) & mask;
    }
    s->used[i] = 1;
    s->keys[i] = k;
    s->n++;
    return 1;
}

typedef struct {
    int64_t off;
    int32_t len;
    const uint8_t* data; /* punta dentro il buffer del file WAL */
} undo_ent_t;

static void undo_path(const char* dbPath, char* out, int cap)
{
    int n;
    if (!out || cap <= 0) return;
    out[0] = 0;
    if (!dbPath || !dbPath[0]) return;
    snprintf(out, (size_t)cap, "%s", dbPath);
    n = (int)strlen(out);
    if (n + 6 < cap) strcat(out, ".undo");
}

static uint32_t undo_crc(const uint8_t* p, int n)
{
    uint32_t c = 2166136261u;
    int i;
    for (i = 0; i < n; i++) { c ^= p[i]; c *= 16777619u; }
    return c;
}

int IsamUndoLog_Begin(IsamFileHandle* self)
{
    char path[1080];
    if (!self || IsamMemPath_IsMemPath(self->FilePath)) return GMB_DB_OK;
    if (self->undoFp) return GMB_DB_OK;
    undo_path(self->FilePath, path, (int)sizeof(path));
    self->undoFp = fopen(path, "wb");
    if (!self->undoFp) return GMB_DB_ERR;
    if (fwrite(UNDO_MAGIC, 1, UNDO_MAGIC_LEN, self->undoFp) != UNDO_MAGIC_LEN ||
        fflush(self->undoFp) != 0) {
        fclose(self->undoFp);
        self->undoFp = NULL;
        return GMB_DB_ERR;
    }
    self->undoBytes = 0;
    seen_free((undo_seen_t**)&self->undoSeen);
    if (!seen_init((undo_seen_t**)&self->undoSeen)) {
        fclose(self->undoFp);
        self->undoFp = NULL;
        return GMB_DB_ERR;
    }
    return GMB_DB_OK;
}

/* Appende i byte VECCHI della regione [off, off+len). Da chiamare PRIMA della
 * scrittura. Fuori da una transazione è un no-op. */
int IsamUndoLog_Log(IsamFileHandle* self, int64_t off, int len)
{
    uint8_t* old;
    int64_t fileLen;
    int32_t l;
    uint32_t crc;
    struct stat st;
    if (!self || IsamMemPath_IsMemPath(self->FilePath)) return GMB_DB_OK;
    if (!self->hasTxSnapshot || !self->undoFp) return GMB_DB_OK;
    if (off < 0 || len < 0) return GMB_DB_ERR;
    if (len > UNDO_MAX_ENTRY) return GMB_DB_ERR;
    if (self->undoBytes + len + 24 > UNDO_MAX_TOTAL) return GMB_DB_ERR;
    if (!seen_add((undo_seen_t*)self->undoSeen, off)) return GMB_DB_OK; /* già fotografato */
    if (fstat(fileno(self->fs), &st) != 0) return GMB_DB_ERR;
    fileLen = (int64_t)st.st_size;
    l = (int32_t)len;
    if ((int64_t)off + l > fileLen) {
        int64_t avail = fileLen > off ? fileLen - off : 0;
        l = avail > 0 ? (int32_t)avail : 0; /* oltre la EOF: nulla da ripristinare */
    }
    old = l > 0 ? (uint8_t*)malloc((size_t)l) : NULL;
    if (l > 0) {
        if (!old) return GMB_DB_ERR;
        if (IsamFileHandle_ReadBytesAt(self, off, old, l) != GMB_DB_OK) { free(old); return GMB_DB_ERR; }
    }
    crc = undo_crc(old, l);
    {
        uint8_t hdr[8 + 4 + 4];
        int64_t o = off;
        int i;
        for (i = 0; i < 8; i++) hdr[i] = (uint8_t)((uint64_t)o >> (8 * i));
        for (i = 0; i < 4; i++) hdr[8 + i] = (uint8_t)((uint32_t)l >> (8 * i));
        for (i = 0; i < 4; i++) hdr[12 + i] = (uint8_t)(crc >> (8 * i));
        if (fwrite(hdr, 1, sizeof(hdr), self->undoFp) != sizeof(hdr) ||
            (l > 0 && fwrite(old, 1, (size_t)l, self->undoFp) != (size_t)l) ||
            fflush(self->undoFp) != 0) {
            free(old);
            return GMB_DB_ERR;
        }
    }
    free(old);
    self->undoBytes += (int64_t)l + 16;
    return GMB_DB_OK;
}

/* COMMIT: marker (l'Engine ha già fatto fsync del DB) e rimozione del log. */
int IsamUndoLog_Commit(IsamFileHandle* self)
{
    char path[1080];
    uint8_t hdr[8 + 4 + 4];
    int i;
    if (!self || !self->undoFp) return GMB_DB_OK;
    memset(hdr, 0, sizeof(hdr));
    for (i = 0; i < 4; i++) hdr[8 + i] = 0xFF; /* len = -1: marker */
    fwrite(hdr, 1, sizeof(hdr), self->undoFp);
    fflush(self->undoFp);
    fclose(self->undoFp);
    self->undoFp = NULL;
    self->undoBytes = 0;
    seen_free((undo_seen_t**)&self->undoSeen);
    undo_path(self->FilePath, path, (int)sizeof(path));
    unlink(path);
    return GMB_DB_OK;
}

/* ABORT (rollback già applicato in memoria, o errore): chiude ed elimina il log. */
void IsamUndoLog_Abort(IsamFileHandle* self)
{
    char path[1080];
    if (!self) return;
    if (self->undoFp) { fclose(self->undoFp); self->undoFp = NULL; }
    self->undoBytes = 0;
    seen_free((undo_seen_t**)&self->undoSeen);
    if (IsamMemPath_IsMemPath(self->FilePath)) return;
    undo_path(self->FilePath, path, (int)sizeof(path));
    unlink(path);
}

/* Chiusura con transazione ANCORA APERTA (close/dispose senza commit): il log NON
 * viene eliminato, così la prossima apertura annulla la transazione. */
void IsamUndoLog_CloseKeep(IsamFileHandle* self)
{
    if (!self) return;
    if (self->undoFp) { fflush(self->undoFp); fclose(self->undoFp); self->undoFp = NULL; }
    self->undoBytes = 0;
    seen_free((undo_seen_t**)&self->undoSeen);
}

/* RECOVERY all'apertura: se esiste `<db>.undo` con il nostro magic, riapplica le
 * voci in ordine inverso (undo) e rimuove il log. Ritorna GMB_DB_OK anche se non
 * c'è nulla da fare. Un log con magic sconosciuto NON viene toccato. */
int IsamUndoLog_Recover(const char* dbPath)
{
    char path[1080];
    FILE* f;
    FILE* db = NULL;
    uint8_t* buf = NULL;
    long sz;
    undo_ent_t* ents = NULL;
    int nEnt = 0, capEnt = 0, i;
    int64_t pos;
    int rc = GMB_DB_OK;
    if (!dbPath || IsamMemPath_IsMemPath(dbPath)) return GMB_DB_OK;
    undo_path(dbPath, path, (int)sizeof(path));
    f = fopen(path, "rb");
    if (!f) return GMB_DB_OK;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return GMB_DB_OK; }
    sz = ftell(f);
    if (sz <= UNDO_MAGIC_LEN) { fclose(f); unlink(path); return GMB_DB_OK; }
    if (sz > (long)UNDO_MAX_TOTAL + UNDO_MAX_ENTRY) { fclose(f); return GMB_DB_ERR; }
    rewind(f);
    buf = (uint8_t*)malloc((size_t)sz);
    if (!buf) { fclose(f); return GMB_DB_ERR; }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { free(buf); fclose(f); return GMB_DB_ERR; }
    fclose(f);
    if (memcmp(buf, UNDO_MAGIC, UNDO_MAGIC_LEN) != 0) { free(buf); return GMB_DB_OK; }
    /* raccoglie le voci VALIDE (si ferma alla prima parziale/corrotta) */
    pos = UNDO_MAGIC_LEN;
    while (pos + 16 <= sz) {
        int64_t off = 0;
        int32_t len = 0;
        uint32_t crc = 0;
        for (i = 0; i < 8; i++) off |= (int64_t)((uint64_t)buf[pos + i] << (8 * i));
        for (i = 0; i < 4; i++) len |= (int32_t)((uint32_t)buf[pos + 8 + i] << (8 * i));
        for (i = 0; i < 4; i++) crc |= (uint32_t)buf[pos + 12 + i] << (8 * i);
        if (len == -1) { /* marker: transazione committata, il resto non serve */
            nEnt = -1;
            break;
        }
        if (len < 0 || len > UNDO_MAX_ENTRY) break;
        if (pos + 16 + len > sz) break;
        if (undo_crc(buf + pos + 16, len) != crc) break;
        if (nEnt == capEnt) {
            int nc = capEnt ? capEnt * 2 : 64;
            undo_ent_t* ne = (undo_ent_t*)realloc(ents, (size_t)nc * sizeof(undo_ent_t));
            if (!ne) { rc = GMB_DB_ERR; goto done; }
            ents = ne;
            capEnt = nc;
        }
        ents[nEnt].off = off;
        ents[nEnt].len = len;
        ents[nEnt].data = buf + pos + 16;
        nEnt++;
        pos += 16 + len;
    }
    /* applica in ordine INVERSO (ultima scrittura = prima da annullare) */
    db = fopen(dbPath, "r+b");
    if (!db) { rc = GMB_DB_ERR; goto done; }
    for (i = nEnt - 1; i >= 0; i--) {
        if (ents[i].len > 0) {
            fseek(db, (long)ents[i].off, SEEK_SET);
            if ((int)fwrite(ents[i].data, 1, (size_t)ents[i].len, db) != ents[i].len) { rc = GMB_DB_ERR; break; }
        }
    }
    if (rc == GMB_DB_OK) {
        if (fflush(db) != 0
#if defined(_WIN32)
            || _commit(_fileno(db)) != 0
#else
            || fsync(fileno(db)) != 0
#endif
        ) rc = GMB_DB_ERR;
    }
    fclose(db);
    if (rc == GMB_DB_OK) unlink(path);
done:
    free(ents);
    free(buf);
    return rc;
}
