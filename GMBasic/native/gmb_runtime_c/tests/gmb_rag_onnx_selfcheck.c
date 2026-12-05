/* gmb_rag_onnx_selfcheck.c — provider ONNX: errore esplicito senza modello e, se un
 * modello fixture è disponibile, embedding reale (dims/norm). Senza modello: SKIP.
 * Il modello NON è versionato (grande): per provarlo, metti model.onnx+vocab.txt in
 * /tmp/minilm oppure in shared/samples/Fixtures/onnx/.
 */
#include "gmb_runtime.h"
#include "gmb_rag_internal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int file_exists(const char* p)
{
    FILE* f = fopen(p, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int check_real(const char* model, const char* vocab)
{
    char cfg[1200];
    snprintf(cfg, sizeof cfg,
             "{\"model\":\"%s\",\"vocab\":\"%s\",\"dimensions\":\"384\",\"maxSequenceLength\":\"128\"}",
             model, vocab);
    if (gmb_provider_register_kind("embedding", "onnx-ok", "onnx", cfg) != 1) return -1;
    if (gmb_provider_set_active_explicit("embedding", "onnx-ok") != 1) return -1;
    float e[384];
    int rc = rag_embed("The cat sat on the mat", 384, e);
    if (rc != 0) { printf("FAIL embed rc=%d err=%s\n", rc, rag_embed_err(rc)); return -1; }
    double n = 0.0;
    for (int i = 0; i < 384; i++) n += (double)e[i] * (double)e[i];
    if (fabs(sqrt(n) - 1.0) > 1e-4) { printf("FAIL norm=%.6f\n", sqrt(n)); return -1; }
    printf("gmb_rag_onnx_selfcheck: embedding OK (dims=384, norm=1)\n");
    return 0;
}

int main(void)
{
    int fails = 0;
    /* 1) provider ONNX con modello inesistente: errore esplicito, mai un vettore finto. */
    if (gmb_provider_register_kind("embedding", "onnx-bad", "onnx",
                                   "{\"model\":\"/nonexistent/gmb-onnx.onnx\"}") == 1
        && gmb_provider_set_active_explicit("embedding", "onnx-bad") == 1)
    {
        float v[8] = {0};
        int rc = rag_embed("hello", 8, v);
        if (rc != -3) { printf("FAIL missing-model rc=%d (atteso -3)\n", rc); fails++; }
    }
    else { printf("FAIL provider registration\n"); fails++; }

    /* 2) modello fixture, se presente (non versionato). */
    const char* pairs[2][2] = {
        { "/tmp/minilm/model.onnx", "/tmp/minilm/vocab.txt" },
        { "shared/samples/Fixtures/onnx/model.onnx", "shared/samples/Fixtures/onnx/vocab.txt" }
    };
    int ran = 0;
    for (int i = 0; i < 2 && !ran; i++)
        if (file_exists(pairs[i][0]) && file_exists(pairs[i][1]))
        {
            if (check_real(pairs[i][0], pairs[i][1]) != 0) fails++;
            ran = 1;
        }
    if (!ran) printf("gmb_rag_onnx_selfcheck: SKIP (modello ONNX non presente)\n");
    if (fails == 0) { printf("gmb_rag_onnx_selfcheck: PASS\n"); return 0; }
    printf("gmb_rag_onnx_selfcheck: FAIL (%d)\n", fails);
    return 1;
}
