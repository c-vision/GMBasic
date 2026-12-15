/* gmb_3d_terrain_src.c — P10.5/P10.6: lettori MBTiles/TMS/XYZ e cache su disco.
 *
 * Il percorso di un tile è uno solo, qualunque sia la sorgente:
 *
 *   cache (blob + sidecar)  →  sorgente (file o riga SQLite)  →  decodifica PNG
 *   →  quote sui nodi del tile
 *
 * La cache è la stessa per tutti e tre i backend, quindi MBTiles non ha un
 * percorso «speciale»: il blob della riga si scrive come qualsiasi altro. La
 * decodifica legge da memoria (`png_decode`), quindi non serve un file
 * temporaneo — la cache è un'ottimizzazione, non un requisito.
 *
 * Perché un file a parte: `gmb_3d_terrain.c` è già oltre il limite del §0quater
 * (dispatcher del terreno): lettori e cache sono un dominio con stato proprio
 * (SQLite, filesystem, contatori) e stanno meglio separati.
 */
#include "gmb_3d_terrain_src.h"
#include "gmb_3d_terrain_internal.h"
#include "gmb_3d_internal.h"
#include "gmb_graphics_internal.h"
#include "gmb_fetch.h"   /* P10.7: trasporto HTTP `gmb_fetch_curl` per le sorgenti remote */
#include "gmb_runtime.h" /* P11.9: parser JSON condiviso */

#include <ctype.h>
#include <dirent.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include <sqlite3.h>

#define SRC_PATH_MAX     1024
#define SRC_EXT_MAX      8
#define SRC_NEG_TTL      86400      /* 24 h: dopo, un tile assente si richiede */
#define SRC_PRUNE_WRITES 64
#define SRC_PRUNE_MAX    8192       /* file considerati per potatura */
#define SRC_HTTP_TIMEOUT    10      /* s: connessione di un tile (rete locale/LAN) */
#define SRC_HTTP_LOW_SPEED  512     /* B/s: sotto questa soglia è uno stallo */
#define SRC_HTTP_STALL_S    20      /* s di stallo prima di dichiararlo */
#define SRC_HTTP_MAX_BYTES  (64u * 1024u * 1024u) /* nessun tile è più grande di 64 MB */
#define SRC_PREFIX_MAGIC 2166136261u

/* ── stato ──────────────────────────────────────────────────────────────── */

static struct {
    int      kind;                 /* GMB_TERRAIN_SRC_* */
    char     path[SRC_PATH_MAX];   /* file, cartella o template */
    char     ext[SRC_EXT_MAX];     /* estensione dei blob ("png") */
    int      encoding;             /* 0 grigio, 1 terrarium, 2 terrain-rgb */
    double   scale;                /* moltiplicatore del grigio (encoding 0) */
    char     cache_dir[SRC_PATH_MAX];
    double   cache_mb;             /* 0 = cache spenta */
    int      offline;
    long     hit, miss, notfound;
    double   bytes;                /* blob + sidecar in cache */
    int      net_failed;           /* una lettura HTTP è fallita (rete/server) */
    sqlite3* db;                   /* MBTiles, aperto alla prima lettura */
    int      writes;              /* scritture dall'ultima potatura */
} g_src = {
    .kind = GMB_TERRAIN_SRC_NONE,
    .encoding = 2,          /* terrain-rgb: il default delle heightmap RGB */
    .scale = 1.0
};

/* ── utilità ────────────────────────────────────────────────────────────── */

static uint32_t src_crc32(const unsigned char* p, size_t n)
{
    static uint32_t table[256];
    static int ready = 0;
    if (!ready)
    {
        for (uint32_t i = 0; i < 256; i++)
        {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
        ready = 1;
    }
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) crc = table[(crc ^ p[i]) & 0xFFu] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

/* Hash della sorgente: nome della cartella di cache. Cambiare percorso o tipo di
 * sorgente è un'altra cache (due terreni diversi non si mescolano). */
static uint32_t src_hash(void)
{
    uint32_t h = SRC_PREFIX_MAGIC;
    const char* p = g_src.path;
    for (; *p; p++) { h ^= (uint32_t)(unsigned char)*p; h *= 16777619u; }
    h ^= (uint32_t)g_src.kind;
    h *= 16777619u;
    return h;
}

static void src_copy(char* dst, size_t cap, const char* s)
{
    if (cap == 0) return;
    if (s == NULL) s = "";
    size_t n = strlen(s);
    if (n >= cap) n = cap - 1;
    memcpy(dst, s, n);
    dst[n] = '\0';
}

/* mkdir -p della cartella che contiene `file`: la cache crea i suoi livelli. */
static void src_mkdirs_for(const char* file)
{
    char tmp[SRC_PATH_MAX];
    src_copy(tmp, sizeof(tmp), file);
    for (char* p = tmp + 1; *p; p++)
    {
        if (*p != '/') continue;
        *p = '\0';
        mkdir(tmp, 0755);
        *p = '/';
    }
}

/* Estensione del template: testo dopo l'ultimo punto dell'ultima componente. */
static void src_ext_from_path(const char* path)
{
    src_copy(g_src.ext, sizeof(g_src.ext), "png");
    const char* slash = strrchr(path, '/');
    const char* dot = strrchr(path, '.');
    if (dot == NULL || (slash != NULL && dot < slash)) return;
    const char* e = dot + 1;
    size_t n = strlen(e);
    if (n == 0 || n >= SRC_EXT_MAX) return;
    for (size_t i = 0; i < n; i++)
        if (!isalnum((unsigned char)e[i])) return;
    src_copy(g_src.ext, sizeof(g_src.ext), e);
}

/* ── percorsi ───────────────────────────────────────────────────────────── */

/* Sostituisce {z} {x} {y} {flipY} {ext} nel template. */
static void src_expand(const char* tpl, int lod, int x, int y, char* out, size_t cap)
{
    size_t k = 0;
    const int flip = (1 << lod) - 1 - y;
    for (const char* p = tpl; *p && k + 1 < cap; )
    {
        if (*p == '{')
        {
            const char* close = strchr(p, '}');
            if (close != NULL)
            {
                const size_t n = (size_t)(close - p - 1);
                char var[16];
                char num[24];
                const char* rep = NULL;
                if (n < sizeof(var))
                {
                    memcpy(var, p + 1, n);
                    var[n] = '\0';
                    if (strcmp(var, "z") == 0)      { snprintf(num, sizeof(num), "%d", lod); rep = num; }
                    else if (strcmp(var, "x") == 0) { snprintf(num, sizeof(num), "%d", x); rep = num; }
                    else if (strcmp(var, "y") == 0) { snprintf(num, sizeof(num), "%d", y); rep = num; }
                    else if (strcmp(var, "flipY") == 0) { snprintf(num, sizeof(num), "%d", flip); rep = num; }
                    else if (strcmp(var, "ext") == 0)   rep = g_src.ext;
                }
                if (rep != NULL)
                {
                    for (const char* q = rep; *q && k + 1 < cap; q++) out[k++] = *q;
                    p = close + 1;
                    continue;
                }
            }
        }
        out[k++] = *p++;
    }
    out[k] = '\0';
}

/* Template effettivo: una cartella (o un URL senza `{`) diventa
 * `dir/{z}/{x}/{flipY}.{ext}` per TMS e `dir/{z}/{x}/{y}.{ext}` per XYZ (le due
 * convenzioni del piano). Lo `/` finale non si raddoppia: vale anche per gli
 * URL, dove `https://host/tiles/` è la forma naturale. */
static void src_template(char* out, size_t cap)
{
    if (strchr(g_src.path, '{') != NULL) { src_copy(out, cap, g_src.path); return; }
    const size_t n = strlen(g_src.path);
    const char* sep = (n > 0 && g_src.path[n - 1] == '/') ? "" : "/";
    if (g_src.kind == GMB_TERRAIN_SRC_TMS)
        snprintf(out, cap, "%s%s{z}/{x}/{flipY}.{ext}", g_src.path, sep);
    else
        snprintf(out, cap, "%s%s{z}/{x}/{y}.{ext}", g_src.path, sep);
}

/* Sorgente HTTP(S) (P10.7): stesso XYZ/TMS, ma il tile arriva dalla rete. */
static int src_is_http(const char* p)
{
    return p != NULL && (strncmp(p, "http://", 7) == 0 || strncmp(p, "https://", 8) == 0);
}

static void src_cache_paths(int lod, int x, int y,
                            char* blob, size_t cb, char* side, size_t cs,
                            char* none, size_t cn)
{
    snprintf(blob, cb, "%s/%08x/g0/%d/%d/%d.%s",
             g_src.cache_dir, (unsigned)src_hash(), lod, x, y, g_src.ext);
    snprintf(side, cs, "%s/%08x/g0/%d/%d/%d.k",
             g_src.cache_dir, (unsigned)src_hash(), lod, x, y);
    snprintf(none, cn, "%s/%08x/g0/%d/%d/%d.none",
             g_src.cache_dir, (unsigned)src_hash(), lod, x, y);
}

/* ── file piccoli: lettura e scrittura atomica ──────────────────────────── */

static unsigned char* src_read_file(const char* path, size_t* len)
{
    FILE* f = fopen(path, "rb");
    if (f == NULL) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n <= 0 || n > 64 * 1024 * 1024) { fclose(f); return NULL; }
    rewind(f);
    unsigned char* b = (unsigned char*)malloc((size_t)n);
    if (b == NULL) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
    fclose(f);
    *len = (size_t)n;
    return b;
}

/* Scrive `data` in `path` via `tmp.<pid>` + rename: un `.tmp` orfano non è mai
 * un hit, e un lettore concorrente vede il blob vecchio o quello nuovo. */
static int src_write_atomic(const char* path, const unsigned char* data, size_t len)
{
    char tmp[SRC_PATH_MAX + 32];
    snprintf(tmp, sizeof(tmp), "%s.tmp.%ld", path, (long)getpid());
    src_mkdirs_for(path);
    FILE* f = fopen(tmp, "wb");
    if (f == NULL) return -1;
    const int ok = fwrite(data, 1, len, f) == len;
    if (fclose(f) != 0 || !ok) { remove(tmp); return -1; }
    if (rename(tmp, path) != 0) { remove(tmp); return -1; }
    return 0;
}

/* ── cache: sidecar, hit, potatura ──────────────────────────────────────── */

static int src_cache_on(void)
{
    return g_src.cache_dir[0] != '\0' && g_src.cache_mb > 0.0;
}

static void src_side_write(const char* side, size_t len, uint32_t crc, long used)
{
    char body[160];
    const int n = snprintf(body, sizeof(body), "%lu %u %s %d %ld\n",
                           (unsigned long)len, (unsigned)crc, g_src.ext,
                           g_src.encoding, used);
    if (n > 0) src_write_atomic(side, (const unsigned char*)body, (size_t)n);
}

/* Sidecar leggibile e coerente: lunghezza e CRC devono combaciare col blob. */
static int src_side_check(const char* side, size_t len, uint32_t crc)
{
    char buf[192];
    FILE* f = fopen(side, "rb");
    if (f == NULL) return 0;
    const size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';
    unsigned long slen = 0;
    unsigned scrc = 0;
    char ext[SRC_EXT_MAX] = {0};
    int enc = 0;
    long used = 0;
    if (sscanf(buf, "%lu %u %7s %d %ld", &slen, &scrc, ext, &enc, &used) != 5) return 0;
    return slen == (unsigned long)len && scrc == crc && enc == g_src.encoding;
}

static unsigned long src_now(void)
{
    time_t t = time(NULL);
    return t > 0 ? (unsigned long)t : 0;
}

/* Hit dalla cache: 1 = blob valido (malloc'd in *out), 0 = niente. */
static int src_cache_hit(int lod, int x, int y, unsigned char** out, size_t* len)
{
    char blob[SRC_PATH_MAX], side[SRC_PATH_MAX + 4], none[SRC_PATH_MAX + 8];
    src_cache_paths(lod, x, y, blob, sizeof(blob), side, sizeof(side), none, sizeof(none));
    unsigned char* data = src_read_file(blob, len);
    if (data == NULL) return 0;
    const uint32_t crc = src_crc32(data, *len);
    if (!src_side_check(side, *len, crc))
    {
        /* Corruzione: la coppia non è affidabile, si ricostruisce dalla sorgente. */
        free(data);
        remove(blob);
        remove(side);
        return 0;
    }
    src_side_write(side, *len, crc, (long)src_now());   /* LRU: istante d'uso */
    g_src.hit++;
    *out = data;
    return 1;
}

static int src_cache_negative(int lod, int x, int y)
{
    char blob[SRC_PATH_MAX], side[SRC_PATH_MAX + 4], none[SRC_PATH_MAX + 8];
    src_cache_paths(lod, x, y, blob, sizeof(blob), side, sizeof(side), none, sizeof(none));
    FILE* f = fopen(none, "rb");
    if (f == NULL) return 0;
    char buf[64];
    const size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';
    const long when = atol(buf);
    if (when <= 0 || (long)src_now() - when > SRC_NEG_TTL) { remove(none); return 0; }
    return 1;
}

static void src_cache_mark_missing(int lod, int x, int y)
{
    if (!src_cache_on()) return;
    char blob[SRC_PATH_MAX], side[SRC_PATH_MAX + 4], none[SRC_PATH_MAX + 8];
    src_cache_paths(lod, x, y, blob, sizeof(blob), side, sizeof(side), none, sizeof(none));
    char body[32];
    const int n = snprintf(body, sizeof(body), "%ld\n", (long)src_now());
    if (n > 0) src_write_atomic(none, (const unsigned char*)body, (size_t)n);
}

/* `SCENE TERRAIN CACHE dir$ [, MB]`: crea la cartella, ricalcola il conteggio e
 * pota subito. `MB 0` spegne la cache e svuota (è anche il modo deterministico
 * con cui un test riparte da zero). */
static unsigned long src_size_of(const char* path)
{
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    return (unsigned long)st.st_size;
}

typedef struct { char path[SRC_PATH_MAX + 16]; unsigned long size, when; int neg; } src_entry_t;

static void src_walk(const char* dir, src_entry_t* e, int* n, unsigned long* total)
{
    DIR* d = opendir(dir);
    if (d == NULL) return;
    struct dirent* de;
    while ((de = readdir(d)) != NULL && *n < SRC_PRUNE_MAX)
    {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
        char p[SRC_PATH_MAX + 16];
        snprintf(p, sizeof(p), "%s/%s", dir, de->d_name);
        struct stat st;
        if (stat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) { src_walk(p, e, n, total); continue; }
        const size_t nl = strlen(de->d_name);
        if (strstr(de->d_name, ".tmp.") != NULL
            || (nl > 2 && strcmp(de->d_name + nl - 2, ".k") == 0)) continue;
        src_entry_t* x = &e[(*n)++];
        src_copy(x->path, sizeof(x->path), p);
        x->size = (unsigned long)st.st_size;
        x->when = (unsigned long)st.st_mtime;
        x->neg = strstr(de->d_name, ".none") != NULL;
        *total += x->size;
    }
    closedir(d);
}

static int src_entry_cmp(const void* a, const void* b)
{
    const src_entry_t* x = (const src_entry_t*)a;
    const src_entry_t* y = (const src_entry_t*)b;
    if (x->when != y->when) return x->when < y->when ? -1 : 1;
    return strcmp(x->path, y->path);
}

static void src_cache_prune(void)
{
    if (g_src.cache_dir[0] == '\0') return;
    src_entry_t* e = (src_entry_t*)malloc(sizeof(src_entry_t) * SRC_PRUNE_MAX);
    if (e == NULL) return;
    int n = 0;
    unsigned long total = 0;
    src_walk(g_src.cache_dir, e, &n, &total);
    qsort(e, (size_t)n, sizeof(src_entry_t), src_entry_cmp);
    const unsigned long budget = (unsigned long)(g_src.cache_mb * 1024.0 * 1024.0);
    int neg = 0;
    for (int i = 0; i < n; i++) if (e[i].neg) neg++;
    for (int i = 0; i < n; i++)
    {
        const int too_big = total > budget;
        const int too_many_neg = e[i].neg && neg > 4096;
        if (!too_big && !too_many_neg) continue;
        remove(e[i].path);
        if (!e[i].neg)
        {
            /* Il sidecar di un blob potato non serve più. */
            char side[SRC_PATH_MAX + 32];
            src_copy(side, sizeof(side), e[i].path);
            char* dot = strrchr(side, '.');
            if (dot != NULL) { src_copy(dot, 8, ".k"); remove(side); }
        }
        total -= e[i].size;
        if (e[i].neg) neg--;
    }
    g_src.bytes = (double)total;
    free(e);
}

/* ── sorgente: MBTiles e TMS/XYZ ────────────────────────────────────────── */

static int src_db_open(void)
{
    if (g_src.db != NULL) return 0;
    if (g_src.path[0] == '\0') return -1;
    if (sqlite3_open_v2(g_src.path, &g_src.db,
                        SQLITE_OPEN_READONLY | SQLITE_OPEN_NOMUTEX, NULL) != SQLITE_OK)
    {
        sqlite3_close(g_src.db);
        g_src.db = NULL;
        return -1;
    }
    /* `metadata('format')` decide l'estensione dei blob (png/jpg): è il formato
     * in cui il file è stato scritto, non quello che speriamo. */
    sqlite3_stmt* st = NULL;
    if (sqlite3_prepare_v2(g_src.db, "SELECT value FROM metadata WHERE name='format'",
                           -1, &st, NULL) == SQLITE_OK)
    {
        if (sqlite3_step(st) == SQLITE_ROW)
        {
            const unsigned char* v = sqlite3_column_text(st, 0);
            if (v != NULL)
            {
                char f[SRC_EXT_MAX];
                src_copy(f, sizeof(f), (const char*)v);
                for (char* p = f; *p; p++) *p = (char)tolower((unsigned char)*p);
                if (f[0] != '\0') src_copy(g_src.ext, sizeof(g_src.ext), f);
            }
        }
        sqlite3_finalize(st);
    }
    return 0;
}

/* Riga MBTiles: `tile_row` è TMS (`2^z − 1 − y`), `y` della scena è XYZ. */
static int src_db_blob(int lod, int x, int y, unsigned char** out, size_t* len)
{
    if (src_db_open() != 0) return -1;
    sqlite3_stmt* st = NULL;
    if (sqlite3_prepare_v2(g_src.db,
            "SELECT tile_data FROM tiles WHERE zoom_level=?1 AND tile_column=?2 AND tile_row=?3",
            -1, &st, NULL) != SQLITE_OK)
        return -1;
    sqlite3_bind_int(st, 1, lod);
    sqlite3_bind_int(st, 2, x);
    sqlite3_bind_int(st, 3, (1 << lod) - 1 - y);
    int rc = 1;                       /* 1 = nessun dato */
    if (sqlite3_step(st) == SQLITE_ROW)
    {
        const void* b = sqlite3_column_blob(st, 0);
        const int n = sqlite3_column_bytes(st, 0);
        if (b != NULL && n > 0)
        {
            unsigned char* copy = (unsigned char*)malloc((size_t)n);
            if (copy != NULL) { memcpy(copy, b, (size_t)n); *out = copy; *len = (size_t)n; rc = 0; }
        }
    }
    sqlite3_finalize(st);
    return rc;
}

/* P10.7 — un tile via HTTP, in MEMORIA: il trasporto è quello di `gmb_fetch_curl`
 * (stessa gestione di redirect, timeout, stallo e messaggi del motore di
 * download), scritto in un `tmpfile()` così non nasce nessun percorso
 * temporaneo da indovinare, pulire o mettere in variabile d'ambiente.
 * 0 = pronto, 1 = assente (404/410: come un file che non c'è), -1 = errore. */
static int src_http_get(const char* url, unsigned char** out, size_t* len)
{
    *out = NULL;
    *len = 0;
    const gmb_fetch_transport* tr = gmb_fetch_transport_curl();
    if (tr == NULL)
    {
        g_src.net_failed = 1;
        gmb_3d_set_error("SCENE TERRAIN SOURCE: runtime senza libcurl — sorgente HTTP non leggibile");
        return -1;
    }
    FILE* f = tmpfile();
    if (f == NULL)
    {
        g_src.net_failed = 1;
        gmb_3d_set_error("SCENE TERRAIN SOURCE: temporaneo non apribile per lo scaricamento");
        return -1;
    }
    gmb_fetch_transfer t;
    memset(&t, 0, sizeof t);
    t.from = 0;
    t.connect_timeout = SRC_HTTP_TIMEOUT;
    t.low_speed_limit = SRC_HTTP_LOW_SPEED;
    t.low_speed_time = SRC_HTTP_STALL_S;
    char err[512];
    err[0] = '\0';
    const int rc = tr->get(tr->ctx, url, NULL, 0, 0, fileno(f), &t, err, sizeof err);
    if (rc != 0)
    {
        fclose(f);
        /* 404/410 = il tile non esiste: la stessa cosa di un file assente (cache
         * negativa, nessun errore). Tutto il resto è un errore ESPLICITO. */
        if (t.http_status == 404 || t.http_status == 410) return 1;
        g_src.net_failed = 1;
        gmb_3d_set_error(err[0] ? err
                                : "SCENE TERRAIN SOURCE: scaricamento del tile fallito");
        return -1;
    }
    if (fseek(f, 0, SEEK_END) != 0)
    {
        fclose(f);
        g_src.net_failed = 1;
        gmb_3d_set_error("SCENE TERRAIN SOURCE: risposta HTTP illeggibile");
        return -1;
    }
    const long sz = ftell(f);
    if (sz <= 0 || (unsigned long)sz > SRC_HTTP_MAX_BYTES)
    {
        fclose(f);
        g_src.net_failed = 1;
        gmb_3d_set_error("SCENE TERRAIN SOURCE: risposta HTTP vuota o troppo grande");
        return -1;
    }
    rewind(f);
    unsigned char* buf = (unsigned char*)malloc((size_t)sz);
    if (buf == NULL || fread(buf, 1, (size_t)sz, f) != (size_t)sz)
    {
        free(buf);
        fclose(f);
        g_src.net_failed = 1;
        gmb_3d_set_error("SCENE TERRAIN SOURCE: risposta HTTP troncata");
        return -1;
    }
    fclose(f);
    *out = buf;
    *len = (size_t)sz;
    return 0;
}

/* Legge il blob dalla sorgente configurata. 0 = pronto, 1 = assente, -1 = errore. */
static int src_read_source(int lod, int x, int y, unsigned char** out, size_t* len)
{
    if (g_src.kind == GMB_TERRAIN_SRC_MBTILES) return src_db_blob(lod, x, y, out, len);
    char tpl[SRC_PATH_MAX], path[SRC_PATH_MAX];
    src_template(tpl, sizeof(tpl));
    src_expand(tpl, lod, x, y, path, sizeof(path));
    if (src_is_http(g_src.path)) return src_http_get(path, out, len);
    unsigned char* b = src_read_file(path, len);
    if (b == NULL) return 1;
    *out = b;
    return 0;
}

/* Blob del tile: cache → sorgente → cache. 0 = pronto, 1 = nessun dato, -1 = errore. */
static int src_fetch(int lod, int x, int y, unsigned char** out, size_t* len)
{
    *out = NULL;
    *len = 0;
    if (src_cache_hit(lod, x, y, out, len)) return 0;
    if (src_cache_negative(lod, x, y)) { g_src.notfound++; return 1; }
    if (g_src.offline) { g_src.notfound++; return 1; }

    unsigned char* data = NULL;
    size_t n = 0;
    const int rc = src_read_source(lod, x, y, &data, &n);
    g_src.miss++;
    if (rc != 0)
    {
        if (rc > 0) src_cache_mark_missing(lod, x, y);
        return rc;
    }
    if (src_cache_on())
    {
        char blob[SRC_PATH_MAX], side[SRC_PATH_MAX + 4], none[SRC_PATH_MAX + 8];
        src_cache_paths(lod, x, y, blob, sizeof(blob), side, sizeof(side), none, sizeof(none));
        if (src_write_atomic(blob, data, n) == 0)
        {
            src_side_write(side, n, src_crc32(data, n), (long)src_now());
            g_src.bytes += (double)n + 24.0;
            if (++g_src.writes >= SRC_PRUNE_WRITES) { g_src.writes = 0; src_cache_prune(); }
        }
    }
    *out = data;
    *len = n;
    return 0;
}

/* ── decodifica: pixel → metri ──────────────────────────────────────────── */

static double src_pixel_z(uint32_t p)
{
    const double r = (double)((p >> 16) & 0xFFu);
    const double g = (double)((p >> 8) & 0xFFu);
    const double b = (double)(p & 0xFFu);
    if (g_src.encoding == 0) return r * (g_src.scale > 0.0 ? g_src.scale : 1.0);
    if (g_src.encoding == 1) return r * 256.0 + g + b / 256.0 - 32768.0;
    return (r * 65536.0 + g * 256.0 + b) * 0.1 - 10000.0;
}

/* Bilineare sul pixel; riga 0 dell'immagine = NORD, la griglia ha j=0 a SUD. */
static double src_sample(const uint32_t* px, int w, int h, double u, double v)
{
    double fx = u * (double)(w - 1);
    double fy = (1.0 - v) * (double)(h - 1);
    if (fx < 0.0) fx = 0.0;
    if (fy < 0.0) fy = 0.0;
    if (fx > (double)(w - 1)) fx = (double)(w - 1);
    if (fy > (double)(h - 1)) fy = (double)(h - 1);
    int x0 = (int)fx, y0 = (int)fy;
    if (x0 >= w - 1) x0 = w - 2;
    if (y0 >= h - 1) y0 = h - 2;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    const int x1 = x0 + 1 < w ? x0 + 1 : x0;
    const int y1 = y0 + 1 < h ? y0 + 1 : y0;
    const double tx = fx - (double)x0, ty = fy - (double)y0;
    const double z00 = src_pixel_z(px[(size_t)y0 * (size_t)w + (size_t)x0]);
    const double z10 = src_pixel_z(px[(size_t)y0 * (size_t)w + (size_t)x1]);
    const double z01 = src_pixel_z(px[(size_t)y1 * (size_t)w + (size_t)x0]);
    const double z11 = src_pixel_z(px[(size_t)y1 * (size_t)w + (size_t)x1]);
    return (z00 * (1.0 - tx) + z10 * tx) * (1.0 - ty)
         + (z01 * (1.0 - tx) + z11 * tx) * ty;
}

/* ── API ────────────────────────────────────────────────────────────────── */

static void src_close_db(void)
{
    if (g_src.db != NULL) { sqlite3_close(g_src.db); g_src.db = NULL; }
}

void gmb_terrain_src_cleared(void)
{
    src_close_db();
    g_src.kind = GMB_TERRAIN_SRC_NONE;
    g_src.path[0] = '\0';
    src_copy(g_src.ext, sizeof(g_src.ext), "png");
    g_src.encoding = 2;
    g_src.scale = 1.0;
    g_src.cache_dir[0] = '\0';
    g_src.cache_mb = 0.0;
    g_src.offline = 0;
    g_src.hit = g_src.miss = g_src.notfound = 0;
    g_src.bytes = 0.0;
    g_src.writes = 0;
    g_src.net_failed = 0;
}

/* P10.7 — l'errore di rete è «colloso»: lo alza la lettura del tile e lo
 * consuma il comando che l'ha provocata (UPDATE/TILE), che così fallisce invece
 * di lasciare un buco. Il messaggio resta in `gmb_3d_set_error` (una sede). */
int gmb_terrain_src_take_net_error(void)
{
    const int f = g_src.net_failed;
    g_src.net_failed = 0;
    return f;
}

int gmb_terrain_src_active(void)
{
    return g_src.kind != GMB_TERRAIN_SRC_NONE && g_src.path[0] != '\0';
}

int64_t gmb_terrain_src_set(int kind, const char* path)
{
    if (kind != GMB_TERRAIN_SRC_XYZ && kind != GMB_TERRAIN_SRC_TMS
        && kind != GMB_TERRAIN_SRC_MBTILES)
    {
        gmb_3d_set_error("SCENE TERRAIN SOURCE: kind mbtiles|tms|xyz");
        return GMB_3D_E_ARG;
    }
    if (path == NULL || *path == '\0')
    {
        gmb_3d_set_error("SCENE TERRAIN SOURCE: manca il percorso (file, cartella o template)");
        return GMB_3D_E_ARG;
    }
    if (strlen(path) >= SRC_PATH_MAX)
    {
        gmb_3d_set_error("SCENE TERRAIN SOURCE: percorso troppo lungo");
        return GMB_3D_E_ARG;
    }
    src_close_db();
    g_src.kind = kind;
    src_copy(g_src.path, sizeof(g_src.path), path);
    /* MBTiles: l'estensione la dice `metadata('format')`, non il nome del file. */
    if (kind == GMB_TERRAIN_SRC_MBTILES) src_copy(g_src.ext, sizeof(g_src.ext), "png");
    else src_ext_from_path(path);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

int64_t gmb_terrain_src_encoding(int64_t k, double scale)
{
    if (k < 0 || k > 2)
    {
        gmb_3d_set_error("SCENE TERRAIN ENCODING: 0 grigio, 1 terrarium, 2 terrain-rgb");
        return GMB_3D_E_ARG;
    }
    if (!(scale > 0.0) || scale > 1.0e6) scale = 1.0;
    g_src.encoding = (int)k;
    g_src.scale = scale;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

int64_t gmb_terrain_src_cache(const char* dir, double megabytes)
{
    if (dir == NULL || *dir == '\0')
    {
        gmb_3d_set_error("SCENE TERRAIN CACHE: manca la cartella");
        return GMB_3D_E_ARG;
    }
    if (strlen(dir) >= SRC_PATH_MAX)
    {
        gmb_3d_set_error("SCENE TERRAIN CACHE: percorso troppo lungo");
        return GMB_3D_E_ARG;
    }
    double mb = megabytes;
    if (mb < 0.0) mb = g_src.cache_mb > 0.0 ? g_src.cache_mb : 256.0;
    if (mb > 4096.0)
    {
        gmb_3d_set_error("SCENE TERRAIN CACHE: megabyte tra 0 e 4096");
        return GMB_3D_E_ARG;
    }
    src_copy(g_src.cache_dir, sizeof(g_src.cache_dir), dir);
    g_src.cache_mb = mb;
    src_mkdirs_for(g_src.cache_dir);
    mkdir(g_src.cache_dir, 0755);
    src_cache_prune();          /* `MB 0` svuota: stato deterministico per i test */
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

int64_t gmb_terrain_src_offline(int64_t on)
{
    g_src.offline = on != 0;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

int gmb_terrain_src_heights(int lod, int x, int y, double* h, int n,
                            double lon_w, double lon_e, double lat_n, double lat_s)
{
    if (h == NULL || n < 2) return -1;
    for (int i = 0; i < n * n; i++) h[i] = 0.0;
    if (!gmb_terrain_src_active()) return 1;

    unsigned char* blob = NULL;
    size_t blen = 0;
    const int rc = src_fetch(lod, x, y, &blob, &blen);
    if (rc != 0) return rc > 0 ? 1 : -1;

    uint32_t* px = NULL;
    int w = 0, hgt = 0;
    const int dec = png_decode(blob, blen, &px, &w, &hgt);
    free(blob);
    if (dec != 0 || px == NULL || w <= 0 || hgt <= 0)
    {
        free(px);
        /* P11.7: un blob presente ma illeggibile (PNG troncato o corrotto) è
         * un errore ESPLICITO, non un buco silenzioso come il tile assente. */
        gmb_3d_set_error("SCENE TERRAIN SOURCE: PNG non decodificabile o troncato");
        return -1;
    }

    const double lon_span = lon_e - lon_w;
    const double lat_span = lat_n - lat_s;
    for (int j = 0; j < n; j++)
    {
        const double v = (double)j / (double)(n - 1);
        for (int i = 0; i < n; i++)
        {
            const double u = (double)i / (double)(n - 1);
            const double lon = lon_w + lon_span * u;
            const double lat = lat_s + lat_span * v;
            const double uu = lon_span != 0.0 ? (lon - lon_w) / lon_span : 0.0;
            const double vv = lat_span != 0.0 ? (lat - lat_s) / lat_span : 0.0;
            h[j * n + i] = src_sample(px, w, hgt, uu, vv);
        }
    }
    free(px);
    return 0;
}

/* P11.7 — valore di quota → pixel RGB secondo l'encoding corrente. La
 * decodifica è `src_pixel_z`: qui si applica l'inverso, con arrotondamento al
 * passo dell'encoding e clamp ai limiti rappresentabili. */
static uint32_t src_encode_z(double z)
{
    if (g_src.encoding == 0)
    {
        const double s = g_src.scale > 0.0 ? g_src.scale : 1.0;
        double v = z / s;
        if (!(v > 0.0)) v = 0.0;
        if (v > 255.0) v = 255.0;
        const uint32_t c = (uint32_t)(v + 0.5);
        return 0xFF000000u | (c << 16) | (c << 8) | c;
    }
    const double off = g_src.encoding == 1 ? 32768.0 : 10000.0;
    const double mul = g_src.encoding == 1 ? 256.0 : 10.0;
    double q = (z + off) * mul;
    if (!(q > 0.0)) q = 0.0;
    if (q > 16777215.0) q = 16777215.0;
    const uint32_t u = (uint32_t)(q + 0.5);
    return 0xFF000000u | (u & 0xFFFFFFu);
}

int64_t gmb_terrain_src_baketile(int lod, int x, int y, const char* path,
                                 const double* h, int n)
{
    if (h == NULL || n < 2)
    {
        gmb_3d_set_error("SCENE TERRAIN BAKETILE: quote non valide");
        return GMB_3D_E_ARG;
    }
    char dest[SRC_PATH_MAX];
    if (path != NULL && *path != '\0')
    {
        if (strlen(path) >= SRC_PATH_MAX)
        {
            gmb_3d_set_error("SCENE TERRAIN BAKETILE: percorso troppo lungo");
            return GMB_3D_E_ARG;
        }
        src_copy(dest, sizeof(dest), path);
    }
    else
    {
        if (!gmb_terrain_src_active())
        {
            gmb_3d_set_error("SCENE TERRAIN BAKETILE: serve SOURCE xyz|tms o un path");
            return GMB_3D_E_ARG;
        }
        if (g_src.kind != GMB_TERRAIN_SRC_XYZ && g_src.kind != GMB_TERRAIN_SRC_TMS)
        {
            gmb_3d_set_error("SCENE TERRAIN BAKETILE: sorgente xyz|tms (o path esplicito)");
            return GMB_3D_E_ARG;
        }
        if (src_is_http(g_src.path))
        {
            gmb_3d_set_error("SCENE TERRAIN BAKETILE: sorgente HTTP non scrivibile (serve un path)");
            return GMB_3D_E_ARG;
        }
        char tpl[SRC_PATH_MAX];
        src_template(tpl, sizeof(tpl));
        src_expand(tpl, lod, x, y, dest, sizeof(dest));
    }
    uint32_t* px = (uint32_t*)malloc(sizeof(uint32_t) * (size_t)n * (size_t)n);
    if (px == NULL)
    {
        gmb_3d_set_error("SCENE TERRAIN BAKETILE: memoria per il tile");
        return GMB_3D_E_NOMEM;
    }
    for (int row = 0; row < n; row++)
    {
        /* Riga 0 del PNG = NORD; la griglia ha j=0 a SUD. */
        const int j = n - 1 - row;
        for (int col = 0; col < n; col++)
        {
            const double z = h[j * n + col];
            if (!isfinite(z))
            {
                free(px);
                gmb_3d_set_error("SCENE TERRAIN BAKETILE: quota non finita");
                return GMB_3D_E_ARG;
            }
            px[row * n + col] = src_encode_z(z);
        }
    }
    char tmp[SRC_PATH_MAX + 32];
    snprintf(tmp, sizeof(tmp), "%s.tmp.%ld", dest, (long)getpid());
    src_mkdirs_for(dest);
    if (save_png_rgb24(tmp, px, n, n) != 0)
    {
        free(px);
        remove(tmp);
        gmb_3d_set_error("SCENE TERRAIN BAKETILE: scrittura del PNG fallita");
        return GMB_3D_E_IO;
    }
    free(px);
    if (rename(tmp, dest) != 0)
    {
        remove(tmp);
        gmb_3d_set_error("SCENE TERRAIN BAKETILE: rename del tile fallito");
        return GMB_3D_E_IO;
    }
    size_t blen = 0;
    unsigned char* bytes = src_read_file(dest, &blen);
    if (bytes == NULL)
    {
        gmb_3d_set_error("SCENE TERRAIN BAKETILE: tile scritto ma non rileggibile");
        return GMB_3D_E_IO;
    }
    /* P11.7 — la cache è la stessa del lettore: blob + sidecar con il CRC NUOVO,
     * così la prossima lettura è un hit (e il CRC vecchio non la scarta). */
    if (src_cache_on() && gmb_terrain_src_active())
    {
        char blob[SRC_PATH_MAX], side[SRC_PATH_MAX + 4], none[SRC_PATH_MAX + 8];
        src_cache_paths(lod, x, y, blob, sizeof(blob), side, sizeof(side), none, sizeof(none));
        const unsigned long old = src_size_of(blob);
        if (src_write_atomic(blob, bytes, blen) == 0)
        {
            src_side_write(side, blen, src_crc32(bytes, blen), (long)src_now());
            remove(none);
            if (old == 0) g_src.bytes += (double)blen + 24.0;
            else g_src.bytes += (double)blen - (double)old;
        }
    }
    free(bytes);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

double gmb_terrain_src_stat(const char* key)
{
    if (key == NULL) return -1.0;
    if (strcmp(key, "hit") == 0) return (double)g_src.hit;
    if (strcmp(key, "miss") == 0) return (double)g_src.miss;
    if (strcmp(key, "bytes") == 0) return g_src.bytes;
    if (strcmp(key, "notfound") == 0) return (double)g_src.notfound;
    return -1.0;
}

/* ── P11.9 — tile vettoriali: GeoJSON (FeatureCollection) → SCENE LINE ──────
 *
 * Un file JSON con `features` (Point, LineString, Polygon) si proietta sul
 * rilievo del campo (quota = TERRAINZ; con GEOID on si somma N come ai vertici
 * dei tile) e diventa un NUOVO oggetto di soli segmenti, colore #FFDC40.
 * Tutto avviene in due passi: prima si valida e si proietta nell'array
 * temporaneo, poi si riserva e si accoda; un errore lascia la scena intatta.
 * Point = un segmento nullo (un punto); LineString = N-1 segmenti; Polygon =
 * gli anelli chiusi (N-1 segmenti se l'ultimo punto ripete il primo, altrimenti N
 * con il lato di chiusura). */

static int vec_fail(int rc, const char* fmt, ...)
{
    char msg[192];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    gmb_3d_set_error(msg);
    return rc;
}

typedef struct vec_segs {
    double* seg;            /* 6 double per segmento (x1,y1,z1,x2,y2,z2) */
    int n, cap;
} vec_segs_t;

static int vec_add(vec_segs_t* b, const double a[3], const double c[3])
{
    if (b->n >= GMB_SCENE_LINES_MAX)
        return vec_fail(GMB_3D_E_ARG, "SCENE TERRAIN VECTOR: troppi segmenti (limite %d)", GMB_SCENE_LINES_MAX);
    if (b->n >= b->cap)
    {
        int cap = b->cap ? b->cap * 2 : 64;
        if (cap > GMB_SCENE_LINES_MAX) cap = GMB_SCENE_LINES_MAX;
        double* p = (double*)realloc(b->seg, sizeof(double) * 6u * (size_t)cap);
        if (p == NULL) return vec_fail(GMB_3D_E_NOMEM, "SCENE TERRAIN VECTOR: memoria esaurita");
        b->seg = p;
        b->cap = cap;
    }
    double* d = b->seg + (size_t)b->n * 6u;
    memcpy(d, a, 3u * sizeof(double));
    memcpy(d + 3, c, 3u * sizeof(double));
    b->n++;
    return GMB_3D_OK;
}

/* Il parser JSON condiviso boxa gli array come OBJECT con type_name `list`. */
static int vec_is_list(gmb_val_t v)
{
    if (v.kind != GMB_TYPE_OBJECT) return 0;
    const char* t = gmb_obj_type(v);
    return t != NULL && strstr(t, "list") != NULL;
}

static int vec_pos(gmb_val_t pos, double out[3])
{
    if (!vec_is_list(pos) || gmb_val_length(pos) < 2)
        return vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: coordinates non valide (coppia lon, lat attesa)");
    gmb_val_t vx = gmb_val_index(pos, gmb_make_val_int(0));
    gmb_val_t vy = gmb_val_index(pos, gmb_make_val_int(1));
    if ((vx.kind != GMB_TYPE_INT && vx.kind != GMB_TYPE_DOUBLE)
        || (vy.kind != GMB_TYPE_INT && vy.kind != GMB_TYPE_DOUBLE))
        return vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: coordinata non numerica");
    const double lon = gmb_val_to_double(vx);
    const double lat = gmb_val_to_double(vy);
    if (!isfinite(lon) || !isfinite(lat) || lon < -180.0 || lon > 180.0 || lat < -90.0 || lat > 90.0)
        return vec_fail(GMB_3D_E_ARG, "SCENE TERRAIN VECTOR: coordinata non valida (lon -180..180, lat -90..90)");
    double z = 0.0;
    if (geo_terrain_sample(g_terrain.field, lon, lat, &z) != 1)
        return vec_fail(GMB_3D_E_ARG, "SCENE TERRAIN VECTOR: punto fuori dal campo (%g, %g)", lon, lat);
    if (g_terrain.geoid_on) z += gmb_scene_geoid_n(lon, lat);
    geo_vec3 p;
    if (terrain_enu(&g_terrain.frame, lon, lat, z, &p) != 0)
        return vec_fail(GMB_3D_E_ARG, "SCENE TERRAIN VECTOR: proiezione non riuscita");
    /* Scena: x = est, y = alto, z = nord. */
    out[0] = p.x;
    out[1] = p.z;
    out[2] = p.y;
    return GMB_3D_OK;
}

/* Proietta una catena di punti e accoda i segmenti tra punti consecutivi.
 * Restituisce il primo e l'ultimo punto proiettati. */
static int vec_chain(vec_segs_t* b, gmb_val_t pts, int n, double first[3], double last[3])
{
    int rc = vec_pos(gmb_val_index(pts, gmb_make_val_int(0)), first);
    if (rc != GMB_3D_OK) return rc;
    memcpy(last, first, sizeof(double) * 3u);
    for (int i = 1; i < n; i++)
    {
        double cur[3];
        rc = vec_pos(gmb_val_index(pts, gmb_make_val_int(i)), cur);
        if (rc != GMB_3D_OK) return rc;
        rc = vec_add(b, last, cur);
        if (rc != GMB_3D_OK) return rc;
        memcpy(last, cur, sizeof(double) * 3u);
    }
    return GMB_3D_OK;
}

static int vec_ring(vec_segs_t* b, gmb_val_t ring, int fi)
{
    if (!vec_is_list(ring))
        return vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: feature %d: anello non valido", fi);
    const int nr = (int)gmb_val_length(ring);
    if (nr < 3)
        return vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: feature %d: anello con meno di 3 punti", fi);
    double first[3], last[3];
    int rc = vec_chain(b, ring, nr, first, last);
    if (rc != GMB_3D_OK) return rc;
    /* Anello standard già chiuso (ultimo = primo): niente segmento nullo in coda. */
    if (!(last[0] == first[0] && last[1] == first[1] && last[2] == first[2]))
        return vec_add(b, last, first);
    return GMB_3D_OK;
}

static int vec_geometry(vec_segs_t* b, gmb_val_t geom, int fi)
{
    gmb_val_t tv = gmb_val_dict_get(geom, "type");
    if (tv.kind != GMB_TYPE_STRING || tv.v_string.data == NULL)
        return vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: feature %d: geometry.type mancante", fi);
    const char* type = tv.v_string.data;
    gmb_val_t coords = gmb_val_dict_get(geom, "coordinates");
    if (strcmp(type, "Point") == 0)
    {
        if (!vec_is_list(coords))
            return vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: feature %d: coordinates non valide", fi);
        double p[3];
        int rc = vec_pos(coords, p);
        if (rc != GMB_3D_OK) return rc;
        return vec_add(b, p, p);
    }
    if (strcmp(type, "LineString") == 0)
    {
        if (!vec_is_list(coords))
            return vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: feature %d: coordinates non valide", fi);
        const int n = (int)gmb_val_length(coords);
        if (n < 2)
            return vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: feature %d: LineString con meno di 2 punti", fi);
        double first[3], last[3];
        return vec_chain(b, coords, n, first, last);
    }
    if (strcmp(type, "Polygon") == 0)
    {
        if (!vec_is_list(coords) || gmb_val_length(coords) == 0)
            return vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: feature %d: coordinates non valide", fi);
        gmb_val_t first = gmb_val_index(coords, gmb_make_val_int(0));
        /* Polygon GeoJSON: array di anelli. Si accetta anche il solo anello. */
        const int nested = vec_is_list(first) && gmb_val_length(first) > 0
                          && vec_is_list(gmb_val_index(first, gmb_make_val_int(0)));
        if (!nested) return vec_ring(b, coords, fi);
        const int nr = (int)gmb_val_length(coords);
        for (int i = 0; i < nr; i++)
        {
            int rc = vec_ring(b, gmb_val_index(coords, gmb_make_val_int(i)), fi);
            if (rc != GMB_3D_OK) return rc;
        }
        return GMB_3D_OK;
    }
    return vec_fail(GMB_3D_E_SCHEMA,
                    "SCENE TERRAIN VECTOR: geometry.type non supportato \"%s\" (Point, LineString, Polygon)", type);
}

int64_t gmb_scene_terrain_vector(const char* path)
{
    if (path == NULL || *path == '\0')
        return vec_fail(GMB_3D_E_ARG, "SCENE TERRAIN VECTOR: manca il percorso del file");
    if (g_terrain.field == NULL || !g_terrain.have_origin)
        return vec_fail(GMB_3D_E_ARG, "SCENE TERRAIN VECTOR: serve un campo (SCENE TERRAIN GRID prima)");
    size_t flen = 0;
    char* text = gmb_3d_read_file_bytes(path, &flen);
    if (text == NULL || flen == 0)
    {
        free(text);
        return vec_fail(GMB_3D_E_IO, "SCENE TERRAIN VECTOR: file non leggibile");
    }
    char jerr[160];
    if (gmb_json_validate(text, jerr, (int)sizeof(jerr)) != 0)
    {
        free(text);
        return vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: JSON non valido");
    }
    gmb_val_t root = gmb_json_parse(text);
    free(text);
    vec_segs_t b;
    memset(&b, 0, sizeof(b));
    int rc = GMB_3D_OK;
    if (root.kind != GMB_TYPE_OBJECT)
        rc = vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: documento JSON non valido (oggetto atteso)");
    else
    {
        gmb_val_t feats = gmb_val_dict_get(root, "features");
        if (!vec_is_list(feats))
            rc = vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: features: atteso un array");
        else
        {
            const int nf = (int)gmb_val_length(feats);
            for (int fi = 0; fi < nf && rc == GMB_3D_OK; fi++)
            {
                gmb_val_t ft = gmb_val_index(feats, gmb_make_val_int(fi));
                if (ft.kind != GMB_TYPE_OBJECT)
                {
                    rc = vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: feature %d: oggetto atteso", fi);
                    break;
                }
                gmb_val_t geom = gmb_val_dict_get(ft, "geometry");
                if (geom.kind != GMB_TYPE_OBJECT)
                {
                    rc = vec_fail(GMB_3D_E_SCHEMA, "SCENE TERRAIN VECTOR: feature %d: geometry mancante", fi);
                    break;
                }
                rc = vec_geometry(&b, geom, fi);
            }
        }
    }
    if (rc == GMB_3D_OK && b.n > 0)
    {
        gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
        if (b.n > GMB_SCENE_LINES_MAX - g->nl || g->nobj + 1 > GMB_SCENE_OBJS_MAX)
            rc = vec_fail(GMB_3D_E_ARG, "SCENE TERRAIN VECTOR: limite di geometria della scena");
        else if (gmb_3d_scene_reserve_objs(g->nobj + 1) != GMB_3D_OK
                 || gmb_3d_scene_reserve_lines(g->nl + b.n) != GMB_3D_OK)
            rc = vec_fail(GMB_3D_E_NOMEM, "SCENE TERRAIN VECTOR: memoria esaurita");
        else
        {
            const int save_cur = g->cur;
            if (gmb_scene_object_flags(255, 220, 64, 0, 255) != GMB_3D_OK)
                rc = GMB_3D_E_ARG;
            else
            {
                const int oi = g->cur;
                for (int i = 0; i < b.n && rc == GMB_3D_OK; i++)
                {
                    const double* s = b.seg + (size_t)i * 6u;
                    rc = (int)gmb_scene_line_o(oi + 1, s[0], s[1], s[2], s[3], s[4], s[5]);
                }
                g->cur = save_cur;   /* il comando non cambia l'oggetto corrente */
            }
        }
    }
    free(b.seg);
    gmb_val_release(root);
    if (rc == GMB_3D_OK) gmb_3d_set_error("");
    return (int64_t)rc;
}
