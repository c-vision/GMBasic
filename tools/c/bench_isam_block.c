/* ============================================================================
 * bench_isam_block.c — misura il costo per-record della scansione ISAM e il
 * guadagno della LETTURA IN BLOCCHI (gmb_db_isam_get_block) e dell'INSERIMENTO
 * IN BLOCCHI (gmb_db_isam_appendmany, lo stesso di ISAM.APPENDMANY).
 *
 * Cosa misura (tabella a 8 campi, N record):
 *   1. insert singolo            gmb_db_isam_insert (1 record per chiamata)
 *   2. insert a blocchi          gmb_db_isam_appendmany (500 record per chiamata)
 *   3. scan "per campo"          N record × 8 gmb_db_isam_read + skip
 *                                (è il percorso che usano gli emitter: una GET
 *                                 per campo, ognuna rilegge e riparsa il record)
 *   4. scan a blocchi            gmb_db_isam_get_block (2048 record per chiamata)
 *
 * Uso:
 *   cc -O2 -o bench_isam_block tools/c/bench_isam_block.c \
 *      -I GMBasic/native/gmb_db_c/include -I GMBasic/native/gmb_runtime_c/include \
 *      -L GMBasic/build/libs/<rid> -lgmb_db -Wl,-rpath,GMBasic/build/libs/<rid>
 *   ./bench_isam_block [record]        (default 100000)
 *
 * Il DB di prova vive in ${TMPDIR:-/tmp}: nessun artefatto nel repo (§9).
 * ========================================================================== */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "gmb_db.h"

#define NF 8
#define SCHEMA "Riga|K|K:C:12,V1:N:18,V2:N:18,V3:N:18,V4:N:18,V5:N:18,V6:N:18,V7:N:18"
#define BATCH_ROWS 500
#define BLOCK_ROWS 2048
#define BLOCK_BYTES (1 << 20)

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static char g_path[1024];

static void db_path(const char* name)
{
    const char* tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0]) tmp = "/tmp";
    snprintf(g_path, sizeof(g_path), "%s%s%s%s", tmp, tmp[strlen(tmp) - 1] == '/' ? "" : "/", name, ".isdb");
}

static void make_csv(char* out, int cap, int i)
{
    int p = snprintf(out, (size_t)cap, "%012d", i);
    int f;
    for (f = 1; f < NF; f++)
        p += snprintf(out + p, (size_t)(cap - p), ",%d", i + f);
}

static void scan_per_field(int64_t h, int n, const char* tag)
{
    char buf[64];
    double t0 = now_ms();
    long long s = 0;
    int f;
    gmb_db_isam_go_top(h);
    while (!gmb_db_isam_eof(h)) {
        for (f = 0; f < NF; f++) gmb_db_isam_read(h, f, buf, (int)sizeof(buf));
        s += atoll(buf);
        gmb_db_isam_skip(h, 1);
    }
    printf("  %-18s %8.1f ms  %8.0f righe/s   (8 GET per record)\n",
           tag, now_ms() - t0, n * 1000.0 / (now_ms() - t0));
    (void)s;
}

static void scan_block(int64_t h, int n, const char* tag)
{
    static char block[BLOCK_BYTES];
    double t0 = now_ms();
    long long recs = 0;
    int got, bytes;
    gmb_db_isam_go_top(h);
    while ((got = gmb_db_isam_get_block(h, block, (int)sizeof(block), BLOCK_ROWS, &bytes)) > 0)
        recs += got;
    printf("  %-18s %8.1f ms  %8.0f righe/s   (record=%lld)\n",
           tag, now_ms() - t0, n * 1000.0 / (now_ms() - t0), recs);
}

int main(int argc, char** argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 100000;
    int64_t h;
    char csv[512];
    int i, f;
    double t0;
    if (n <= 0) n = 100000;

    db_path("gmb_bench_isam_block");
    printf("ISAM — %d record, %d campi (%s)\n", n, NF, g_path);
    remove(g_path);
    gmb_db_isam_create(g_path, SCHEMA);

    /* 1 + 3: insert singolo, scan per campo e a blocchi */
    h = gmb_db_isam_open(g_path);
    t0 = now_ms();
    for (i = 1; i <= n; i++) {
        make_csv(csv, (int)sizeof(csv), i);
        gmb_db_isam_insert(h, csv);
    }
    printf("insert singolo      %8.1f ms  %8.0f righe/s\n", now_ms() - t0, n * 1000.0 / (now_ms() - t0));
    scan_per_field(h, n, "scan per-campo");
    scan_block(h, n, "scan a blocchi");
    gmb_db_isam_close(h);

    /* 2 + 4: insert a blocchi sullo stesso schema, DB nuovo */
    db_path("gmb_bench_isam_blockb");
    remove(g_path);
    gmb_db_isam_create(g_path, SCHEMA);
    h = gmb_db_isam_open(g_path);
    t0 = now_ms();
    {
        static char batch[BATCH_ROWS * 512];
        int bp = 0, cnt = 0;
        for (i = 1; i <= n; i++) {
            make_csv(csv, (int)sizeof(csv), i);
            bp += snprintf(batch + bp, sizeof(batch) - (size_t)bp, "%s\n", csv);
            cnt++;
            if (cnt == BATCH_ROWS || i == n) {
                gmb_db_isam_appendmany(h, batch);
                bp = 0;
                cnt = 0;
            }
        }
    }
    printf("insert a blocchi    %8.1f ms  %8.0f righe/s   (%d record per APPENDMANY)\n",
           now_ms() - t0, n * 1000.0 / (now_ms() - t0), BATCH_ROWS);
    scan_block(h, n, "scan a blocchi");
    gmb_db_isam_close(h);
    (void)f;
    return 0;
}
