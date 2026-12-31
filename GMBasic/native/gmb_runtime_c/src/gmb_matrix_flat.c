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

/* Validazioni di forma SimdMatrix. */
int gmb_mxf_check_flat_len(int len, int rows, int cols)
{
    if (rows < 0 || cols < 0) return 1;
    return ((long long)rows * (long long)cols == (long long)len) ? 0 : 1;
}

int gmb_mxf_check_same_shape(int r1, int c1, int r2, int c2)
{
    return (r1 == r2 && c1 == c2) ? 0 : 1;
}

int gmb_mxf_check_dim_eq(int a, int b) { return a == b ? 0 : 1; }
int gmb_mxf_check_square(int rows, int cols) { return rows == cols ? 0 : 1; }

int gmb_mxf_check_reshape(int r1, int c1, int r2, int c2)
{
    if (r1 < 0 || c1 < 0 || r2 < 0 || c2 < 0) return 1;
    return ((long long)r1 * (long long)c1 == (long long)r2 * (long long)c2) ? 0 : 1;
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

/* Utility SimdMatrix (matrice row-major piatta): clamp/fill/map/toString. */
static double mxf_dotnet_min(double a, double b)
{
    if (isnan(a) || isnan(b)) return NAN;
    return a < b ? a : b;
}
static double mxf_dotnet_max(double a, double b)
{
    if (isnan(a) || isnan(b)) return NAN;
    return a > b ? a : b;
}

void gmb_mxf_clamp(double* data, int len, double min, double max)
{
    if (!data || len <= 0) return;
    for (int i = 0; i < len; i++)
        data[i] = mxf_dotnet_max(min, mxf_dotnet_min(max, data[i]));
}

void gmb_mxf_fill(double* data, int len, double value)
{
    if (!data || len <= 0) return;
    for (int i = 0; i < len; i++) data[i] = value;
}

void gmb_mxf_map_in_place(double* data, int len, gmb_mxf_map_fn fn, void* ctx)
{
    if (!data || len <= 0 || !fn) return;
    for (int i = 0; i < len; i++) data[i] = fn(data[i], ctx);
}

void gmb_mxf_map_new(const double* src, double* dst, int len, gmb_mxf_map_fn fn, void* ctx)
{
    if (!src || !dst || len <= 0 || !fn) return;
    for (int i = 0; i < len; i++) dst[i] = fn(src[i], ctx);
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

typedef struct { char d[32]; int n; int exp10; } mxf_dec_t;

/* Decimali shortest round-trip di un double positivo: digits senza zeri finali + esponente. */
static void mxf_shortest_dec(double av, mxf_dec_t* out)
{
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
    out->exp10 = epos ? atoi(epos + 1) : 0;
    out->n = 0;
    for (char* p = buf; p < (epos ? epos : buf + strlen(buf)); p++)
        if (*p >= '0' && *p <= '9' && out->n < (int)sizeof(out->d) - 1)
            out->d[out->n++] = *p;
    while (out->n > 1 && out->d[out->n - 1] == '0') out->n--;
    out->d[out->n] = '\0';
}

/* Formatta un double come double.ToString(InvariantCulture) di .NET:
 * shortest round-trip, fixed per esponente in [-4, 16], altrimenti scientifico E±NN. */
static int gmb_mxf_format_double(double v, char* out, size_t cap)
{
    if (isnan(v)) return snprintf(out, cap, "NaN");
    if (isinf(v)) return snprintf(out, cap, v > 0 ? "Infinity" : "-Infinity");
    if (v == 0.0) return snprintf(out, cap, signbit(v) ? "-0" : "0");
    int neg = signbit(v) ? 1 : 0;
    mxf_dec_t dec;
    mxf_shortest_dec(fabs(v), &dec);
    int exp10 = dec.exp10;
    char digits[32];
    int nd = dec.n;
    memcpy(digits, dec.d, (size_t)nd + 1);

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

/* Formato custom .NET "0.###" (culture-aware): decimali shortest round-trip arrotondati
 * a 3 cifre (half away from zero), separatore decimali/segno/simboli culturali, zeri finali
 * rimossi. */
static void mxf_append_0_3(mxf_sb_t* sb, double v, const char* dec_sep, const char* neg_sign,
                           const char* nan_sym, const char* pos_inf_sym, const char* neg_inf_sym)
{
    if (isnan(v)) { mxf_sb_puts(sb, nan_sym ? nan_sym : "NaN"); return; }
    if (isinf(v))
    {
        mxf_sb_puts(sb, v > 0 ? (pos_inf_sym ? pos_inf_sym : "Infinity")
                              : (neg_inf_sym ? neg_inf_sym : "-Infinity"));
        return;
    }
    int neg = signbit(v) ? 1 : 0;
    const char* nsign = neg_sign ? neg_sign : "-";
    if (v == 0.0)
    {
        if (neg) mxf_sb_puts(sb, nsign);
        mxf_sb_puts(sb, "0");
        return;
    }

    mxf_dec_t dec;
    mxf_shortest_dec(fabs(v), &dec);
    int k = dec.exp10 - dec.n + 4;
    char nbuf[400];
    size_t nl = 0;
    if (k >= 0)
    {
        if ((size_t)dec.n + (size_t)k >= sizeof(nbuf)) return;
        memcpy(nbuf, dec.d, (size_t)dec.n);
        nl = (size_t)dec.n;
        for (int i = 0; i < k; i++) nbuf[nl++] = '0';
    }
    else
    {
        int m = -k;
        if (m > dec.n)
        {
            nbuf[0] = '0';
            nl = 1;
        }
        else
        {
            uint64_t dint = 0;
            for (int i = 0; i < dec.n; i++) dint = dint * 10 + (uint64_t)(dec.d[i] - '0');
            uint64_t div = 1;
            for (int i = 0; i < m; i++) div *= 10;
            uint64_t q = dint / div;
            uint64_t r = dint % div;
            if (r * 2 >= div) q++;
            nl = (size_t)snprintf(nbuf, sizeof(nbuf), "%llu", (unsigned long long)q);
        }
    }

    char fixed_buf[430];
    size_t fl = 0, dotpos = 0;
    if (nl <= 3)
    {
        fixed_buf[fl++] = '0';
        dotpos = fl;
        fixed_buf[fl++] = '.';
        for (size_t i = 0; i < 3 - nl; i++) fixed_buf[fl++] = '0';
        memcpy(fixed_buf + fl, nbuf, nl);
        fl += nl;
    }
    else
    {
        memcpy(fixed_buf, nbuf, nl - 3);
        fl = nl - 3;
        dotpos = fl;
        fixed_buf[fl++] = '.';
        memcpy(fixed_buf + fl, nbuf + nl - 3, 3);
        fl += 3;
    }
    while (fl > dotpos + 1 && fixed_buf[fl - 1] == '0') fl--;
    if (fl == dotpos + 1 && fixed_buf[dotpos] == '.') fl--;
    fixed_buf[fl] = '\0';

    if (neg) mxf_sb_puts(sb, nsign);
    const char* sep = dec_sep && *dec_sep ? dec_sep : ".";
    if (strcmp(sep, ".") == 0 || fl <= dotpos || fixed_buf[dotpos] != '.')
    {
        mxf_sb_puts(sb, fixed_buf);
        return;
    }
    fixed_buf[dotpos] = '\0';
    mxf_sb_puts(sb, fixed_buf);
    mxf_sb_puts(sb, sep);
    mxf_sb_puts(sb, fixed_buf + dotpos + 1);
}

char* gmb_mxf_to_string(const double* data, int rows, int cols,
                        const char* dec_sep, const char* neg_sign,
                        const char* nan_sym, const char* pos_inf_sym, const char* neg_inf_sym,
                        const char* newline)
{
    if (!data || rows < 0 || cols < 0) return NULL;
    const char* nl = newline ? newline : "\n";
    size_t nll = strlen(nl);
    mxf_sb_t sb = {0};
    sb.ok = 1;
    for (int r = 0; r < rows; r++)
    {
        for (int c = 0; c < cols; c++)
        {
            mxf_append_0_3(&sb, data[(size_t)r * cols + c], dec_sep, neg_sign,
                           nan_sym, pos_inf_sym, neg_inf_sym);
            mxf_sb_put(&sb, "\t", 1);
        }
        mxf_sb_put(&sb, nl, nll);
    }
    if (!sb.buf) return strdup("");
    if (!sb.ok) { free(sb.buf); return NULL; }
    return sb.buf;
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

static int mxf_path_blank(const char* path)
{
    if (!path) return 1;
    while (*path == ' ' || *path == '\t' || *path == '\r' || *path == '\n') path++;
    return *path == '\0' ? 1 : 0;
}

static int mxf_save_text(const char* path, char* text)
{
    if (mxf_path_blank(path)) { free(text); return 1; }
    if (!text) return 2;
    FILE* f = fopen(path, "wb");
    if (!f) { free(text); return 2; }
    size_t len = strlen(text);
    int ok = (len == 0 || fwrite(text, 1, len, f) == len);
    if (fclose(f) != 0) ok = 0;
    free(text);
    return ok ? 0 : 2;
}

int gmb_mxf_save_csv(const char* path, const double* data, int rows, int cols, const char* sep)
{
    if (mxf_path_blank(path)) return 1;
    return mxf_save_text(path, gmb_mxf_to_csv(data, rows, cols, sep));
}

int gmb_mxf_save_json(const char* path, const double* data, int rows, int cols)
{
    if (mxf_path_blank(path)) return 1;
    return mxf_save_text(path, gmb_mxf_to_json(data, rows, cols));
}

static int mxf_path_readable(const char* path)
{
    if (mxf_path_blank(path)) return 0;
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

int gmb_mxf_load_csv_status(const char* path, const char* sep, double** out, int* rows, int* cols)
{
    if (out) *out = NULL;
    if (rows) *rows = 0;
    if (cols) *cols = 0;
    if (!mxf_path_readable(path)) return 1;
    return gmb_mxf_load_csv(path, sep, out, rows, cols) ? 0 : 2;
}

int gmb_mxf_load_json_status(const char* path, double** out, int* rows, int* cols)
{
    if (out) *out = NULL;
    if (rows) *rows = 0;
    if (cols) *cols = 0;
    if (!mxf_path_readable(path)) return 1;
    return gmb_mxf_load_json(path, out, rows, cols) ? 0 : 2;
}

void gmb_mxf_free(void* p) { free(p); }

/* ── Descrittore CommonLib.MatrixValue ─────────────────────────────────────────────── */
void gmb_matrix_desc_fill_identity(double* storage, int64_t rows, int64_t cols,
                                   int64_t row_stride, int64_t col_stride, int64_t offset)
{
    if (!storage || rows <= 0 || cols <= 0) return;
    int64_t d = rows < cols ? rows : cols;
    for (int64_t i = 0; i < d; i++)
        storage[offset + i * row_stride + i * col_stride] = 1.0;
}

int gmb_matrix_desc_is_contiguous(int64_t rows, int64_t cols,
                                  int64_t row_stride, int64_t col_stride)
{
    if (rows <= 1 || cols <= 1) return 1;
    return (col_stride == 1 && row_stride == cols) ? 1 : 0;
}

int gmb_matrix_desc_view(int64_t rows, int64_t cols, int64_t row_stride, int64_t col_stride,
                         int64_t offset, int64_t r0, int64_t c0, int64_t vrows, int64_t vcols,
                         int64_t* out_rows, int64_t* out_cols,
                         int64_t* out_row_stride, int64_t* out_col_stride, int64_t* out_offset)
{
    if (out_rows) *out_rows = 0;
    if (out_cols) *out_cols = 0;
    if (out_row_stride) *out_row_stride = 0;
    if (out_col_stride) *out_col_stride = 1;
    if (out_offset) *out_offset = 0;
    if (vrows < 0 || vcols < 0 || r0 < 0 || c0 < 0 ||
        r0 + vrows > rows || c0 + vcols > cols) return 0;
    if (out_rows) *out_rows = vrows;
    if (out_cols) *out_cols = vcols;
    if (out_row_stride) *out_row_stride = row_stride;
    if (out_col_stride) *out_col_stride = col_stride;
    if (out_offset) *out_offset = offset + r0 * row_stride + c0 * col_stride;
    return 1;
}

void gmb_matrix_desc_transpose(int64_t rows, int64_t cols, int64_t row_stride, int64_t col_stride,
                               int64_t offset, int64_t* out_rows, int64_t* out_cols,
                               int64_t* out_row_stride, int64_t* out_col_stride, int64_t* out_offset)
{
    if (out_rows) *out_rows = cols;
    if (out_cols) *out_cols = rows;
    if (out_row_stride) *out_row_stride = col_stride;
    if (out_col_stride) *out_col_stride = row_stride;
    if (out_offset) *out_offset = offset;
}

void gmb_matrix_desc_copy(const double* src, int64_t rows, int64_t cols,
                          int64_t src_row_stride, int64_t src_col_stride, int64_t src_offset,
                          double* dst, int64_t dst_row_stride, int64_t dst_col_stride,
                          int64_t dst_offset)
{
    if (!src || !dst || rows <= 0 || cols <= 0) return;
    for (int64_t r = 0; r < rows; r++)
        for (int64_t c = 0; c < cols; c++)
            dst[dst_offset + r * dst_row_stride + c * dst_col_stride] =
                src[src_offset + r * src_row_stride + c * src_col_stride];
}

void gmb_matrix_desc_intersection(int64_t rows1, int64_t cols1, int64_t rows2, int64_t cols2,
                                  int64_t* out_rows, int64_t* out_cols)
{
    int64_t r = rows1 < rows2 ? rows1 : rows2;
    int64_t c = cols1 < cols2 ? cols1 : cols2;
    if (r < 0) r = 0;
    if (c < 0) c = 0;
    if (out_rows) *out_rows = r;
    if (out_cols) *out_cols = c;
}

/* Ancora il link della dylib con gmb_matrix_extra.o (gmb_runtime è statica: un oggetto
 * non referenziato verrebbe scartato dal linker e i suoi simboli non sarebbero esportati). */
int64_t gmb_matrix_flat_extra_anchor(int64_t h)
{
    return gmb_matrix_add_new(h, h);
}

static char* mxf_copy_text(const char* s)
{
    size_t n = strlen(s) + 1;
    char* out = (char*)malloc(n);
    if (out) memcpy(out, s, n);
    return out;
}

static char* mxf_format2(const char* fmt, const char* a, const char* b)
{
    const char* pa = a ? a : "";
    const char* pb = b ? b : "";
    size_t cap = strlen(fmt) + strlen(pa) + strlen(pb) + 32;
    char* out = (char*)malloc(cap);
    if (out) snprintf(out, cap, fmt, pa, pb);
    return out;
}

static char* mxf_format1(const char* fmt, const char* a)
{
    const char* pa = a ? a : "";
    size_t cap = strlen(fmt) + strlen(pa) + 32;
    char* out = (char*)malloc(cap);
    if (out) snprintf(out, cap, fmt, pa);
    return out;
}

char* gmb_mxf_error_text(int kind, const char* a, const char* b)
{
    const char* s = NULL;
    switch (kind) {
        case 1: return mxf_format2("LINALG.%s: kernel C `%s` non disponibile (libgmb_matrix_flat).", a, b);
        case 2: return mxf_format2("LINALG.%s: kernel C `%s` non disponibile o sistema non risolvibile (libgmb_matrix_flat).", a, b);
        case 3: return mxf_format1("SIMDMATRIX.%s: kernel C non disponibile (libgmb_matrix_flat).", a);
        case 4: return mxf_format1("SIMDMATRIX.%s: kernel C non disponibile o decomposizione rifiutata (libgmb_matrix_flat).", a);
        case 5: return mxf_format2("SIMDMATRIX.%s: %s dal kernel C.", a, b);
        case 6: s = "SIMDMATRIX.SLICE: kernel C non disponibile o slice non valido (libgmb_matrix_flat)."; break;
        case 7: return mxf_format1("Salvataggio CSV fallito: %s", a);
        case 8: return mxf_format1("Salvataggio JSON fallito: %s", a);
        case 9: return mxf_format1("File CSV non trovato: %s", a);
        case 10: return mxf_format1("Il file CSV non contiene una matrice valida: %s", a);
        case 11: return mxf_format1("File JSON non trovato: %s", a);
        case 12: s = "LINALG.SIGNM: kernel C `gmb_matrix_signm` non disponibile (libgmb_matrix_flat). L'implementazione gestita è stata rimossa: la fonte è una sola (C)."; break;
        case 13: s = "solve_triangular richiede matrice quadrata e vettore compatibile."; break;
        case 14: s = "eig richiede una matrice quadrata."; break;
        case 15: s = "schur richiede una matrice quadrata."; break;
        case 16: s = "Il determinante richiede una matrice quadrata."; break;
        case 17: s = "Dimensioni vettore incompatibili."; break;
        case 18: s = "Matrix must be square"; break;
        case 19: s = "expm richiede una matrice quadrata."; break;
        case 20: s = "sqrtm richiede una matrice quadrata."; break;
        case 21: s = "logm richiede una matrice quadrata."; break;
        case 22: s = "hessenberg richiede una matrice quadrata."; break;
        case 23: s = "Mismatched dimensions"; break;
        case 24: s = "Dimension mismatch"; break;
        case 25: s = "Dimension mismatch for matrix multiplication"; break;
        case 26: s = "Dimension mismatch for matrix-vector multiplication"; break;
        case 27: s = "Dimension mismatch for vector-matrix multiplication"; break;
        case 28: s = "Row vector wrong length"; break;
        case 29: s = "Col vector wrong length"; break;
        case 30: s = "Row mismatch"; break;
        case 31: s = "Column mismatch"; break;
        case 32: s = "Total size mismatch"; break;
        case 33: s = "Matrix is singular"; break;
        case 34: s = "LU: Matrix must be square"; break;
        case 35: s = "Percorso CSV mancante."; break;
        case 36: s = "Percorso JSON mancante."; break;
        case 37: s = "Il file JSON non contiene una matrice valida."; break;
        case 38: s = "FromFlat: dimensioni incompatibili."; break;
        default: s = ""; break;
    }
    return mxf_copy_text(s);
}

void gmb_mxf_error_free(void* p) { free(p); }
