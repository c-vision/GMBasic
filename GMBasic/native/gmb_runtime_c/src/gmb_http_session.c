/* ============================================================================
 * gmb_http_session.c — store sessioni HTTP: id random 32 hex, cookie GMBSESSION,
 * timeout in ms, scadenza, snapshot per persistenza. Thread-safe (mutex).
 * ============================================================================ */
#include "gmb_http_session.h"
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>
static long long hs_now_ms(void)
{
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return (long long)(u.QuadPart / 10000ULL) - 11644473600000LL;
}
#else
#include <time.h>
#if defined(CLOCK_REALTIME)
static long long hs_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}
#else
static long long hs_now_ms(void) { return (long long)time(NULL) * 1000LL; }
#endif
#endif

typedef struct hs_entry {
    char* id;
    long long last_ms;
    struct hs_entry* next;
} hs_entry_t;

typedef struct {
    pthread_mutex_t lock;
    hs_entry_t* head;
    int count;
    long long timeout_ms;
} hs_store_t;

static uint64_t g_hs_seed = 0x9E3779B97F4A7C15ULL;
static uint64_t hs_rnd(void)
{
    uint64_t x = g_hs_seed;
    x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
    g_hs_seed = x;
    return x * 2685821657736338717ULL;
}
static void hs_gen_id(char* out)
{
    static const char hexd[] = "0123456789abcdef";
    for (int i = 0; i < 32; i++) out[i] = hexd[(hs_rnd() >> ((i % 8) * 4)) & 0x0F];
    out[32] = '\0';
}
static char* hs_dup(const char* s)
{
    size_t n = strlen(s);
    char* p = (char*)malloc(n + 1);
    if (p) memcpy(p, s, n + 1);
    return p;
}

static hs_entry_t* hs_find(hs_store_t* s, const char* id)
{
    if (!s || !id) return NULL;
    for (hs_entry_t* e = s->head; e; e = e->next)
        if (strcmp(e->id, id) == 0) return e;
    return NULL;
}
static int hs_expired(const hs_store_t* s, const hs_entry_t* e, long long now)
{
    return s->timeout_ms > 0 && now - e->last_ms > s->timeout_ms;
}
static void hs_remove_unlocked(hs_store_t* s, const char* id)
{
    hs_entry_t** pp = &s->head;
    while (*pp) {
        hs_entry_t* e = *pp;
        if (strcmp(e->id, id) == 0) {
            *pp = e->next;
            free(e->id);
            free(e);
            s->count--;
            return;
        }
        pp = &e->next;
    }
}
static int hs_create_unlocked(hs_store_t* s, char* id_out, char* cookie_out)
{
    char id[33];
    hs_gen_id(id);
    hs_entry_t* e = (hs_entry_t*)calloc(1, sizeof(*e));
    if (!e) return 0;
    e->id = hs_dup(id);
    if (!e->id) { free(e); return 0; }
    e->last_ms = hs_now_ms();
    e->next = s->head;
    s->head = e;
    s->count++;
    if (id_out) memcpy(id_out, id, 33);
    if (cookie_out) snprintf(cookie_out, 128, "GMBSESSION=%s; Path=/; HttpOnly; SameSite=Lax", id);
    return 1;
}
static int hs_get_unlocked(hs_store_t* s, const char* id)
{
    hs_entry_t* e = hs_find(s, id);
    if (!e) return 0;
    long long now = hs_now_ms();
    if (hs_expired(s, e, now)) {
        hs_remove_unlocked(s, id);
        return 0;
    }
    e->last_ms = now;
    return 1;
}

void* gmb_http_session_store_new(long long timeout_ms)
{
    hs_store_t* s = (hs_store_t*)calloc(1, sizeof(*s));
    if (!s) return NULL;
    pthread_mutex_init(&s->lock, NULL);
    s->timeout_ms = timeout_ms;
    return s;
}

/* Variante con default CommonLib.BspSessionManager: timeout assente -> 30 minuti. */
void* gmb_http_session_store_new_with_default(long long timeout_ms, int has_timeout)
{
    return gmb_http_session_store_new(has_timeout ? timeout_ms : 30LL * 60LL * 1000LL);
}

void gmb_http_session_store_free(void* h)
{
    hs_store_t* s = (hs_store_t*)h;
    if (!s) return;
    pthread_mutex_lock(&s->lock);
    while (s->head) {
        hs_entry_t* e = s->head;
        s->head = e->next;
        free(e->id);
        free(e);
    }
    pthread_mutex_unlock(&s->lock);
    pthread_mutex_destroy(&s->lock);
    free(s);
}

int gmb_http_session_store_count(void* h)
{
    hs_store_t* s = (hs_store_t*)h;
    if (!s) return 0;
    pthread_mutex_lock(&s->lock);
    int n = s->count;
    pthread_mutex_unlock(&s->lock);
    return n;
}

int gmb_http_session_store_get(void* h, const char* session_id)
{
    hs_store_t* s = (hs_store_t*)h;
    if (!s || !session_id) return 0;
    pthread_mutex_lock(&s->lock);
    int ok = hs_get_unlocked(s, session_id);
    pthread_mutex_unlock(&s->lock);
    return ok;
}

int gmb_http_session_store_create(void* h, char* id_out, char* cookie_out)
{
    hs_store_t* s = (hs_store_t*)h;
    if (!s) return 0;
    pthread_mutex_lock(&s->lock);
    int ok = hs_create_unlocked(s, id_out, cookie_out);
    pthread_mutex_unlock(&s->lock);
    return ok;
}

static int hs_cookie_id(const char* cookie_header, char* out, size_t cap)
{
    out[0] = '\0';
    if (!cookie_header) return 0;
    const char* p = cookie_header;
    while (*p) {
        const char* semi = strchr(p, ';');
        const char* end = semi ? semi : p + strlen(p);
        const char* s = p;
        while (s < end && (*s == ' ' || *s == '\t')) s++;
        const char* e = end;
        while (e > s && (e[-1] == ' ' || e[-1] == '\t')) e--;
        const char* eq = (const char*)memchr(s, '=', (size_t)(e - s));
        if (eq) {
            size_t klen = (size_t)(eq - s);
            const char* ks = s;
            while (klen > 0 && (ks[klen - 1] == ' ' || ks[klen - 1] == '\t')) klen--;
            if (klen == 10 && strncasecmp(ks, "GMBSESSION", 10) == 0) {
                const char* vs = eq + 1;
                while (vs < e && (*vs == ' ' || *vs == '\t')) vs++;
                const char* ve = e;
                while (ve > vs && (ve[-1] == ' ' || ve[-1] == '\t')) ve--;
                size_t vl = (size_t)(ve - vs);
                if (vl >= cap) vl = cap - 1;
                memcpy(out, vs, vl);
                out[vl] = '\0';
                return 1;
            }
        }
        if (!semi) break;
        p = semi + 1;
    }
    return 0;
}

int gmb_http_session_store_get_or_create(void* h, const char* cookie_header,
                                         char* id_out, char* cookie_out, int* created)
{
    hs_store_t* s = (hs_store_t*)h;
    if (!s) return 0;
    if (created) *created = 0;
    char existing[64];
    pthread_mutex_lock(&s->lock);
    int ok = 0;
    if (hs_cookie_id(cookie_header, existing, sizeof existing) && existing[0]
        && hs_get_unlocked(s, existing)) {
        if (id_out) snprintf(id_out, 33, "%s", existing);
        if (cookie_out) cookie_out[0] = '\0';
        ok = 1;
    } else {
        ok = hs_create_unlocked(s, id_out, cookie_out);
        if (created) *created = ok ? 1 : 0;
    }
    pthread_mutex_unlock(&s->lock);
    return ok;
}

int gmb_http_session_store_destroy(void* h, const char* session_id)
{
    hs_store_t* s = (hs_store_t*)h;
    if (!s || !session_id) return 0;
    pthread_mutex_lock(&s->lock);
    int had = hs_find(s, session_id) != NULL;
    if (had) hs_remove_unlocked(s, session_id);
    pthread_mutex_unlock(&s->lock);
    return had ? 1 : 0;
}

int gmb_http_session_store_cleanup(void* h)
{
    hs_store_t* s = (hs_store_t*)h;
    if (!s) return 0;
    pthread_mutex_lock(&s->lock);
    long long now = hs_now_ms();
    int removed = 0;
    hs_entry_t** pp = &s->head;
    while (*pp) {
        hs_entry_t* e = *pp;
        if (hs_expired(s, e, now)) {
            *pp = e->next;
            free(e->id);
            free(e);
            s->count--;
            removed++;
        } else {
            pp = &e->next;
        }
    }
    pthread_mutex_unlock(&s->lock);
    return removed;
}

int gmb_http_session_store_cleanup_removed(void* h, char*** ids_out, int* out_count)
{
    if (ids_out) *ids_out = NULL;
    if (out_count) *out_count = 0;
    hs_store_t* s = (hs_store_t*)h;
    if (!s) return 0;
    pthread_mutex_lock(&s->lock);
    long long now = hs_now_ms();
    int n = 0;
    for (hs_entry_t* e = s->head; e; e = e->next)
        if (hs_expired(s, e, now)) n++;
    if (n == 0) { pthread_mutex_unlock(&s->lock); return 0; }
    char** ids = (char**)calloc((size_t)n, sizeof(char*));
    if (!ids) { pthread_mutex_unlock(&s->lock); return 0; }
    int k = 0, removed = 0;
    hs_entry_t** pp = &s->head;
    while (*pp) {
        hs_entry_t* e = *pp;
        if (hs_expired(s, e, now)) {
            char* dup = hs_dup(e->id);
            if (dup && k < n) ids[k++] = dup;
            *pp = e->next;
            free(e->id);
            free(e);
            s->count--;
            removed++;
        } else {
            pp = &e->next;
        }
    }
    pthread_mutex_unlock(&s->lock);
    if (ids_out) *ids_out = ids;
    else gmb_http_session_store_cleanup_free(ids, k);
    if (out_count) *out_count = k;
    return removed;
}

void gmb_http_session_store_cleanup_free(char** ids, int count)
{
    if (!ids) return;
    for (int i = 0; i < count; i++) free(ids[i]);
    free(ids);
}

int gmb_http_session_store_has(void* h, const char* session_id)
{
    hs_store_t* s = (hs_store_t*)h;
    if (!s || !session_id) return 0;
    pthread_mutex_lock(&s->lock);
    int has = hs_find(s, session_id) != NULL;
    pthread_mutex_unlock(&s->lock);
    return has ? 1 : 0;
}

int gmb_http_session_store_load(void* h, const char* session_id, long long last_access_unix_ms)
{
    hs_store_t* s = (hs_store_t*)h;
    if (!s || !session_id || !*session_id) return 0;
    pthread_mutex_lock(&s->lock);
    if (hs_find(s, session_id)) {
        pthread_mutex_unlock(&s->lock);
        return 1;
    }
    long long now = hs_now_ms();
    if (s->timeout_ms > 0 && now - last_access_unix_ms > s->timeout_ms) {
        pthread_mutex_unlock(&s->lock);
        return 0;
    }
    hs_entry_t* e = (hs_entry_t*)calloc(1, sizeof(*e));
    if (!e) { pthread_mutex_unlock(&s->lock); return 0; }
    e->id = hs_dup(session_id);
    if (!e->id) { free(e); pthread_mutex_unlock(&s->lock); return 0; }
    e->last_ms = last_access_unix_ms;
    e->next = s->head;
    s->head = e;
    s->count++;
    pthread_mutex_unlock(&s->lock);
    return 1;
}

int gmb_http_session_store_snapshot(void* h, char*** ids_out, long long** last_ms_out, int* n_out)
{
    if (ids_out) *ids_out = NULL;
    if (last_ms_out) *last_ms_out = NULL;
    if (n_out) *n_out = 0;
    hs_store_t* s = (hs_store_t*)h;
    if (!s) return 0;
    pthread_mutex_lock(&s->lock);
    long long now = hs_now_ms();
    int n = 0, cap = 0;
    char** ids = NULL;
    long long* last = NULL;
    for (hs_entry_t* e = s->head; e; e = e->next) {
        if (hs_expired(s, e, now)) continue;
        if (n >= cap) {
            int nc = cap ? cap * 2 : 8;
            char** ni = (char**)realloc(ids, (size_t)nc * sizeof(char*));
            long long* nl = (long long*)realloc(last, (size_t)nc * sizeof(long long));
            if (!ni || !nl) {
                free(ni ? ni : ids); free(nl ? nl : last);
                ids = NULL; last = NULL; n = 0; break;
            }
            ids = ni; last = nl; cap = nc;
        }
        ids[n] = hs_dup(e->id);
        if (!ids[n]) break;
        last[n] = e->last_ms;
        n++;
    }
    pthread_mutex_unlock(&s->lock);
    if (ids_out) *ids_out = ids; else { for (int i = 0; i < n; i++) free(ids[i]); free(ids); }
    if (last_ms_out) *last_ms_out = last; else free(last);
    if (n_out) *n_out = n;
    return n;
}

void gmb_http_session_store_snapshot_free(char** ids, long long* last_ms, int n)
{
    for (int i = 0; i < n; i++) free(ids ? ids[i] : NULL);
    free(ids);
    free(last_ms);
}

long long gmb_http_session_filetime_to_unix_ms(long long filetime_ticks)
{
    return (filetime_ticks - 116444736000000000LL) / 10000LL;
}

long long gmb_http_session_unix_ms_to_filetime(long long unix_ms)
{
    return unix_ms * 10000LL + 116444736000000000LL;
}
