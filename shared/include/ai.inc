' ai.inc — funzioni vettoriali/RAG del namespace AI, via FFI.
'
' PERCHÉ QUI. Il namespace AI resta mostly builtin (274 funzioni), ma il blocco
' vettoriale (EMBED/RAG/SEARCH) ha un motore C unico: `gmb_rag*.c`/`gmb_vectordb.c`
' del runtime condiviso. Queste 14 funzioni erano registrate come builtin e avevano
' DUE implementazioni (il C per VM/C+C99Native, `AiVectorRuntime` per IL/PCode):
' qui diventano UNA sola, chiamata via FFI da tutte e quattro le gambe (§0bis).
'
' La dylib è `gmb_bsp` (target SHARED della VM/C, come Agent.inc/brains.inc) e linka
' la `libgmb_runtime_core` della fase 1-2: il provider embedding configurato con
' `AI SET ACTIVE %EMBEDDING` (sincronizzato nel registry C da `NativeProviderRuntime`)
' è la STESSA istanza vista dagli shim, senza mirroring di stato.
'
' Uso: IMPORT AI — il namespace è esteso dal modulo (i comandi `AI VECTOR …`/`AI RAG …`
' restano builtin).
'
' ABI: gli interi sono LONG (`int64_t` nei registri interi), i DOUBLE sono solo
' minEvidence/dims — mescolarli causava la lettura di registri FP non inizializzati.

NAMESPACE AI

' ── embedding ────────────────────────────────────────────────────────────────
DECLARE FUNCTION SXF_AI_EMBED_N LIB "gmb_bsp" ALIAS "ofx_vecdb_embed_n" (text AS STRING, dims AS DOUBLE) AS LONG
DECLARE FUNCTION SXF_AI_EMBED_I LIB "gmb_bsp" ALIAS "ofx_vecdb_embed_i" (text AS STRING, dims AS DOUBLE, idx AS LONG) AS DOUBLE

PUBLIC FUNCTION EMBED(text AS STRING, OPTIONAL dimensions AS LONG = 0) AS ARRAY OF SINGLE
    DIM n AS LONG
    n = SXF_AI_EMBED_N(text, dimensions)
    IF n <= 0 THEN
        ' Nessun embedding (provider non configurato / errore): array VUOTO (UBOUND -1),
        ' non un vettore finto di 1 elemento. Semantica unica sulle 4 gambe.
        DIM vuoto() AS SINGLE
        RETURN vuoto
    END IF
    DIM o(n - 1) AS SINGLE
    DIM i AS LONG
    FOR i = 0 TO n - 1
        o(i) = SXF_AI_EMBED_I(text, dimensions, i)
    NEXT
    RETURN o
END FUNCTION

' ── collezioni / indicizzazione ──────────────────────────────────────────────
DECLARE FUNCTION SXF_AI_ENSURE_COLLECTION LIB "gmb_bsp" ALIAS "ofx_vecdb_ensure_collection" (db AS STRING, coll AS STRING, dims AS DOUBLE, format AS STRING) AS DOUBLE
PUBLIC FUNCTION ENSURECOLLECTION(db AS STRING, coll AS STRING, OPTIONAL dimensions AS LONG = 0) AS LONG
    RETURN SXF_AI_ENSURE_COLLECTION(db, coll, dimensions, "")
END FUNCTION

PUBLIC DECLARE FUNCTION INDEXTEXT LIB "gmb_bsp" ALIAS "ofx_vecdb_index_text" (db AS STRING, coll AS STRING, sourceId AS STRING, text AS STRING) AS LONG

PUBLIC DECLARE FUNCTION INDEXMETA LIB "gmb_bsp" ALIAS "ofx_vecdb_index_meta" (db AS STRING, coll AS STRING, sourceId AS STRING, text AS STRING, metadataJson AS STRING) AS LONG

PUBLIC DECLARE FUNCTION REMOVESOURCE LIB "gmb_bsp" ALIAS "ofx_vecdb_remove_source" (db AS STRING, coll AS STRING, sourceId AS STRING) AS DOUBLE

PUBLIC DECLARE FUNCTION PURGEDEPRECATED LIB "gmb_bsp" ALIAS "ofx_vecdb_purge_deprecated" (db AS STRING, coll AS STRING) AS DOUBLE

PUBLIC DECLARE FUNCTION COUNT LIB "gmb_bsp" ALIAS "ofx_vecdb_count" (db AS STRING, coll AS STRING) AS LONG

PUBLIC DECLARE FUNCTION LISTCOLLECTIONS LIB "gmb_bsp" ALIAS "ofx_vecdb_list_collections" (db AS STRING) AS STRING

DECLARE FUNCTION SXF_AI_LOAD_DOCUMENTS LIB "gmb_bsp" ALIAS "ofx_vecdb_load_documents" (db AS STRING, coll AS STRING, path AS STRING, pattern AS STRING) AS DOUBLE
PUBLIC FUNCTION LOADDOCUMENTS(db AS STRING, coll AS STRING, path AS STRING, OPTIONAL pattern AS STRING = "", OPTIONAL metadataJson AS STRING = "") AS LONG
    ' metadataJson: il motore C indicizza i documenti senza metadati (comportamento già
    ' di VM/C e C99Native sulla superficie builtin: il parametro era accettato e non usato).
    RETURN SXF_AI_LOAD_DOCUMENTS(db, coll, path, pattern)
END FUNCTION

' ── ricerca / RAG ────────────────────────────────────────────────────────────
DECLARE FUNCTION SXF_AI_SEARCH LIB "gmb_bsp" ALIAS "ofx_vecdb_search" (db AS STRING, coll AS STRING, query AS STRING, topK AS LONG, hybrid AS LONG, filter AS STRING, reranker AS LONG, minEvidence AS DOUBLE, explain AS LONG) AS STRING
PUBLIC FUNCTION SEARCH(db AS STRING, coll AS STRING, query AS STRING, topK AS LONG, OPTIONAL hybrid AS LONG = 1, OPTIONAL filter AS STRING = "", OPTIONAL reranker AS LONG = 1, OPTIONAL minEvidence AS DOUBLE = -1, OPTIONAL explain AS LONG = 0) AS STRING
    RETURN SXF_AI_SEARCH(db, coll, query, topK, hybrid, filter, reranker, minEvidence, explain)
END FUNCTION

DECLARE FUNCTION SXF_AI_RAGCONTEXT LIB "gmb_bsp" ALIAS "ofx_ai_ragcontext" (db AS STRING, coll AS STRING, query AS STRING, topK AS LONG, reranker AS LONG, minEvidence AS DOUBLE) AS STRING
PUBLIC FUNCTION RAGCONTEXT(db AS STRING, coll AS STRING, query AS STRING, OPTIONAL topK AS LONG = 5, OPTIONAL reranker AS LONG = 1, OPTIONAL minEvidence AS DOUBLE = -1) AS STRING
    RETURN SXF_AI_RAGCONTEXT(db, coll, query, topK, reranker, minEvidence)
END FUNCTION

DECLARE FUNCTION SXF_AI_ASK LIB "gmb_bsp" ALIAS "ofx_ai_ask" (db AS STRING, coll AS STRING, question AS STRING, topK AS LONG, reranker AS LONG, minEvidence AS DOUBLE) AS STRING
PUBLIC FUNCTION ASK(db AS STRING, coll AS STRING, question AS STRING, OPTIONAL topK AS LONG = 5, OPTIONAL reranker AS LONG = 1, OPTIONAL minEvidence AS DOUBLE = -1) AS STRING
    RETURN SXF_AI_ASK(db, coll, question, topK, reranker, minEvidence)
END FUNCTION

PUBLIC DECLARE FUNCTION RERANK LIB "gmb_bsp" ALIAS "ofx_ai_rerank" (query AS STRING, jsonResults AS STRING, topK AS LONG) AS STRING

PUBLIC DECLARE FUNCTION GENTEST LIB "gmb_bsp" ALIAS "ofx_vecdb_gentest" (collection AS STRING, n AS STRING, types AS STRING) AS STRING
