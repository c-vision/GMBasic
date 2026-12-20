/* ============================================================================
 * gmb_envfile_abi.h — ABI piatta per CommonLib.EnvFile (dotenv .env):
 * parsing delle coppie chiave/valore e aggiornamento in-place del file.
 * ============================================================================ */
#ifndef GMB_ENVFILE_ABI_H
#define GMB_ENVFILE_ABI_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct gmb_envfile_pair {
    char* key;
    char* value;
} gmb_envfile_pair_t;

/* Legge e parsa `path` (dotenv: commenti #, chiave=valore, trim, quote singole/doppie).
 * Ritorna 0 su successo (pairs allocato, count elementi), -1 se il file non e' leggibile. */
int  gmb_envfile_parse_file(const char* path, gmb_envfile_pair_t** out_pairs, int* out_count);
void gmb_envfile_free_pairs(gmb_envfile_pair_t* pairs, int count);

/* Validazione chiave env: 0 ok, 1 null, 2 vuota/solo whitespace. */
int  gmb_envfile_key_status(const char* key);

/* Aggiorna/inserisce `key=value` in `path` (UTF-8, fine riga \n). Ritorna 0 su successo, -1 su errore. */
int  gmb_envfile_set_value(const char* path, const char* key, const char* value);

#ifdef __cplusplus
}
#endif

#endif /* GMB_ENVFILE_ABI_H */
