/* ============================================================================
 * gmb_libs_abi.h — helper C per CommonLib.LibsResolver:
 * estrazione di una singola entry ZIP (STORE/DEFLATE) e alias dinamyc del linker.
 * ============================================================================ */
#ifndef GMB_LIBS_ABI_H
#define GMB_LIBS_ABI_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Estrae in `dest` l'entry `name` (match per nome o suffisso "/<name>"), preferendo
 * quella che contiene `extract_root/`. Ritorna 1 se trovata e scritta, 0 altrimenti. */
int gmb_libs_extract_entry(const char* archive, const char* name,
                           const char* extract_root, const char* dest);

/* Per un file soname versionato (es. libzstd.1.5.7.dylib) crea l'alias relativo
 * nel linker (libzstd.dylib) accanto al file, se manca. Ritorna 1 se ok (anche se
 * non serve alias), 0 su errore. */
int gmb_libs_ensure_alias(const char* path);

#ifdef __cplusplus
}
#endif

#endif /* GMB_LIBS_ABI_H */
