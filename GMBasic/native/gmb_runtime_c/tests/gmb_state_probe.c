/* gmb_state_probe.c — dylib di prova: legge lo stato del runtime CONDIVISO.
 * Se è la stessa istanza del selfcheck, vede il provider attivato lì (una sola copia).
 */
#include "gmb_runtime.h"

int gmb_state_probe_embedding_active(void)
{
    const char* p = gmb_provider_active("embedding");
    return (p && p[0]) ? 1 : 0;
}
