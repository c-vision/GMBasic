/* gmb_asr_ffi.c — adattatore FFI per il namespace ASR.
 *
 * PERCHÉ. `ASR.RECOGNIZE(model, wav[, outPath])` era un builtin che su IL/PCode
 * passava da `LlmModelNative.AsrTranscribeOrNull` (P/Invoke a `gmb_asr_cmd`);
 * VM/C e C99Native chiamavano già il motore C. Qui diventa un modulo FFI
 * (`shared/include/asr.inc`) con UNA sola implementazione (C) per le 4 gambe
 * (§0bis). L'engine è stateless: carica il modello, trascrive e ritorna il testo.
 *
 * ABI. `gmb_asr_cmd` ritorna testo malloc'd (liberare con `gmb_asr_free`) o NULL
 * su errore. `err` (BYREF LONG) distingue il fallimento dalla trascrizione vuota:
 * il wrapper BASIC solleva ERR 5 catturabile, come il builtin managed.
 *
 * DOVE VIVE. `libgmb_bsp`; `gmb_asr_cmd` è il weak gateway che carica
 * `libgmb_ai_llm` (la stessa dylib usata da `LlmModelNative`).
 */
#include "gmb_runtime.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#define GMB_ASR_TLS __declspec(thread)
#else
#define GMB_ASR_TLS __thread
#endif

static GMB_ASR_TLS char* g_asr_buf;
static GMB_ASR_TLS size_t g_asr_cap;

static const char* asr_ret(char* s)
{
    size_t n = s ? strlen(s) : 0;
    if (n + 1 > g_asr_cap)
    {
        char* nb = (char*)realloc(g_asr_buf, n + 1);
        if (!nb) { if (s) gmb_asr_free(s); return ""; }
        g_asr_buf = nb;
        g_asr_cap = n + 1;
    }
    if (n) memcpy(g_asr_buf, s, n);
    g_asr_buf[n] = 0;
    if (s) gmb_asr_free(s);
    return g_asr_buf;
}

const char* ofx_asr_recognize(const char* model, const char* wav,
                              const char* out_path, int64_t* err)
{
    if (err) *err = 1;
    if (!model || !*model || !wav || !*wav) return "";
    char* p = gmb_asr_cmd(model, wav, out_path ? out_path : "");
    if (!p) return "";
    if (err) *err = 0;
    return asr_ret(p);
}
