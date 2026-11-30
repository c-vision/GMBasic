/* gmb_rag_onnx.c — provider embedding ONNX per il motore RAG C (dlopen di libgmbonnx).
 *
 * Parità `OnnxEmbeddingProvider` C#: kind "onnx", config `model` (obbligatorio), `vocab`
 * (default accanto al modello), `dimensions` (default 384), `maxSequenceLength` (128).
 * La dylib `libgmbonnx` contiene ORT (C API, dlopen di libonnxruntime) e il tokenizer
 * WordPiece di LLMToken: qui c'è solo il collegamento provider → lib e la configurazione.
 *
 * Perché dlopen e non link: ONNX è un backend opzionale (come HDF5/GFX): chi non lo usa
 * non deve dipendere da onnxruntime. Senza la dylib il provider fallisce ESPLICITAMENTE.
 */
#include "gmb_runtime.h"
#include "gmb_rag_internal.h"

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int (*onnx_embed_fn)(const char*, const char*, const char*, int, int, float*);

static void* g_onnx_lib;
static int g_onnx_tried;
static char g_onnx_err[512];

static int onnx_lib(void)
{
    if (g_onnx_tried) return g_onnx_lib != NULL;
    g_onnx_tried = 1;
#if defined(_WIN32)
    const char* names[] = { "gmbonnx.dll", NULL };
#elif defined(__APPLE__)
    const char* names[] = { "libgmbonnx.dylib", NULL };
#else
    const char* names[] = { "libgmbonnx.so", NULL };
#endif
    for (int i = 0; names[i] && !g_onnx_lib; i++)
    {
        g_onnx_lib = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
        if (!g_onnx_lib) snprintf(g_onnx_err, sizeof g_onnx_err, "%s", dlerror());
    }
    return g_onnx_lib != NULL;
}

/* 1 se il provider attivo è ONNX (e quindi rag_embed deve tentare il backend). */
int rag_embed_onnx_configured(void)
{
    const char* prov = gmb_provider_active("embedding");
    if (!prov || !*prov) return 0;
    const char* kind = gmb_provider_kind(prov);
    return kind && strcmp(kind, "onnx") == 0;
}

/* Carica `model`/`vocab`/`dimensions`/`maxSequenceLength` dal config del provider attivo e
 * chiama la dylib. Ritorna 0 su successo, -1 provider non ONNX, -3 errore (dylib/modello). */
int rag_embed_onnx(const char* text, int dims, float* out)
{
    if (!rag_embed_onnx_configured()) return -1;
    if (!text || !out || dims <= 0) return -3;
    if (!onnx_lib())
    {
        snprintf(g_onnx_err, sizeof g_onnx_err, "libgmbonnx non caricata: %s", g_onnx_err);
        return -3;
    }
    onnx_embed_fn fn = (onnx_embed_fn)dlsym(g_onnx_lib, "gmb_onnx_embed");
    if (!fn) { snprintf(g_onnx_err, sizeof g_onnx_err, "gmb_onnx_embed assente in libgmbonnx"); return -3; }

    char cfg[8192];
    snprintf(cfg, sizeof cfg, "%s", gmb_provider_active_config("embedding"));
    char model[1024] = "", vocab[1024] = "", dstr[32] = "", sstr[32] = "";
    if (!rag_cfg_get(cfg, "model", model, sizeof model) || !model[0]) return -3;
    rag_cfg_get(cfg, "vocab", vocab, sizeof vocab);
    rag_cfg_get(cfg, "dimensions", dstr, sizeof dstr);
    rag_cfg_get(cfg, "maxSequenceLength", sstr, sizeof sstr);
    int maxseq = sstr[0] ? atoi(sstr) : 128;
    (void)dstr;
    if (fn(model, vocab, text, dims, maxseq, out) != 0)
    {
        snprintf(g_onnx_err, sizeof g_onnx_err, "ONNX embedding fallito: %s", model);
        return -3;
    }
    return 0;
}

const char* rag_embed_onnx_err(void) { return g_onnx_err; }
