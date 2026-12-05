' http.inc — namespace HTTP: client HTTP e upload security via FFI (motore C).
'
' PERCHÉ. GET/POST/PUT/DELETE erano builtin: IL/PCode usavano
' `CommonLib.Http` (HttpClient managed), VM/C e C99Native il motore C
' (`gmb_net_http_request`). Qui sono un modulo FFI con UNA sola implementazione
' (C) per le 4 gambe (§0bis): adattatori `ofx_http_*` in
' `native/gmb_vm_c/gmb_http_ffi.c` dentro `libgmb_bsp`.
'
' Restano builtin:
'   - `FETCH` (ritorna `FetchResult`, un tipo oggetto; il comando `HTTP FETCH …
'     INTO` resta invariato);
'   - `SESSIONCREATE` (scrive nello store di sessione del SERVER managed:
'     IL/PCode usano `SessionStores.Default`, condiviso con le route);
'   - `DETECTCONTENTTYPE` (parametro ANY: stringa o array di byte).
' I comandi `HTTP CONFIG/SERVER/ROUTE/STATIC/USE` restano builtin.
'
' Uso: IMPORT HTTP

NAMESPACE HTTP

DECLARE FUNCTION SXF_HTTP_GET LIB "gmb_bsp" ALIAS "ofx_http_get" (url AS STRING) AS STRING
PUBLIC FUNCTION GET(url AS STRING) AS STRING
    RETURN SXF_HTTP_GET(url)
END FUNCTION

DECLARE FUNCTION SXF_HTTP_BODY LIB "gmb_bsp" ALIAS "ofx_http_body" (method AS STRING, url AS STRING, body AS STRING, contentType AS STRING) AS STRING

PUBLIC FUNCTION POST(url AS STRING, OPTIONAL body AS STRING = "", OPTIONAL contentType AS STRING = "") AS STRING
    RETURN SXF_HTTP_BODY("POST", url, body, contentType)
END FUNCTION

PUBLIC FUNCTION PUT(url AS STRING, OPTIONAL body AS STRING = "", OPTIONAL contentType AS STRING = "") AS STRING
    RETURN SXF_HTTP_BODY("PUT", url, body, contentType)
END FUNCTION

PUBLIC FUNCTION DELETE(url AS STRING) AS STRING
    RETURN SXF_HTTP_BODY("DELETE", url, "", "")
END FUNCTION

PUBLIC DECLARE FUNCTION SAFEFILENAME LIB "gmb_bsp" ALIAS "ofx_http_safe_filename" (name AS STRING) AS STRING
