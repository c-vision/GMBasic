' grep.inc — namespace GREP (ricerca nei file) via FFI.
'
' Il motore è il runtime C condiviso (gmb_runtime_c/src/gmb_grep.c: count_path /
' matches_arr / files_arr), esposto da `libgmb_bsp` tramite gli adattatori `ofx_grep_*`
' (native/gmb_vm_c/gmb_cua_ffi.c). Dal 2026-11-29 è FFI su tutte le gambe (prima solo la
' gamba C era implementata: IL/PCode restituivano 0).
'
' Uso: IMPORT GREP
'
' MATCHES(pattern, path) -> ARRAY di stringhe "file:riga:col:testo"
' FILES(pattern, path)   -> ARRAY di nomi file distinti
' COUNT(pattern, path)   -> LONG (numero di hit)
'
' NOTA (limite dell'ABI: un ARRAY BASIC non ha lunghezza 0, come SIGNAL.FINDPEAKS):
' con NESSUN hit MATCHES/FILES ritornano un array di 1 elemento vuoto (""); COUNT resta
' 0 ed è il modo esatto per distinguere "nessun hit".

NAMESPACE GREP

' ── primitive (una ricerca per query, cache per-thread lato C) ───────────────
DECLARE FUNCTION SXF_MATCHES_N LIB "gmb_bsp" ALIAS "ofx_grep_matches_n" (pattern AS STRING, path AS STRING) AS LONG
DECLARE FUNCTION SXF_MATCHES_I LIB "gmb_bsp" ALIAS "ofx_grep_matches_i" (pattern AS STRING, path AS STRING, idx AS LONG) AS STRING
DECLARE FUNCTION SXF_FILES_N LIB "gmb_bsp" ALIAS "ofx_grep_files_n" (pattern AS STRING, path AS STRING) AS LONG
DECLARE FUNCTION SXF_FILES_I LIB "gmb_bsp" ALIAS "ofx_grep_files_i" (pattern AS STRING, path AS STRING, idx AS LONG) AS STRING

PUBLIC DECLARE FUNCTION COUNT LIB "gmb_bsp" ALIAS "ofx_grep_count" (pattern AS STRING, path AS STRING) AS LONG

' ── API pubblica (array di stringhe) ─────────────────────────────────────────
PUBLIC FUNCTION MATCHES(pattern AS STRING, path AS STRING) AS ARRAY OF STRING
    DIM n AS LONG = SXF_MATCHES_N(pattern, path)
    DIM m AS LONG = n
    IF m <= 0 THEN m = 1
    DIM o(m - 1) AS STRING
    IF n <= 0 THEN
        o(0) = ""
        RETURN o
    END IF
    DIM i AS LONG
    FOR i = 0 TO n - 1
        o(i) = SXF_MATCHES_I(pattern, path, i)
    NEXT
    RETURN o
END FUNCTION

PUBLIC FUNCTION FILES(pattern AS STRING, path AS STRING) AS ARRAY OF STRING
    DIM n AS LONG = SXF_FILES_N(pattern, path)
    DIM m AS LONG = n
    IF m <= 0 THEN m = 1
    DIM o(m - 1) AS STRING
    IF n <= 0 THEN
        o(0) = ""
        RETURN o
    END IF
    DIM i AS LONG
    FOR i = 0 TO n - 1
        o(i) = SXF_FILES_I(pattern, path, i)
    NEXT
    RETURN o
END FUNCTION
