/* ============================================================================
 * gmb_bsp_cache_abi.c — cache di resa BSP con TTL e invalidazione per prefisso.
 * ============================================================================ */
#include "gmb_bsp_cache_abi.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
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
