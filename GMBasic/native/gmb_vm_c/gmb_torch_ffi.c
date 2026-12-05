/* gmb_torch_ffi.c — adattatori ABI FFI per il namespace TORCH (77 funzioni).
 *
 * PERCHÉ. Le 77 funzioni TORCH erano builtin: IL/PCode passavano da `MlNativeEngine`
 * (P/Invoke) e VM/C + C99Native chiamavano direttamente `gmb_ml_*`. La logica era già
 * tutta in C (`gmb_ml.h`, host libtorch via `gmb_torch`), ma la SUPERFICIE BASIC viveva
 * nel namespace builtin. Qui diventa un modulo FFI (`shared/include/torch.inc`) con UNA
 * sola implementazione per le 4 gambe (§0bis): IL/PCode arrivano via P/Invoke alla stessa
 * dylib (`libgmb_bsp`), che linka `gmb_torch`.
 *
 * DOVE VIVE. `libgmb_bsp` (target SHARED della VM/C), accanto a `ofx_vecdb_*`/`ofx_ai_*`.
 *
 * ABI. Handle = int64_t (>0; -1/negativo = errore). BOOL BASIC = -1/0 per ALLCLOSE
 * (contratto verificato dai MiniTest), 1/0 per LOADED (comportamento C99/VM-C storico).
 * Le stringhe tornano `char*` malloc → buffer per-thread (vdb_ret_str-like). Gli array
 * (TOARRAY/SHAPE/TOPK/ARGSORT/ONEHOT/CLIP/NORMALIZE/STANDARDIZE) usano la coppia
 * `_n`/`_i` con cache TLS: `_n` costruisce, `_i` legge (nessun tetto fisso).
 *
 * LIB NOT CARICATA. Non si solleva un errore (su IL/PCode un `gmb_raise_error` non
 * gestito farebbe `exit(6)` dentro P/Invoke): si chiama `gmb_ml_load_lib()` una volta e si
 * lasciano i codici d'errore documentati dell'API (`GMB_ML_NOTLOADED`, handle < 0, "").
 */
#include "gmb_torch.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#define GMB_TR_TLS __declspec(thread)
#else
#define GMB_TR_TLS __thread
#endif

/* ── stringhe: buffer per-thread ───────────────────────────────────────────── */
static GMB_TR_TLS char* g_tr_buf;
static GMB_TR_TLS size_t g_tr_cap;

static const char* tr_ret(char* s)
{
    size_t n = s ? strlen(s) : 0;
    if (n + 1 > g_tr_cap)
    {
        char* nb = (char*)realloc(g_tr_buf, n + 1);
        if (!nb) { free(s); return ""; }
        g_tr_buf = nb;
        g_tr_cap = n + 1;
    }
    if (n) memcpy(g_tr_buf, s, n);
    g_tr_buf[n] = 0;
    free(s);
    return g_tr_buf;
}

/* ── array: cache TLS (una voce) ───────────────────────────────────────────── */
static GMB_TR_TLS double* g_tr_arr;
static GMB_TR_TLS long g_tr_n;
static GMB_TR_TLS char g_tr_key[192];

static long tr_store(const char* key, double* v, long n)
{
    if (strcmp(g_tr_key, key) == 0) { free(v); return g_tr_n; }   /* stessa chiamata */
    free(g_tr_arr);
    g_tr_arr = v;
    g_tr_n = n;
    snprintf(g_tr_key, sizeof g_tr_key, "%s", key);
    return n;
}

static double tr_get(const char* key, int64_t idx)
{
    if (strcmp(g_tr_key, key) != 0 || idx < 0 || idx >= g_tr_n) return 0.0;
    return g_tr_arr[idx];
}

static long tr_fill_from_handle(int64_t h, const char* key)
{
    int r = gmb_ml_tensor_rows(h);
    int c = gmb_ml_tensor_cols(h);
    if (r < 0 || c < 0) return tr_store(key, NULL, 0);
    long n = (long)r * (long)c;
    if (n <= 0) return tr_store(key, NULL, 0);
    double* v = (double*)malloc(sizeof(double) * (size_t)n);
    if (!v) return tr_store(key, NULL, 0);
    int got = gmb_ml_tensor_toarray(h, v, (int)n);
    if (got < 0) { free(v); return tr_store(key, NULL, 0); }
    return tr_store(key, v, got);
}

/* La lib ML è un host esterno: `gmb_ml_load_lib` è idempotente e cachato dal loader.
 * Il risultato NON blocca la chiamata: se manca, le `gmb_ml_*` tornano i loro codici. */
static int tr_ready(void)
{
    static GMB_TR_TLS int state = -1;   /* -1 = mai provato, 0 = non caricata, 1 = ok */
    if (state < 0) state = (gmb_ml_load_lib() == GMB_ML_OK) ? 1 : 0;
    return state;
}

/* ── loader / info ────────────────────────────────────────────────────────── */
const char* ofx_torch_device(void)
{
    tr_ready();
    int d = gmb_ml_active_device();
    return tr_ret(strdup(d == GMB_ML_DEV_CUDA ? "cuda"
                    : d == GMB_ML_DEV_ROCM ? "rocm"
                    : d == GMB_ML_DEV_METAL ? "metal" : "cpu"));
}

const char* ofx_torch_libpath(void)
{
    tr_ready();
    char buf[1024];
    buf[0] = 0;
    /* gmb_ml_lib_path ritorna NONZERO in caso di successo (convenzione opposta a
     * dtype/device/available, che ritornano 0): con `!= 0 → ""` LIBPATH era sempre
     * vuoto (MiniTest torch/libpath: "no" invece di "ok"). */
    if (gmb_ml_lib_path(buf, (int)sizeof buf) == 0) buf[0] = 0;
    return tr_ret(strdup(buf));
}

int64_t ofx_torch_loaded(void)
{
    return gmb_ml_loaded() != 0 ? 1 : 0;
}

const char* ofx_torch_available(void)
{
    char buf[64];
    buf[0] = 0;
    if (gmb_ml_available(buf, (int)sizeof buf) != 0) buf[0] = 0;
    return tr_ret(strdup(buf));
}

const char* ofx_torch_dtype(int64_t h)
{
    tr_ready();
    char buf[16];
    buf[0] = 0;
    if (gmb_ml_tensor_dtype(h, buf, (int)sizeof buf) != 0) buf[0] = 0;
    return tr_ret(strdup(buf));
}

const char* ofx_torch_deviceof(int64_t h)
{
    tr_ready();
    char buf[16];
    buf[0] = 0;
    if (gmb_ml_tensor_device(h, buf, (int)sizeof buf) != 0) buf[0] = 0;
    return tr_ret(strdup(buf));
}

const char* ofx_torch_model_state(int64_t m)
{
    tr_ready();
    char buf[512];
    buf[0] = 0;
    if (gmb_ml_model_state(m, buf, (int)sizeof buf) != 0) buf[0] = 0;
    return tr_ret(strdup(buf));
}

const char* ofx_torch_textdecode(int64_t h)
{
    tr_ready();
    char buf[65536];
    buf[0] = 0;
    if (gmb_ml_text_decode(h, buf, (int)sizeof buf) != 0) buf[0] = 0;
    return tr_ret(strdup(buf));
}

/* ── tensor: costruttori / aritmetica / accesso ───────────────────────────── */
int64_t ofx_torch_create(int64_t rows, int64_t cols)
{ tr_ready(); return gmb_ml_tensor_create((int)rows, (int)cols, gmb_ml_active_device()); }

int64_t ofx_torch_from(const double* data, int64_t data_n)
{ tr_ready(); return gmb_ml_tensor_from(1, (int)data_n, data, gmb_ml_active_device()); }

int64_t ofx_torch_add(int64_t a, int64_t b) { return gmb_ml_tensor_add(a, b); }
int64_t ofx_torch_sub(int64_t a, int64_t b) { return gmb_ml_tensor_sub(a, b); }
int64_t ofx_torch_mul(int64_t a, int64_t b) { return gmb_ml_tensor_mul(a, b); }
int64_t ofx_torch_div(int64_t a, int64_t b) { return gmb_ml_tensor_div(a, b); }
int64_t ofx_torch_matmul(int64_t a, int64_t b) { return gmb_ml_tensor_matmul(a, b); }
int64_t ofx_torch_relu(int64_t a) { return gmb_ml_tensor_relu(a); }
int64_t ofx_torch_sigmoid(int64_t a) { return gmb_ml_tensor_sigmoid(a); }
int64_t ofx_torch_tanh(int64_t a) { return gmb_ml_tensor_tanh(a); }
int64_t ofx_torch_softmax(int64_t a) { return gmb_ml_tensor_softmax(a); }
int64_t ofx_torch_exp(int64_t a) { return gmb_ml_tensor_exp(a); }
int64_t ofx_torch_log(int64_t a) { return gmb_ml_tensor_log(a); }
int64_t ofx_torch_sqrt(int64_t a) { return gmb_ml_tensor_sqrt(a); }
int64_t ofx_torch_abs(int64_t a) { return gmb_ml_tensor_abs(a); }
int64_t ofx_torch_gelu(int64_t a) { return gmb_ml_tensor_gelu(a); }
int64_t ofx_torch_pow(int64_t a, double p) { return gmb_ml_tensor_pow(a, p); }
int64_t ofx_torch_transpose(int64_t a) { return gmb_ml_tensor_transpose(a); }
int64_t ofx_torch_reshape(int64_t a, int64_t rows, int64_t cols)
{ return gmb_ml_tensor_reshape(a, (int)rows, (int)cols); }
int64_t ofx_torch_permute(int64_t a, int64_t d0, int64_t d1)
{ return gmb_ml_tensor_permute(a, (int)d0, (int)d1); }
int64_t ofx_torch_slice(int64_t a, int64_t dim, int64_t start, int64_t end)
{ return gmb_ml_tensor_slice(a, (int)dim, (int)start, (int)end); }
int64_t ofx_torch_concat(int64_t a, int64_t b) { return gmb_ml_tensor_concat(a, b); }
int64_t ofx_torch_stack(int64_t a, int64_t b) { return gmb_ml_tensor_stack(a, b); }
int64_t ofx_torch_split(int64_t a, int64_t index, int64_t n)
{ return gmb_ml_tensor_split(a, (int)index, (int)n); }
int64_t ofx_torch_argmax(int64_t a) { return gmb_ml_tensor_argmax(a); }

/* i/j sono indici INTERI: nel .inc sono dichiarati LONG, quindi arrivano nei registri
 * interi (gmb_int_t). Con `double` qui la chiamata leggeva registri FP mai inizializzati
 * (stesso bug ABI di AIVECTOR.SEARCH): il valore tornava garbage (7.9e-275). */
double ofx_torch_get(int64_t h, int64_t i, int64_t j) { return gmb_ml_tensor_get(h, (int)i, (int)j); }
double ofx_torch_set(int64_t h, int64_t i, int64_t j, double v)
{ gmb_ml_tensor_set(h, (int)i, (int)j, v); return v; }
int64_t ofx_torch_free(int64_t h) { gmb_ml_tensor_free(h); return 0; }

int64_t ofx_torch_allclose(int64_t a, int64_t b, double tol)
{ return gmb_ml_tensor_allclose(a, b, tol) ? -1 : 0; }

double ofx_torch_sum(int64_t h) { return gmb_ml_tensor_sum(h); }
double ofx_torch_mean(int64_t h) { return gmb_ml_tensor_mean(h); }
double ofx_torch_max(int64_t h) { return gmb_ml_tensor_max(h); }
double ofx_torch_min(int64_t h) { return gmb_ml_tensor_min(h); }

int64_t ofx_torch_zeros(int64_t r, int64_t c)
{ tr_ready(); return gmb_ml_tensor_zeros((int)r, (int)c, gmb_ml_active_device()); }
int64_t ofx_torch_ones(int64_t r, int64_t c)
{ tr_ready(); return gmb_ml_tensor_ones((int)r, (int)c, gmb_ml_active_device()); }
int64_t ofx_torch_eye(int64_t n)
{ tr_ready(); return gmb_ml_tensor_eye((int)n, gmb_ml_active_device()); }
int64_t ofx_torch_randn(int64_t r, int64_t c)
{ tr_ready(); return gmb_ml_tensor_randn((int)r, (int)c, gmb_ml_active_device()); }

double ofx_torch_similarity(int64_t a, int64_t b, const char* metric)
{ return gmb_ml_similarity(a, b, (metric && metric[0]) ? metric : "euclidean"); }

/* ── array-returning (coppia _n/_i con cache TLS) ──────────────────────────── */
long ofx_torch_toarray_n(int64_t h)
{
    char key[64];
    snprintf(key, sizeof key, "toarray:%lld", (long long)h);
    tr_ready();
    return tr_fill_from_handle(h, key);
}
double ofx_torch_toarray_i(int64_t h, int64_t idx)
{
    char key[64];
    snprintf(key, sizeof key, "toarray:%lld", (long long)h);
    return tr_get(key, idx);
}

long ofx_torch_shape_n(int64_t h)
{
    char key[64];
    snprintf(key, sizeof key, "shape:%lld", (long long)h);
    tr_ready();
    int r = gmb_ml_tensor_rows(h);
    int c = gmb_ml_tensor_cols(h);
    if (r < 0 || c < 0) return tr_store(key, NULL, 0);
    double* v = (double*)malloc(2 * sizeof(double));
    if (!v) return tr_store(key, NULL, 0);
    v[0] = (double)r;
    v[1] = (double)c;
    return tr_store(key, v, 2);
}
double ofx_torch_shape_i(int64_t h, int64_t idx)
{
    char key[64];
    snprintf(key, sizeof key, "shape:%lld", (long long)h);
    return tr_get(key, idx);
}

/* topk/argsort/onehot/clamp/normalize/standardize: l'API crea un NUOVO handle, lo si
 * converte in array e lo si libera (come il bridge managed, che fa handle→array→free). */
static long tr_result_handle(int64_t t, const char* key)
{
    long n = (t < 0) ? tr_store(key, NULL, 0) : tr_fill_from_handle(t, key);
    if (t >= 0) gmb_ml_tensor_free(t);
    return n;
}

long ofx_torch_topk_n(int64_t h, int64_t k)
{
    char key[96];
    snprintf(key, sizeof key, "topk:%lld:%lld", (long long)h, (long long)k);
    tr_ready();
    return tr_result_handle(gmb_ml_tensor_topk(h, (int)k), key);
}
double ofx_torch_topk_i(int64_t h, int64_t k, int64_t idx)
{
    char key[96];
    snprintf(key, sizeof key, "topk:%lld:%lld", (long long)h, (long long)k);
    return tr_get(key, idx);
}

long ofx_torch_argsort_n(int64_t h)
{
    char key[64];
    snprintf(key, sizeof key, "argsort:%lld", (long long)h);
    tr_ready();
    return tr_result_handle(gmb_ml_tensor_argsort(h), key);
}
double ofx_torch_argsort_i(int64_t h, int64_t idx)
{
    char key[64];
    snprintf(key, sizeof key, "argsort:%lld", (long long)h);
    return tr_get(key, idx);
}

long ofx_torch_onehot_n(int64_t idx, int64_t n)
{
    char key[96];
    snprintf(key, sizeof key, "onehot:%lld:%lld", (long long)idx, (long long)n);
    tr_ready();
    return tr_result_handle(gmb_ml_tensor_onehot((int)idx, (int)n), key);
}
double ofx_torch_onehot_i(int64_t idx, int64_t n, int64_t i)
{
    char key[96];
    snprintf(key, sizeof key, "onehot:%lld:%lld", (long long)idx, (long long)n);
    return tr_get(key, i);
}

long ofx_torch_clip_n(int64_t h, double lo, double hi)
{
    char key[128];
    snprintf(key, sizeof key, "clip:%lld:%.17g:%.17g", (long long)h, lo, hi);
    tr_ready();
    return tr_result_handle(gmb_ml_tensor_clamp(h, lo, hi), key);
}
double ofx_torch_clip_i(int64_t h, double lo, double hi, int64_t idx)
{
    char key[128];
    snprintf(key, sizeof key, "clip:%lld:%.17g:%.17g", (long long)h, lo, hi);
    return tr_get(key, idx);
}

long ofx_torch_normalize_n(int64_t h)
{
    char key[64];
    snprintf(key, sizeof key, "normalize:%lld", (long long)h);
    tr_ready();
    return tr_result_handle(gmb_ml_tensor_normalize(h), key);
}
double ofx_torch_normalize_i(int64_t h, int64_t idx)
{
    char key[64];
    snprintf(key, sizeof key, "normalize:%lld", (long long)h);
    return tr_get(key, idx);
}

long ofx_torch_standardize_n(int64_t h)
{
    char key[64];
    snprintf(key, sizeof key, "standardize:%lld", (long long)h);
    tr_ready();
    return tr_result_handle(gmb_ml_tensor_standardize(h), key);
}
double ofx_torch_standardize_i(int64_t h, int64_t idx)
{
    char key[64];
    snprintf(key, sizeof key, "standardize:%lld", (long long)h);
    return tr_get(key, idx);
}

/* ── metriche testuali (stessa formula del runtime C: gmb_rag_eval.c) ──────── */
double ofx_torch_bleu(const char* ref, const char* hyp) { return gmb_bleu_score(ref, hyp); }
double ofx_torch_rouge(const char* ref, const char* hyp) { return gmb_rouge_l(ref, hyp); }

/* ── model / training ─────────────────────────────────────────────────────── */
int64_t ofx_torch_model_create(const char* arch, const char* cfg)
{
    tr_ready();
    return gmb_ml_model_create((arch && arch[0]) ? arch : "linear", (cfg && cfg[0]) ? cfg : "{}");
}
int64_t ofx_torch_model_free(int64_t m) { gmb_ml_model_free(m); return 0; }

int64_t ofx_torch_train_step(int64_t m, int64_t x, int64_t y, const char* opt, const char* loss,
                             double lr, const char* opts)
{
    tr_ready();
    const char* o = (opt && opt[0]) ? opt : "adam";
    const char* l = (loss && loss[0]) ? loss : "mse";
    if (opts && opts[0]) return gmb_ml_model_train_step_ex(m, x, y, o, l, lr, opts);
    return gmb_ml_model_train_step(m, x, y, o, l, lr);
}

double ofx_torch_model_dpo_step(int64_t ms, int64_t mr, int64_t x, int64_t c, int64_t r, const char* opts)
{
    tr_ready();
    return gmb_ml_model_dpo_step(ms, mr, x, c, r, (opts && opts[0]) ? opts : "{}");
}

double ofx_torch_model_loss(int64_t m, int64_t x, int64_t y) { return gmb_ml_model_loss(m, x, y); }
int64_t ofx_torch_model_forward(int64_t m, int64_t in) { return gmb_ml_model_forward(m, in); }
int64_t ofx_torch_model_parameters(int64_t m) { return gmb_ml_model_parameters(m); }
int64_t ofx_torch_model_input(int64_t m) { return gmb_ml_model_input(m); }
int64_t ofx_torch_model_output(int64_t m) { return gmb_ml_model_output(m); }

int64_t ofx_torch_model_save(int64_t m, const char* path)
{ tr_ready(); return gmb_ml_model_save(m, path ? path : ""); }
int64_t ofx_torch_model_load(int64_t m, const char* path)
{ tr_ready(); return gmb_ml_model_load(m, path ? path : ""); }
int64_t ofx_torch_model_reset(int64_t m) { tr_ready(); return gmb_ml_model_reset(m); }
int64_t ofx_torch_model_export(int64_t m, const char* path, const char* format)
{
    tr_ready();
    return gmb_ml_model_export(m, path ? path : "", (format && format[0]) ? format : "flat");
}

int64_t ofx_torch_text_encode(const char* text)
{ tr_ready(); return gmb_ml_text_encode(text ? text : ""); }

int64_t ofx_torch_dataset_load(const char* path, const char* opts)
{ tr_ready(); return gmb_ml_dataset_load_text(path ? path : "", (opts && opts[0]) ? opts : "{}"); }

int64_t ofx_torch_imatrix_load(const char* path)
{ tr_ready(); return gmb_ml_imatrix_load_t(path ? path : ""); }

int64_t ofx_torch_imatrix_ranks(const char* path, int64_t min_rank, int64_t max_rank)
{ tr_ready(); return gmb_ml_imatrix_ranks_t(path ? path : "", (int)min_rank, (int)max_rank); }

double ofx_torch_loss_mse(int64_t y, int64_t yh) { return gmb_ml_loss(y, yh, "mse"); }
double ofx_torch_loss_ce(int64_t y, int64_t yh) { return gmb_ml_loss(y, yh, "crossentropy"); }
double ofx_torch_loss_binary(int64_t y, int64_t yh) { return gmb_ml_loss(y, yh, "binary"); }
double ofx_torch_accuracy(int64_t y, int64_t yh) { return gmb_ml_accuracy(y, yh); }
