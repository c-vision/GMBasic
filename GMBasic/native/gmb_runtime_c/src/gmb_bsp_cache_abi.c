/* ============================================================================
 * gmb_bsp_cache_abi.c — cache di resa BSP con TTL e invalidazione per prefisso.
 * ============================================================================ */
#include "gmb_bsp_cache_abi.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#if defined(_WIN32) || defined(_WIN64)
#  include <windows.h>
#endif

typedef struct {
    char* key;
    unsigned char* data;
    size_t len;
    long long at_ms;
} bsp_rc_entry_t;

static bsp_rc_entry_t* g_entries = NULL;
static size_t g_count = 0, g_cap = 0;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;

static long long bsp_now_ms(void)
{
#if defined(_WIN32) || defined(_WIN64)
    return (long long)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000LL + (long long)(ts.tv_nsec / 1000000L);
#endif
}

static char* bsp_strdup(const char* s)
{
    size_t n = strlen(s);
    char* out = (char*)malloc(n + 1);
    if (out) memcpy(out, s, n + 1);
    return out;
}

static void bsp_entry_free(bsp_rc_entry_t* e)
{
    free(e->key);
    free(e->data);
}

static void bsp_remove_at(size_t i)
{
    bsp_entry_free(&g_entries[i]);
    g_count--;
    if (i != g_count) g_entries[i] = g_entries[g_count];
}

int gmb_bsp_rc_put(const char* key, const unsigned char* data, size_t len)
{
    if (!key || !*key) return 0;
    pthread_mutex_lock(&g_lock);
    for (size_t i = 0; i < g_count; i++)
    {
        if (strcmp(g_entries[i].key, key) == 0)
        {
            unsigned char* copy = (unsigned char*)malloc(len ? len : 1);
            if (!copy) { pthread_mutex_unlock(&g_lock); return 0; }
            if (len) memcpy(copy, data, len);
            free(g_entries[i].data);
            g_entries[i].data = copy;
            g_entries[i].len = len;
            g_entries[i].at_ms = bsp_now_ms();
            pthread_mutex_unlock(&g_lock);
            return 1;
        }
    }
    if (g_count >= g_cap)
    {
        size_t nc = g_cap ? g_cap * 2 : 32;
        bsp_rc_entry_t* ne = (bsp_rc_entry_t*)realloc(g_entries, nc * sizeof(*ne));
        if (!ne) { pthread_mutex_unlock(&g_lock); return 0; }
        g_entries = ne; g_cap = nc;
    }
    char* kcopy = bsp_strdup(key);
    unsigned char* dcopy = (unsigned char*)malloc(len ? len : 1);
    if (!kcopy || !dcopy)
    {
        free(kcopy); free(dcopy);
        pthread_mutex_unlock(&g_lock);
        return 0;
    }
    if (len) memcpy(dcopy, data, len);
    g_entries[g_count].key = kcopy;
    g_entries[g_count].data = dcopy;
    g_entries[g_count].len = len;
    g_entries[g_count].at_ms = bsp_now_ms();
    g_count++;
    pthread_mutex_unlock(&g_lock);
    return 1;
}

int gmb_bsp_rc_put_ttl(const char* key, const unsigned char* data, size_t len, int ttl_ms)
{
    if (ttl_ms <= 0) return 0;
    return gmb_bsp_rc_put(key, data, len);
}

int gmb_bsp_rc_get(const char* key, int ttl_ms, unsigned char** out_data, size_t* out_len)
{
    if (out_data) *out_data = NULL;
    if (out_len) *out_len = 0;
    if (!key || !out_data || !out_len || ttl_ms <= 0) return 0;
    pthread_mutex_lock(&g_lock);
    long long now = bsp_now_ms();
    for (size_t i = 0; i < g_count; i++)
    {
        if (strcmp(g_entries[i].key, key) != 0) continue;
        if (now - g_entries[i].at_ms > ttl_ms)
        {
            bsp_remove_at(i);
            pthread_mutex_unlock(&g_lock);
            return 0;
        }
        size_t len = g_entries[i].len;
        unsigned char* copy = (unsigned char*)malloc(len ? len : 1);
        if (!copy) { pthread_mutex_unlock(&g_lock); return 0; }
        if (len) memcpy(copy, g_entries[i].data, len);
        *out_data = copy;
        *out_len = len;
        pthread_mutex_unlock(&g_lock);
        return 1;
    }
    pthread_mutex_unlock(&g_lock);
    return 0;
}

void gmb_bsp_rc_invalidate(const char* prefix)
{
    if (!prefix) return;
    size_t pl = strlen(prefix);
    pthread_mutex_lock(&g_lock);
    size_t i = 0;
    while (i < g_count)
    {
        if (strncmp(g_entries[i].key, prefix, pl) == 0) bsp_remove_at(i);
        else i++;
    }
    pthread_mutex_unlock(&g_lock);
}

void gmb_bsp_rc_clear(void)
{
    pthread_mutex_lock(&g_lock);
    for (size_t i = 0; i < g_count; i++) bsp_entry_free(&g_entries[i]);
    g_count = 0;
    pthread_mutex_unlock(&g_lock);
}

void gmb_bsp_rc_free(void* p) { free(p); }

static long long bsp_file_mtime_ticks(const char* path)
{
    struct stat st;
    if (!path || !*path || stat(path, &st) != 0 || !S_ISREG(st.st_mode)) return -1;
    long long sec, nsec = 0;
#if defined(_WIN32) || defined(_WIN64)
    sec = (long long)st.st_mtime;
#elif defined(__APPLE__)
    sec = (long long)st.st_mtimespec.tv_sec;
    nsec = (long long)st.st_mtimespec.tv_nsec;
#else
    sec = (long long)st.st_mtim.tv_sec;
    nsec = (long long)st.st_mtim.tv_nsec;
#endif
    return (sec + 62135596800LL) * 10000000LL + nsec / 100LL;
}

/* Cache pagina BSP: 1 se page esiste ed è <= source_ticks e nessuna dipendenza
 * esistente è più recente (mtime in tick .NET 100ns, parità BspRuntime.CacheGet). */
int gmb_bsp_rc_page_fresh(const char* path, long long source_ticks,
                          const char* const* deps, int ndeps)
{
    long long m = bsp_file_mtime_ticks(path);
    if (m < 0 || m > source_ticks) return 0;
    if (deps)
    {
        for (int i = 0; i < ndeps; i++)
        {
            long long dm = bsp_file_mtime_ticks(deps[i]);
            if (dm >= 0 && dm > source_ticks) return 0;
        }
    }
    return 1;
}

/* SourceModified in tick .NET: MAX(mtime pagina, mtime dipendenze esistenti);
 * se la pagina manca parte da fallback_ticks (DateTime.UtcNow lato host). */
long long gmb_bsp_rc_source_ticks(const char* path, const char* const* deps, int ndeps,
                                  long long fallback_ticks)
{
    long long m = bsp_file_mtime_ticks(path);
    long long newest = m >= 0 ? m : fallback_ticks;
    if (deps)
    {
        for (int i = 0; i < ndeps; i++)
        {
            long long dm = bsp_file_mtime_ticks(deps[i]);
            if (dm >= 0 && dm > newest) newest = dm;
        }
    }
    return newest;
}

static long long bsp_now_ticks_utc(void)
{
#if defined(_WIN32) || defined(_WIN64)
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return (long long)u.QuadPart + 504911232000000000LL;
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_REALTIME, &ts) == 0)
        return ((long long)ts.tv_sec + 62135596800LL) * 10000000LL + (long long)(ts.tv_nsec / 100L);
    return ((long long)time(NULL) + 62135596800LL) * 10000000LL;
#endif
}

long long gmb_bsp_rc_source_ticks_now(const char* path, const char* const* deps, int ndeps)
{
    return gmb_bsp_rc_source_ticks(path, deps, ndeps, bsp_now_ticks_utc());
}

/* ── Pagine da servire con il motore C (CommonLib.Http.BspRuntime) ─────────────────────── */
static char** g_engine_pages = NULL;
static size_t g_engine_page_count = 0;
static size_t g_engine_page_cap = 0;
static pthread_mutex_t g_engine_lock = PTHREAD_MUTEX_INITIALIZER;

static int bsp_ws(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}

static int bsp_ascii_ieq(const char* a, const char* b)
{
    if (!a || !b) return 0;
    while (*a && *b)
    {
        unsigned char ca = (unsigned char)*a++, cb = (unsigned char)*b++;
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb + 32);
        if (ca != cb) return 0;
    }
    return *a == '\0' && *b == '\0';
}

static const char* bsp_basename(const char* p)
{
    const char* base = p;
    for (const char* s = p; *s; s++)
    {
#if defined(_WIN32) || defined(_WIN64)
        if (*s == '/' || *s == '\\') base = s + 1;
#else
        if (*s == '/') base = s + 1;
#endif
    }
    return base;
}

static void bsp_engine_pages_clear_locked(void)
{
    for (size_t i = 0; i < g_engine_page_count; i++) free(g_engine_pages[i]);
    free(g_engine_pages);
    g_engine_pages = NULL;
    g_engine_page_count = 0;
    g_engine_page_cap = 0;
}

void gmb_bsp_engine_pages_set(const char* csv)
{
    pthread_mutex_lock(&g_engine_lock);
    bsp_engine_pages_clear_locked();
    if (csv)
    {
        const char* p = csv;
        while (*p)
        {
            while (*p && (*p == ',' || *p == ';' || bsp_ws(*p))) p++;
            const char* start = p;
            while (*p && *p != ',' && *p != ';') p++;
            const char* end = p;
            while (end > start && bsp_ws(end[-1])) end--;
            if (end <= start) continue;
            char part[1024];
            size_t len = (size_t)(end - start);
            if (len >= sizeof part) len = sizeof part - 1;
            memcpy(part, start, len);
            part[len] = '\0';
            const char* base = bsp_basename(part);
            if (g_engine_page_count >= g_engine_page_cap)
            {
                size_t nc = g_engine_page_cap ? g_engine_page_cap * 2 : 8;
                char** np = (char**)realloc(g_engine_pages, nc * sizeof(*np));
                if (!np) break;
                g_engine_pages = np;
                g_engine_page_cap = nc;
            }
            char* copy = bsp_strdup(base);
            if (!copy) break;
            g_engine_pages[g_engine_page_count++] = copy;
        }
    }
    pthread_mutex_unlock(&g_engine_lock);
}

int gmb_bsp_engine_pages_use(const char* page_file_path)
{
    if (!page_file_path || !*page_file_path) return 0;
    const char* base = bsp_basename(page_file_path);
    int found = 0;
    pthread_mutex_lock(&g_engine_lock);
    for (size_t i = 0; i < g_engine_page_count; i++)
    {
        if (bsp_ascii_ieq(g_engine_pages[i], base)) { found = 1; break; }
    }
    pthread_mutex_unlock(&g_engine_lock);
    return found;
}

int gmb_bsp_engine_use_with_pref(int prefer_c, const char* page_file_path)
{
    if (prefer_c) return 1;
    return gmb_bsp_engine_pages_use(page_file_path);
}
