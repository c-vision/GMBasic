/* ============================================================================
 * gmb_matrix_flat.c — ABI piatta dei kernel matriciali (P/Invoke C# → C).
 *
 * Implementazione minima: costruisce la matrice dall'input piatto, chiama lo
 * STESSO kernel usato da VM/C e C99Native (`gmb_matrix_sinm/tanm/orth`) e copia
 * il risultato in un buffer del chiamante. Nessuno stato condiviso, nessun
 * handle che attraversa il confine: evita il doppio registry managed/nativo.
 *
 * Vedi gmb_matrix_flat.h per il contratto. Esposta da `libgmb_matrix_flat`
 * (target SHARED di gmb_runtime_c/CMakeLists.txt).
 * ============================================================================ */
#include "gmb_matrix.h"
#include "gmb_matrix_flat.h"
#include "gmb_runtime.h"   /* gmb_solve_lin_tol (solver unico del runtime) */
#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    GMB_MATRIX_FLAT_SINM = 1,
    GMB_MATRIX_FLAT_TANM = 2,
    GMB_MATRIX_FLAT_ORTH = 3,
    GMB_MATRIX_FLAT_COSM = 4     /* matrix cosine (V·cos(Λ)·V^T), come sinm/tanm */
};

int gmb_matrix_flat_op(const double* a, int64_t rows, int64_t cols, int op,
                       double* out, int64_t out_cap,
                       int64_t* out_rows, int64_t* out_cols)
{
    if (!a || !out || !out_rows || !out_cols) return 0;
    if (rows <= 0 || cols <= 0 || rows > 0x7fffffff || cols > 0x7fffffff) return 0;
    *out_rows = 0;
    *out_cols = 0;
    int64_t h = gmb_matrix_create_from((int)rows, (int)cols, a);
    if (h <= 0) return 0;
    int64_t r = -1;
    switch (op)
    {
    case GMB_MATRIX_FLAT_SINM: r = gmb_matrix_sinm(h); break;
    case GMB_MATRIX_FLAT_TANM: r = gmb_matrix_tanm(h); break;
    case GMB_MATRIX_FLAT_ORTH: r = gmb_matrix_orth(h); break;
    case GMB_MATRIX_FLAT_COSM: r = gmb_matrix_cosm(h); break;
    default: break;
    }
    gmb_matrix_free(h);
    if (r <= 0) return 0;
    int rr = gmb_matrix_rows(r);
    int rc = gmb_matrix_cols(r);
    if (rr <= 0 || rc <= 0 || (int64_t)rr * (int64_t)rc > out_cap)
    {
        gmb_matrix_free(r);
        return 0;
    }
    for (int i = 0; i < rr; i++)
        for (int j = 0; j < rc; j++)
            out[(int64_t)i * rc + j] = gmb_matrix_get(r, i, j);
    *out_rows = rr;
    *out_cols = rc;
    gmb_matrix_free(r);
    return 1;
}

/* Solver lineare denso (P/Invoke dei backend managed): copia A/b e usa l'UNICO solver del
 * runtime `gmb_solve_lin_tol`. `tol` è la soglia di singolarità; ritorna 1 se risolto. */
int gmb_matrix_solve_lin(int64_t n, const double* a, const double* b, double* x, double tol)
{
    if (n <= 0 || !a || !b || !x) return 0;
    size_t nn = (size_t)n * (size_t)n;
    double* ac = (double*)malloc(sizeof(double) * nn);
    double* bc = (double*)malloc(sizeof(double) * (size_t)n);
    if (!ac || !bc) { free(ac); free(bc); return 0; }
    for (size_t i = 0; i < nn; i++) ac[i] = a[i];
    for (int64_t i = 0; i < n; i++) bc[i] = b[i];
    int ok = gmb_solve_lin_tol((int)n, ac, bc, x, tol);
    free(ac); free(bc);
    return ok;
}

/* Utility SimdMatrix: identità, confronto con tolleranza, swap righe/colonne. */
void gmb_mxf_identity(double* data, int rows, int cols)
{
    if (!data || rows <= 0 || cols <= 0) return;
    size_t n = (size_t)rows * (size_t)cols;
    for (size_t i = 0; i < n; i++) data[i] = 0.0;
    int d = rows < cols ? rows : cols;
    for (int i = 0; i < d; i++) data[(size_t)i * cols + i] = 1.0;
}

int gmb_mxf_equal_tol(const double* a, const double* b, int len, double epsilon)
{
    if (!a || !b || len < 0) return 0;
    for (int i = 0; i < len; i++)
        if (fabs(a[i] - b[i]) > epsilon) return 0;
    return 1;
}

void gmb_mxf_swap_rows(double* data, int rows, int cols, int ra, int rb)
{
    if (!data || rows <= 0 || cols <= 0 || ra < 0 || rb < 0 || ra >= rows || rb >= rows) return;
    if (ra == rb) return;
    for (int j = 0; j < cols; j++)
    {
        size_t ia = (size_t)ra * cols + j, ib = (size_t)rb * cols + j;
        double t = data[ia]; data[ia] = data[ib]; data[ib] = t;
    }
}

void gmb_mxf_swap_cols(double* data, int rows, int cols, int ca, int cb)
{
    if (!data || rows <= 0 || cols <= 0 || ca < 0 || cb < 0 || ca >= cols || cb >= cols) return;
    if (ca == cb) return;
    for (int i = 0; i < rows; i++)
    {
        size_t ia = (size_t)i * cols + ca, ib = (size_t)i * cols + cb;
        double t = data[ia]; data[ia] = data[ib]; data[ib] = t;
    }
}

/* ── Serializzazione SimdMatrix (CSV/JSON) in C ─────────────────────────────────────────── */
typedef struct { char* buf; size_t len, cap; int ok; } mxf_sb_t;

static void mxf_sb_put(mxf_sb_t* sb, const char* s, size_t n)
{
    if (!sb->ok) return;
    if (sb->len + n + 1 > sb->cap)
    {
        size_t nc = sb->cap ? sb->cap * 2 : 256;
        while (nc < sb->len + n + 1) nc *= 2;
        char* nb = (char*)realloc(sb->buf, nc);
        if (!nb) { sb->ok = 0; return; }
        sb->buf = nb; sb->cap = nc;
    }
    memcpy(sb->buf + sb->len, s, n);
    sb->len += n;
    sb->buf[sb->len] = '\0';
}
static void mxf_sb_puts(mxf_sb_t* sb, const char* s) { mxf_sb_put(sb, s, strlen(s)); }

/* Formatta un double come double.ToString(InvariantCulture) di .NET:
 * shortest round-trip, fixed per esponente in [-4, 16], altrimenti scientifico E±NN. */
static int gmb_mxf_format_double(double v, char* out, size_t cap)
{
    if (isnan(v)) return snprintf(out, cap, "NaN");
    if (isinf(v)) return snprintf(out, cap, v > 0 ? "Infinity" : "-Infinity");
    if (v == 0.0) return snprintf(out, cap, signbit(v) ? "-0" : "0");
    int neg = signbit(v) ? 1 : 0;
    double av = fabs(v);
    char buf[80];
    int prec = 16;
    for (int p = 0; p <= 16; p++)
    {
        snprintf(buf, sizeof(buf), "%.*e", p, av);
        if (strtod(buf, NULL) == av) { prec = p; break; }
    }
    snprintf(buf, sizeof(buf), "%.*e", prec, av);
    char* epos = strchr(buf, 'e');
    if (!epos) epos = strchr(buf, 'E');
    int exp10 = epos ? atoi(epos + 1) : 0;
    char digits[32];
    int nd = 0;
    for (char* p = buf; p < (epos ? epos : buf + strlen(buf)); p++)
        if (*p >= '0' && *p <= '9' && nd < (int)sizeof(digits) - 1)
            digits[nd++] = *p;
    while (nd > 1 && digits[nd - 1] == '0') nd--;
    digits[nd] = '\0';

    char tmp[512];
    int pos = 0;
    if (neg) tmp[pos++] = '-';
    if (exp10 >= -4 && exp10 <= 16)
    {
        int point = exp10 + 1;
        if (point <= 0)
        {
            tmp[pos++] = '0';
            tmp[pos++] = '.';
            for (int i = 0; i < -point; i++) tmp[pos++] = '0';
            for (int i = 0; i < nd; i++) tmp[pos++] = digits[i];
        }
        else if (point >= nd)
        {
            for (int i = 0; i < nd; i++) tmp[pos++] = digits[i];
            for (int i = nd; i < point; i++) tmp[pos++] = '0';
        }
        else
        {
            for (int i = 0; i < point; i++) tmp[pos++] = digits[i];
            tmp[pos++] = '.';
            for (int i = point; i < nd; i++) tmp[pos++] = digits[i];
        }
    }
    else
    {
        tmp[pos++] = digits[0];
        if (nd > 1)
        {
            tmp[pos++] = '.';
            for (int i = 1; i < nd; i++) tmp[pos++] = digits[i];
        }
        tmp[pos++] = 'E';
        tmp[pos++] = exp10 < 0 ? '-' : '+';
        int ae = exp10 < 0 ? -exp10 : exp10;
        if (ae < 10) { tmp[pos++] = '0'; tmp[pos++] = (char)('0' + ae); }
        else pos += snprintf(tmp + pos, sizeof(tmp) - (size_t)pos, "%d", ae);
    }
    tmp[pos] = '\0';
    return snprintf(out, cap, "%s", tmp);
}

static void mxf_append_double(mxf_sb_t* sb, double v)
{
    char b[512];
    int n = gmb_mxf_format_double(v, b, sizeof(b));
    if (n > 0) mxf_sb_put(sb, b, (size_t)n);
}

char* gmb_mxf_to_csv(const double* data, int rows, int cols, const char* sep)
{
    if (!data || rows < 0 || cols < 0) return NULL;
    const char* s = sep ? sep : ",";
    size_t sl = strlen(s);
    mxf_sb_t sb = {0};
    sb.ok = 1;
    for (int r = 0; r < rows; r++)
    {
        for (int c = 0; c < cols; c++)
        {
            if (c > 0) mxf_sb_put(&sb, s, sl);
            mxf_append_double(&sb, data[(size_t)r * cols + c]);
        }
        mxf_sb_put(&sb, "\n", 1);
    }
    if (!sb.buf) return strdup("");
    if (!sb.ok) { free(sb.buf); return NULL; }
    return sb.buf;
}

char* gmb_mxf_to_json(const double* data, int rows, int cols)
{
    if (!data || rows < 0 || cols < 0) return NULL;
    mxf_sb_t sb = {0};
    sb.ok = 1;
    mxf_sb_put(&sb, "[", 1);
    for (int r = 0; r < rows; r++)
    {
        if (r > 0) mxf_sb_put(&sb, ",", 1);
        mxf_sb_put(&sb, "[", 1);
        for (int c = 0; c < cols; c++)
        {
            if (c > 0) mxf_sb_put(&sb, ",", 1);
            mxf_append_double(&sb, data[(size_t)r * cols + c]);
        }
        mxf_sb_put(&sb, "]", 1);
    }
    mxf_sb_put(&sb, "]", 1);
    if (!sb.buf) return strdup("[]");
    if (!sb.ok) { free(sb.buf); return NULL; }
    return sb.buf;
}

static char* mxf_slurp_file(const char* path, size_t* out_len)
{
    if (!path || !*path) return NULL;
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    char* buf = (char*)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t rd = sz ? fread(buf, 1, (size_t)sz, f) : 0;
    fclose(f);
    buf[rd] = '\0';
    *out_len = rd;
    return buf;
}

static int mxf_parse_csv_line(const char* line, size_t len, const char* sep, int cols, double* out)
{
    char* copy = (char*)malloc(len + 1);
    if (!copy) return 0;
    memcpy(copy, line, len); copy[len] = '\0';
    const char* p = copy;
    size_t sl = sep ? strlen(sep) : 0;
    for (int c = 0; c < cols; c++)
    {
        /* salta spazi iniziali */
        while (*p == ' ' || *p == '\t') p++;
        const char* field_start = p;
        const char* next = NULL;
        if (c < cols - 1)
        {
            if (sl == 0) { free(copy); return 0; }
            next = strstr(field_start, sep);
            if (!next) { free(copy); return 0; }
        }
        size_t flen = next ? (size_t)(next - field_start) : strlen(field_start);
        char fbuf[512];
        if (flen >= sizeof(fbuf)) { free(copy); return 0; }
        memcpy(fbuf, field_start, flen);
        fbuf[flen] = '\0';
        /* trim trailing spaces */
        size_t tl = flen;
        while (tl > 0 && (fbuf[tl - 1] == ' ' || fbuf[tl - 1] == '\t')) fbuf[--tl] = '\0';
        if (tl == 0) { free(copy); return 0; }
        char* ep = NULL;
        double v = strtod(fbuf, &ep);
        if (ep == fbuf) { free(copy); return 0; }
        while (*ep == ' ' || *ep == '\t') ep++;
        if (*ep != '\0') { free(copy); return 0; }
        out[c] = v;
        if (next) p = next + sl;
    }
    free(copy);
    return 1;
}

int gmb_mxf_load_csv(const char* path, const char* sep, double** out, int* rows, int* cols)
{
    if (!out || !rows || !cols) return 0;
    *out = NULL; *rows = 0; *cols = 0;
    size_t len = 0;
    char* buf = mxf_slurp_file(path, &len);
    if (!buf) return 0;
    const char* s = sep ? sep : ",";
    size_t sl = strlen(s);
    if (sl == 0 || len == 0) { free(buf); return 0; }
    /* Primo passaggio: conta righe (ReadAllLines: \r\n, \n, \r) e colonne della prima. */
    int nrows = 0, ncols = 0;
    size_t i = 0;
    while (i < len)
    {
        size_t start = i;
        while (i < len && buf[i] != '\n' && buf[i] != '\r') i++;
        size_t ll = i - start;
        if (i < len) { if (buf[i] == '\r' && i + 1 < len && buf[i + 1] == '\n') i += 2; else i++; }
        if (nrows == 0)
        {
            int c = 1;
            for (size_t k = 0; k + sl <= ll; k++)
                if (memcmp(buf + start + k, s, sl) == 0) c++;
            ncols = c;
        }
        nrows++;
    }
    if (nrows <= 0 || ncols <= 0) { free(buf); return 0; }
    double* data = (double*)malloc(sizeof(double) * (size_t)nrows * (size_t)ncols);
    if (!data) { free(buf); return 0; }
    i = 0; int r = 0;
    while (i < len && r < nrows)
    {
        size_t start = i;
        while (i < len && buf[i] != '\n' && buf[i] != '\r') i++;
        size_t ll = i - start;
        if (i < len) { if (buf[i] == '\r' && i + 1 < len && buf[i + 1] == '\n') i += 2; else i++; }
        if (!mxf_parse_csv_line(buf + start, ll, s, ncols, data + (size_t)r * ncols))
        {
            free(data); free(buf); return 0;
        }
        r++;
    }
    free(buf);
    *out = data; *rows = nrows; *cols = ncols;
    return 1;
}

int gmb_mxf_load_json(const char* path, double** out, int* rows, int* cols)
{
    if (!out || !rows || !cols) return 0;
    *out = NULL; *rows = 0; *cols = 0;
    size_t len = 0;
    char* buf = mxf_slurp_file(path, &len);
    if (!buf) return 0;
    const char* p = buf;
    while (*p && isspace((unsigned char)*p)) p++;
    if (*p != '[') { free(buf); return 0; }
    p++;
    double* data = NULL;
    int n = 0, cap = 0, nrows = 0, ncols = 0;
    int ok = 1;
    while (*p && isspace((unsigned char)*p)) p++;
    if (*p == ']') { p++; nrows = 0; }
    else
    {
        for (;;)
        {
            while (*p && isspace((unsigned char)*p)) p++;
            if (*p != '[') { ok = 0; break; }
            p++;
            int ncols_row = 0;
            while (*p && isspace((unsigned char)*p)) p++;
            if (*p == ']') { ok = 0; break; } /* riga vuota: non valida per double[][]? accettiamo? */
            for (;;)
            {
                while (*p && isspace((unsigned char)*p)) p++;
                char* ep = NULL;
                double v = strtod(p, &ep);
                if (ep == p) { ok = 0; break; }
                if (n >= cap)
                {
                    int nc = cap ? cap * 2 : 64;
                    double* nd = (double*)realloc(data, sizeof(double) * (size_t)nc);
                    if (!nd) { ok = 0; break; }
                    data = nd; cap = nc;
                }
                data[n++] = v;
                ncols_row++;
                p = ep;
                while (*p && isspace((unsigned char)*p)) p++;
                if (*p == ',') { p++; continue; }
                if (*p == ']') { p++; break; }
                ok = 0; break;
            }
            if (!ok) break;
            if (nrows == 0) ncols = ncols_row;
            else if (ncols_row != ncols) { ok = 0; break; }
            nrows++;
            while (*p && isspace((unsigned char)*p)) p++;
            if (*p == ',') { p++; continue; }
            if (*p == ']') { p++; break; }
            ok = 0; break;
        }
    }
    if (ok)
    {
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p != '\0') ok = 0;
    }
    free(buf);
    if (!ok || nrows <= 0 || ncols <= 0) { free(data); return 0; }
    *out = data; *rows = nrows; *cols = ncols;
    return 1;
}

void gmb_mxf_free(void* p) { free(p); }

/* Ancora il link della dylib con gmb_matrix_extra.o (gmb_runtime è statica: un oggetto
 * non referenziato verrebbe scartato dal linker e i suoi simboli non sarebbero esportati). */
int64_t gmb_matrix_flat_extra_anchor(int64_t h)
{
    return gmb_matrix_add_new(h, h);
}
