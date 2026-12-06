' archive.inc — namespace ARCHIVE: funzioni ZIP/UNZIP via FFI.
'
' Il motore è il runtime C condiviso (gmb_runtime_c/src/gmb_compress.c: archivio
' STORE-format), esposto da `libgmb_bsp` tramite gli adattatori `ofx_archive_*`
' (native/gmb_vm_c/gmb_archive_ffi.c — file proprio come per BRAINS, così entra anche
' nel profilo wasm). Dal 2026-11-29 le FUNZIONI sono FFI; i COMANDI
' legacy `ZIP src TO dest` / `UNZIP arc TO dir` restano builtin (dispatcher nel parser).
'
' Uso: IMPORT ARCHIVE
'
' ZIP(sources, dest) -> BIT (-1 = ok, 0 = errore)
'   `sources` = uno o più path separati da ';' (anche una cartella).
' UNZIP(archive, dir) -> BIT (-1 = ok, 0 = errore)

NAMESPACE ARCHIVE

PUBLIC DECLARE FUNCTION ZIP LIB "gmb_bsp" ALIAS "ofx_archive_zip" (sources AS STRING, dest AS STRING) AS DOUBLE
PUBLIC DECLARE FUNCTION UNZIP LIB "gmb_bsp" ALIAS "ofx_archive_unzip" (archive AS STRING, dir AS STRING) AS DOUBLE
