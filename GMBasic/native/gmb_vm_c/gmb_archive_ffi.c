/* FILE: native/gmb_vm_c/gmb_archive_ffi.c
 * Adattatori ABI del namespace FFI ARCHIVE (funzioni ZIP/UNZIP).
 *
 * PERCHÉ UN FILE A SÉ. `shared/include/archive.inc` dichiara `ofx_archive_*` con
 * `LIB "gmb_bsp"`: stanno nel target SHARED `gmb_bsp` come gli altri adattatori. Ma il
 * profilo wasm32-wasi non compila `gmb_cua_ffi.c` (trascina CUA/grep, fuori perimetro):
 * questi due adattatori dipendono SOLO dal runtime condiviso (`gmb_compress.c`), quindi
 * si isolano qui — come è già stato fatto per BRAINS in `gmb_brains_ffi.c` — ed entrano
 * sia in `gmb_bsp` sia nell'archivio wasm: stessa implementazione, nessuna seconda copia.
 * Nessuna logica duplicata (§0bis): la semantica dell'archivio STORE-format resta in
 * `gmb_compress.c`; qui c'è solo la conversione della convenzione di ritorno.
 *
 * NOTA: i COMANDI legacy `ZIP`/`UNZIP` sono builtin del runtime e non passano da qui.
 */
#include "gmb_compress.h"

/* ---- ARCHIVE (ZIP/UNZIP): motore C gmb_compress.c, gia' in libgmb_bsp ----
 * `gmb_zip_files_semicolon` accetta la lista di sorgenti separata da ';' (stessa forma
 * della superficie storica). Convenzione C: 0 = OK, -1 = errore; la superficie BASIC
 * ritorna BIT (-1 = TRUE), come il builtin e come la versione managed. */
double ofx_archive_zip(const char* sources, const char* dest)
{
    return gmb_zip_files_semicolon(sources ? sources : "", dest ? dest : "") == 0 ? -1.0 : 0.0;
}
double ofx_archive_unzip(const char* archive, const char* dir)
{
    return gmb_unzip_files(archive ? archive : "", dir ? dir : "") == 0 ? -1.0 : 0.0;
}
