/* gmb_onnx.c — provider ONNX (embedding BERT + cross-encoder) per il motore RAG C.
 *
 * Parità C#:
 *  - `OnnxEmbeddingProvider`: vocab.txt accanto al modello (o esplicito), WordPiece
 *    (port LLMToken, identico al C#), input_ids/attention_mask/token_type_ids,
 *    mean-pool su last_hidden_state (o output già pooled) e normalizzazione L2.
 *  - `OnnxCrossEncoderReranker`: [CLS] query [SEP] document [SEP] con token_type_ids,
 *    logit (output[1] se 2 classi) → sigmoid.
 *
 * onnxruntime NON è linkato: si fa dlopen di `libonnxruntime` (accanto a questa dylib,
 * poi per nome) e si usa la C API vendored (`onnxruntime_c_api.h`, MIT). Il tokenizer
 * è `llmtoken` di LLMEnv (port 1:1 del C#, validato col golden HF): nessuna seconda
 * implementazione.
 */
#include "gmb_onnx.h"
#include "llmtoken_wordpiece.h"
#include "onnxruntime_c_api.h"

#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GMB_ONNX_MAX_INPUTS 16
#define GMB_ONNX_MAX_SEQ 512

static char g_err[512];
const char* gmb_onnx_last_error(void) { return g_err; }

/* ── ORT: caricamento dinamico + env/api una volta sola ── */
typedef const OrtApiBase* (*ort_get_api_base_fn)(void);
static const OrtApi* g_api;
static OrtEnv* g_env;
static void* g_ort_lib;

static int ort_load(void)
{
    if (g_api) return 0;
    const char* cands[4];
    int n = 0;
#if defined(__APPLE__)
    cands[n++] = "libonnxruntime.dylib";
#elif defined(_WIN32)
    cands[n++] = "onnxruntime.dll";
#else
    cands[n++] = "libonnxruntime.so";
#endif
    /* accanto a questa dylib (dladdr sul simbolo locale) */
    char beside[1200] = "";
    Dl_info di;
    if (dladdr((void*)ort_load, &di) && di.dli_fname)
    {
        snprintf(beside, sizeof beside, "%s", di.dli_fname);
        char* slash = strrchr(beside, '/');
        if (slash)
        {
            *slash = 0;
#if defined(__APPLE__)
            snprintf(beside + strlen(beside), sizeof(beside) - strlen(beside), "/libonnxruntime.dylib");
#elif defined(_WIN32)
            snprintf(beside + strlen(beside), sizeof(beside) - strlen(beside), "/onnxruntime.dll");
#else
            snprintf(beside + strlen(beside), sizeof(beside) - strlen(beside), "/libonnxruntime.so");
#endif
        }
    }
    if (beside[0]) g_ort_lib = dlopen(beside, RTLD_NOW | RTLD_LOCAL);
    if (!g_ort_lib) g_ort_lib = dlopen(cands[0], RTLD_NOW | RTLD_LOCAL);
    if (!g_ort_lib)
    {
        snprintf(g_err, sizeof g_err, "ONNX Runtime non caricato (%s): %s", cands[0], dlerror());
        return -1;
    }
    ort_get_api_base_fn get_base = (ort_get_api_base_fn)dlsym(g_ort_lib, "OrtGetApiBase");
    if (!get_base || !get_base())
    {
        snprintf(g_err, sizeof g_err, "ONNX Runtime: OrtGetApiBase assente");
        return -1;
    }
    g_api = get_base()->GetApi(ORT_API_VERSION);
    if (!g_api)
    {
        snprintf(g_err, sizeof g_err, "ONNX Runtime: API versione %d non disponibile", ORT_API_VERSION);
        return -1;
    }
    if (g_api->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "gmbonnx", &g_env) != NULL)
    {
        snprintf(g_err, sizeof g_err, "ONNX Runtime: CreateEnv fallita");
        g_api = NULL;
        return -1;
    }
    return 0;
}

/* ── cache sessione + tokenizer (una entry, come i provider managed) ── */
typedef struct
{
    char model[1024];
    OrtSession* sess;
    char* in_names[GMB_ONNX_MAX_INPUTS];
    size_t n_in;
    char* out_name;
} onnx_sess;

static onnx_sess g_sess;
static char g_tok_vocab[1024];
static llmtoken_wp_tok* g_tok;

static void onnx_sess_free(void)
{
    if (!g_api) return;
    OrtAllocator* alloc = NULL;
    g_api->GetAllocatorWithDefaultOptions(&alloc);
    for (size_t i = 0; i < g_sess.n_in; i++)
        if (g_sess.in_names[i]) { if (alloc) g_api->AllocatorFree(alloc, g_sess.in_names[i]); }
    if (g_sess.out_name && alloc) g_api->AllocatorFree(alloc, g_sess.out_name);
    if (g_sess.sess) g_api->ReleaseSession(g_sess.sess);
    memset(&g_sess, 0, sizeof g_sess);
}

static int onnx_session_open(const char* model)
{
    if (g_sess.sess && strcmp(g_sess.model, model) == 0) return 0;
    onnx_sess_free();
    OrtSessionOptions* so = NULL;
    if (g_api->CreateSessionOptions(&so) != NULL) { snprintf(g_err, sizeof g_err, "ONNX: CreateSessionOptions"); return -1; }
    OrtSession* s = NULL;
    if (g_api->CreateSession(g_env, model, so, &s) != NULL)
    {
        g_api->ReleaseSessionOptions(so);
        snprintf(g_err, sizeof g_err, "ONNX: modello non caricabile: %s", model);
        return -1;
    }
    g_api->ReleaseSessionOptions(so);
    OrtAllocator* alloc = NULL;
    g_api->GetAllocatorWithDefaultOptions(&alloc);
    size_t n_in = 0, n_out = 0;
    if (g_api->SessionGetInputCount(s, &n_in) != NULL || g_api->SessionGetOutputCount(s, &n_out) != NULL
        || n_in == 0 || n_in > GMB_ONNX_MAX_INPUTS || n_out == 0)
    {
        g_api->ReleaseSession(s);
        snprintf(g_err, sizeof g_err, "ONNX: input/output del modello non validi");
        return -1;
    }
    for (size_t i = 0; i < n_in; i++)
    {
        char* nm = NULL;
        if (g_api->SessionGetInputName(s, i, alloc, &nm) != NULL || !nm)
        {
            g_api->ReleaseSession(s);
            snprintf(g_err, sizeof g_err, "ONNX: nome input %zu non leggibile", i);
            return -1;
        }
        g_sess.in_names[i] = nm;          /* posseduto da ORT: liberato in onnx_sess_free */
        g_sess.n_in++;
    }
    /* output preferito come il C#: sentence/embedding/logit/score/output, altrimenti il primo */
    char* chosen = NULL;
    for (size_t i = 0; i < n_out && !chosen; i++)
    {
        char* nm = NULL;
        if (g_api->SessionGetOutputName(s, i, alloc, &nm) == NULL && nm)
        {
            if (strcasestr(nm, "sentence") || strcasestr(nm, "embedding") || strcasestr(nm, "logit")
                || strcasestr(nm, "score") || strcasecmp(nm, "output") == 0)
                chosen = nm;
            else
                g_api->AllocatorFree(alloc, nm);
        }
    }
    if (!chosen)
    {
        char* nm = NULL;
        if (g_api->SessionGetOutputName(s, 0, alloc, &nm) == NULL && nm) chosen = nm;
    }
    if (!chosen)
    {
        g_api->ReleaseSession(s);
        snprintf(g_err, sizeof g_err, "ONNX: nome output non leggibile");
        return -1;
    }
    g_sess.out_name = chosen;
    g_sess.sess = s;
    snprintf(g_sess.model, sizeof g_sess.model, "%s", model);
    return 0;
}

static int tok_load(const char* vocab)
{
    if (g_tok && strcmp(g_tok_vocab, vocab) == 0) return 0;
    if (g_tok) { llmtoken_wp_tok_free(g_tok); g_tok = NULL; g_tok_vocab[0] = 0; }
    g_tok = llmtoken_wp_tok_load(vocab);
    if (!g_tok)
    {
        snprintf(g_err, sizeof g_err, "ONNX: vocab.txt non caricabile: %s", vocab);
        return -1;
    }
    snprintf(g_tok_vocab, sizeof g_tok_vocab, "%s", vocab);
    return 0;
}

/* vocab default: accanto al modello (parità OnnxEmbeddingProvider). */
static void vocab_beside_model(const char* model, const char* vocab, char* out, size_t cap)
{
    if (vocab && vocab[0]) { snprintf(out, cap, "%s", vocab); return; }
    snprintf(out, cap, "%s", model);
    char* slash = strrchr(out, '/');
    if (slash) snprintf(slash + 1, cap - (size_t)(slash + 1 - out), "vocab.txt");
    else snprintf(out, cap, "vocab.txt");
}

/* Esegue la sessione con ids/mask/types (int32 → int64) e ritorna il buffer output
 * (malloc) e il numero di elementi; il chiamante libera. */
static int onnx_run(const char* model, const char* vocab, const int32_t* ids, const int32_t* mask,
                    const int32_t* types, int seq, float** out_data, size_t* out_n)
{
    if (ort_load() != 0) return -1;
    if (onnx_session_open(model) != 0) return -1;
    if (tok_load(vocab) != 0) return -1;
    *out_data = NULL; *out_n = 0;

    OrtMemoryInfo* mi = NULL;
    if (g_api->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &mi) != NULL)
    {
        snprintf(g_err, sizeof g_err, "ONNX: CreateCpuMemoryInfo");
        return -1;
    }
    int64_t shape[2] = {1, (int64_t)seq};
    int64_t* i64 = (int64_t*)malloc(sizeof(int64_t) * (size_t)seq * 3);
    if (!i64) { g_api->ReleaseMemoryInfo(mi); return -1; }
    for (int i = 0; i < seq; i++) { i64[i] = ids[i]; i64[seq + i] = mask[i]; i64[2 * seq + i] = types[i]; }

    const char* in_names[GMB_ONNX_MAX_INPUTS];
    OrtValue* in_vals[GMB_ONNX_MAX_INPUTS];
    size_t n_in = 0;
    int rc = -1;
    for (size_t i = 0; i < g_sess.n_in; i++)
    {
        int64_t* src = NULL;
        if (strcasestr(g_sess.in_names[i], "input_ids")) src = i64;
        else if (strcasestr(g_sess.in_names[i], "attention_mask")) src = i64 + seq;
        else if (strcasestr(g_sess.in_names[i], "token_type")) src = i64 + 2 * seq;
        else continue;   /* come il C#: input sconosciuto non inviato */
        OrtValue* v = NULL;
        if (g_api->CreateTensorWithDataAsOrtValue(mi, src, sizeof(int64_t) * (size_t)seq, shape, 2,
                                                  ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64, &v) != NULL)
        {
            snprintf(g_err, sizeof g_err, "ONNX: CreateTensor input '%s'", g_sess.in_names[i]);
            goto done;
        }
        in_names[n_in] = g_sess.in_names[i];
        in_vals[n_in] = v;
        n_in++;
    }
    if (n_in == 0)
    {
        snprintf(g_err, sizeof g_err, "ONNX: nessun input riconosciuto (input_ids/attention_mask)");
        goto done;
    }
    {
        OrtValue* outs[1] = {0};
        const char* out_names[1] = {g_sess.out_name};
        if (g_api->Run(g_sess.sess, NULL, in_names, (const OrtValue* const*)in_vals, n_in,
                       out_names, 1, outs) != NULL)
        {
            snprintf(g_err, sizeof g_err, "ONNX: Run fallita (%s)", g_sess.out_name);
            goto done;
        }
        OrtTensorTypeAndShapeInfo* info = NULL;
        size_t count = 0;
        if (g_api->GetTensorTypeAndShape(outs[0], &info) != NULL
            || g_api->GetTensorShapeElementCount(info, &count) != NULL || count == 0)
        {
            snprintf(g_err, sizeof g_err, "ONNX: output non leggibile");
            if (info) g_api->ReleaseTensorTypeAndShapeInfo(info);
            g_api->ReleaseValue(outs[0]);
            goto done;
        }
        float* data = NULL;
        if (g_api->GetTensorMutableData(outs[0], (void**)&data) != NULL || !data)
        {
            snprintf(g_err, sizeof g_err, "ONNX: GetTensorMutableData");
            g_api->ReleaseTensorTypeAndShapeInfo(info);
            g_api->ReleaseValue(outs[0]);
            goto done;
        }
        float* copy = (float*)malloc(sizeof(float) * count);
        if (!copy)
        {
            g_api->ReleaseTensorTypeAndShapeInfo(info);
            g_api->ReleaseValue(outs[0]);
            goto done;
        }
        memcpy(copy, data, sizeof(float) * count);
        g_api->ReleaseTensorTypeAndShapeInfo(info);
        g_api->ReleaseValue(outs[0]);
        *out_data = copy;
        *out_n = count;
        rc = 0;
    }
done:
    for (size_t i = 0; i < n_in; i++) g_api->ReleaseValue(in_vals[i]);
    free(i64);
    g_api->ReleaseMemoryInfo(mi);
    return rc;
}

static void normalize(float* v, int n)
{
    double norm = 0.0;
    for (int i = 0; i < n; i++) norm += (double)v[i] * (double)v[i];
    if (norm == 0.0) return;
    double inv = 1.0 / sqrt(norm);
    for (int i = 0; i < n; i++) v[i] = (float)((double)v[i] * inv);
}

int gmb_onnx_embed(const char* model_path, const char* vocab_path, const char* text,
                   int dimensions, int max_seq_len, float* out)
{
    if (!model_path || !model_path[0] || !text || !out || dimensions <= 0) return -1;
    if (max_seq_len <= 0 || max_seq_len > GMB_ONNX_MAX_SEQ) max_seq_len = 128;
    char vocab[1024];
    vocab_beside_model(model_path, vocab_path, vocab, sizeof vocab);
    if (ort_load() != 0) return -1;
    if (tok_load(vocab) != 0) return -1;

    int32_t ids[GMB_ONNX_MAX_SEQ], mask[GMB_ONNX_MAX_SEQ], types[GMB_ONNX_MAX_SEQ];
    int seq = llmtoken_wp_encode(g_tok, text, max_seq_len, ids, mask, types);
    if (seq <= 0) { snprintf(g_err, sizeof g_err, "ONNX: tokenizzazione fallita"); return -1; }

    float* data = NULL;
    size_t count = 0;
    if (onnx_run(model_path, vocab, ids, mask, types, seq, &data, &count) != 0) return -1;
    int hidden = 0;
    if ((int)count == dimensions) { memcpy(out, data, sizeof(float) * (size_t)dimensions); hidden = dimensions; }
    else if (count % (size_t)seq == 0)
    {
        hidden = (int)(count / (size_t)seq);
        if (hidden != dimensions)
        {
            free(data);
            snprintf(g_err, sizeof g_err, "ONNX: hidden %d != dimensioni provider %d", hidden, dimensions);
            return -1;
        }
        memset(out, 0, sizeof(float) * (size_t)hidden);
        double cnt = 0.0;
        for (int t = 0; t < seq; t++)
        {
            if (mask[t] == 0) continue;
            cnt += 1.0;
            for (int h = 0; h < hidden; h++) out[h] += data[(size_t)t * (size_t)hidden + (size_t)h];
        }
        if (cnt > 0.0) for (int h = 0; h < hidden; h++) out[h] = (float)((double)out[h] / cnt);
    }
    else
    {
        free(data);
        snprintf(g_err, sizeof g_err, "ONNX: output %zu non compatibile (seq %d, dims %d)", count, seq, dimensions);
        return -1;
    }
    free(data);
    normalize(out, hidden);
    return 0;
}

int gmb_onnx_rerank(const char* model_path, const char* vocab_path, const char* query,
                    const char* document, int max_seq_len, float* out_score)
{
    if (!model_path || !model_path[0] || !query || !document || !out_score) return -1;
    if (max_seq_len <= 0 || max_seq_len > GMB_ONNX_MAX_SEQ) max_seq_len = 128;
    char vocab[1024];
    vocab_beside_model(model_path, vocab_path, vocab, sizeof vocab);
    if (ort_load() != 0) return -1;
    if (tok_load(vocab) != 0) return -1;

    int32_t ids[GMB_ONNX_MAX_SEQ], mask[GMB_ONNX_MAX_SEQ], types[GMB_ONNX_MAX_SEQ];
    int seq = llmtoken_wp_encode_pair(g_tok, query, document, max_seq_len, ids, mask, types);
    if (seq <= 0) { snprintf(g_err, sizeof g_err, "ONNX: tokenizzazione pair fallita"); return -1; }

    float* data = NULL;
    size_t count = 0;
    if (onnx_run(model_path, vocab, ids, mask, types, seq, &data, &count) != 0) return -1;
    if (count == 0) { free(data); return -1; }
    float logit = data[count >= 2 ? 1 : 0];
    free(data);
    *out_score = 1.0f / (1.0f + expf(-logit));
    return 0;
}
