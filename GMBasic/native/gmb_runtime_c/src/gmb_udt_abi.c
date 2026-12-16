/* ============================================================================
 * gmb_udt_abi.c — registro handle VARPTR e allineamento UDT (CommonLib.UdtUtils).
 * ============================================================================ */
#include "gmb_udt_abi.h"
#include <pthread.h>
#include <stdlib.h>

typedef struct gmb_udt_addr_row {
    long long key;
    long long addr;
} gmb_udt_addr_row_t;

static pthread_mutex_t g_udt_lock = PTHREAD_MUTEX_INITIALIZER;
static gmb_udt_addr_row_t* g_udt_rows = NULL;
static size_t g_udt_count = 0, g_udt_cap = 0;
static long long g_udt_counter = 0x100000;

long long gmb_udt_varptr(long long key) {
    pthread_mutex_lock(&g_udt_lock);
    for (size_t i = 0; i < g_udt_count; i++) {
        if (g_udt_rows[i].key == key) {
            long long addr = g_udt_rows[i].addr;
            pthread_mutex_unlock(&g_udt_lock);
            return addr;
        }
    }
    if (g_udt_count >= g_udt_cap) {
        size_t nc = g_udt_cap ? g_udt_cap * 2 : 32;
        gmb_udt_addr_row_t* nr = (gmb_udt_addr_row_t*)realloc(g_udt_rows, nc * sizeof(*nr));
        if (!nr) { pthread_mutex_unlock(&g_udt_lock); return 0; }
        g_udt_rows = nr;
        g_udt_cap = nc;
    }
    long long addr = ++g_udt_counter;
    g_udt_rows[g_udt_count].key = key;
    g_udt_rows[g_udt_count].addr = addr;
    g_udt_count++;
    pthread_mutex_unlock(&g_udt_lock);
    return addr;
}

int gmb_udt_aligned(const int* sizes, int count) {
    int maxAlign = 1;
    if (!sizes) return maxAlign;
    for (int i = 0; i < count; i++) {
        int size = sizes[i];
        if (size >= 8) maxAlign = maxAlign < 8 ? 8 : maxAlign;
        else if (size >= 4) maxAlign = maxAlign < 4 ? 4 : maxAlign;
        else if (size >= 2) maxAlign = maxAlign < 2 ? 2 : maxAlign;
    }
    return maxAlign;
}
