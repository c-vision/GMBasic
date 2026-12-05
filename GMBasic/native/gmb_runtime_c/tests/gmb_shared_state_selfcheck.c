/* gmb_shared_state_selfcheck.c — una sola istanza del runtime per processo.
 * L'eseguibile attiva un provider nel runtime condiviso; una dylib separata, linkata
 * alla STESSA `libgmb_runtime_core`, deve vedere lo stato. È la base della rifondazione
 * "C unico motore": eseguibile e dylib FFI condividono provider/RAG, senza mirroring.
 */
#include "gmb_runtime.h"

#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    if (gmb_provider_register_kind("embedding", "fixture-embedding", "fixture", "{}") != 1)
    { printf("gmb_shared_state_selfcheck: FAIL register\n"); return 1; }
    if (gmb_provider_set_active_explicit("embedding", "fixture-embedding") != 1)
    { printf("gmb_shared_state_selfcheck: FAIL set-active\n"); return 1; }

    void* h = dlopen(GMB_STATE_PROBE_PATH, RTLD_NOW | RTLD_LOCAL);
    if (!h) { printf("gmb_shared_state_selfcheck: FAIL dlopen: %s\n", dlerror()); return 1; }
    int (*fn)(void) = (int (*)(void))dlsym(h, "gmb_state_probe_embedding_active");
    if (!fn) { printf("gmb_shared_state_selfcheck: FAIL dlsym\n"); return 1; }
    int seen = fn();
    dlclose(h);
    if (seen != 1)
    {
        printf("gmb_shared_state_selfcheck: FAIL stato NON condiviso (probe=%d)\n", seen);
        return 1;
    }
    printf("gmb_shared_state_selfcheck: ALL PASS (stato unico: %s)\n", gmb_provider_active("embedding"));
    return 0;
}
