' vectordb.inc — funzioni PURE di RAG-eval del namespace VECTORDB, via FFI.
'
' IBRIDO (2026-11-30): le 11 funzioni di storage/ricerca di VECTORDB
' (EMBED, ENSURECOLLECTION, INDEXTEXT, INDEXMETA, REMOVESOURCE, PURGEDEPRECATED,
' COUNT, SEARCH, LISTCOLLECTIONS, LOADDOCUMENTS, GENTEST) restano builtin: dipendono
' dallo stato GLOBALE del provider embedding configurato con `AI SET ACTIVE %EMBEDDING`,
' che vive nella copia di runtime del processo e non attraversa il confine della dylib
' FFI (due copie di gmb_ai_*: una nell'eseguibile, una in libgmb_bsp).
'
' Le 17 funzioni PURE qui sotto non hanno stato: il motore è il runtime C condiviso
' (`gmb_rageval*.c`) esposto da `libgmb_bsp` tramite gli adattatori `ofx_rageval_*`
' (native/gmb_vm_c/gmb_vecdb_ffi.c). Prima IL/PCode avevano implementazioni C# separate.
'
' Uso: IMPORT VECTORDB

NAMESPACE VECTORDB

' ── storage / ricerca ────────────────────────────────────────────────────────
DECLARE FUNCTION SXF_EMBED_N LIB "gmb_bsp" ALIAS "ofx_vecdb_embed_n" (text AS STRING, dims AS DOUBLE) AS LONG
DECLARE FUNCTION SXF_EMBED_I LIB "gmb_bsp" ALIAS "ofx_vecdb_embed_i" (text AS STRING, dims AS DOUBLE, idx AS LONG) AS DOUBLE

PUBLIC FUNCTION EMBED(text AS STRING, OPTIONAL dimensions AS LONG = 0) AS ARRAY OF SINGLE
    DIM n AS LONG
    n = SXF_EMBED_N(text, dimensions)
    IF n <= 0 THEN
        ' Nessun embedding (provider non configurato / errore): array VUOTO (UBOUND -1),
        ' non un vettore finto di 1 elemento. Semantica unica sulle 4 gambe.
        DIM vuoto() AS SINGLE
        RETURN vuoto
    END IF
    DIM o(n - 1) AS SINGLE
    DIM i AS LONG
    FOR i = 0 TO n - 1
        o(i) = SXF_EMBED_I(text, dimensions, i)
    NEXT
    RETURN o
END FUNCTION

DECLARE FUNCTION SXF_ENSURE_COLLECTION LIB "gmb_bsp" ALIAS "ofx_vecdb_ensure_collection" (db AS STRING, coll AS STRING, dims AS DOUBLE, format AS STRING) AS DOUBLE
PUBLIC FUNCTION ENSURECOLLECTION(db AS STRING, coll AS STRING, OPTIONAL dims AS LONG = 0, OPTIONAL format AS STRING = "") AS DOUBLE
    RETURN SXF_ENSURE_COLLECTION(db, coll, dims, format)
END FUNCTION

PUBLIC DECLARE FUNCTION INDEXTEXT LIB "gmb_bsp" ALIAS "ofx_vecdb_index_text" (db AS STRING, coll AS STRING, docId AS STRING, text AS STRING) AS LONG

DECLARE FUNCTION SXF_INDEX_META LIB "gmb_bsp" ALIAS "ofx_vecdb_index_meta" (db AS STRING, coll AS STRING, docId AS STRING, text AS STRING, meta AS STRING) AS LONG
PUBLIC FUNCTION INDEXMETA(db AS STRING, coll AS STRING, docId AS STRING, text AS STRING, OPTIONAL meta AS STRING = "") AS LONG
    RETURN SXF_INDEX_META(db, coll, docId, text, meta)
END FUNCTION

PUBLIC DECLARE FUNCTION REMOVESOURCE LIB "gmb_bsp" ALIAS "ofx_vecdb_remove_source" (db AS STRING, coll AS STRING, sourceId AS STRING) AS DOUBLE
PUBLIC DECLARE FUNCTION PURGEDEPRECATED LIB "gmb_bsp" ALIAS "ofx_vecdb_purge_deprecated" (db AS STRING, coll AS STRING) AS DOUBLE
PUBLIC DECLARE FUNCTION COUNT LIB "gmb_bsp" ALIAS "ofx_vecdb_count" (db AS STRING, coll AS STRING) AS LONG

DECLARE FUNCTION SXF_SEARCH LIB "gmb_bsp" ALIAS "ofx_vecdb_search" (db AS STRING, coll AS STRING, query AS STRING, topK AS LONG, hybrid AS LONG, filter AS STRING, reranker AS LONG, minEvidence AS DOUBLE, explain AS LONG) AS STRING
PUBLIC FUNCTION SEARCH(db AS STRING, coll AS STRING, query AS STRING, topK AS LONG, OPTIONAL hybrid AS LONG = 1, OPTIONAL filter AS STRING = "", OPTIONAL reranker AS LONG = 1, OPTIONAL minEvidence AS DOUBLE = -1, OPTIONAL explain AS LONG = 0) AS STRING
    RETURN SXF_SEARCH(db, coll, query, topK, hybrid, filter, reranker, minEvidence, explain)
END FUNCTION

PUBLIC DECLARE FUNCTION LISTCOLLECTIONS LIB "gmb_bsp" ALIAS "ofx_vecdb_list_collections" (db AS STRING) AS STRING

DECLARE FUNCTION SXF_LOAD_DOCUMENTS LIB "gmb_bsp" ALIAS "ofx_vecdb_load_documents" (db AS STRING, coll AS STRING, path AS STRING, pattern AS STRING) AS DOUBLE
PUBLIC FUNCTION LOADDOCUMENTS(db AS STRING, coll AS STRING, path AS STRING, OPTIONAL pattern AS STRING = "", OPTIONAL loader AS STRING = "") AS INTEGER
    RETURN SXF_LOAD_DOCUMENTS(db, coll, path, pattern)
END FUNCTION

PUBLIC DECLARE FUNCTION GENTEST LIB "gmb_bsp" ALIAS "ofx_vecdb_gentest" (collection AS STRING, n AS STRING, types AS STRING) AS STRING

' ── RAG eval ─────────────────────────────────────────────────────────────────

' ── metriche retrieval (R1) ───────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION PRECISIONAT LIB "gmb_bsp" ALIAS "ofx_rageval_precision_at" (retrieved AS STRING, ideal AS STRING, k AS DOUBLE) AS DOUBLE
PUBLIC DECLARE FUNCTION RECALLAT LIB "gmb_bsp" ALIAS "ofx_rageval_recall_at" (retrieved AS STRING, ideal AS STRING, k AS DOUBLE) AS DOUBLE
PUBLIC DECLARE FUNCTION MRR LIB "gmb_bsp" ALIAS "ofx_rageval_mrr" (retrieved AS STRING, ideal AS STRING) AS DOUBLE
PUBLIC DECLARE FUNCTION NDCGAT LIB "gmb_bsp" ALIAS "ofx_rageval_ndcg_at" (retrieved AS STRING, ideal AS STRING, k AS DOUBLE) AS DOUBLE

' ── giudizi generazione tier-1 (R2) ───────────────────────────────────────────
PUBLIC DECLARE FUNCTION FAITHFULNESS LIB "gmb_bsp" ALIAS "ofx_rageval_faithfulness" (context AS STRING, answer AS STRING) AS DOUBLE
PUBLIC DECLARE FUNCTION RELEVANCE LIB "gmb_bsp" ALIAS "ofx_rageval_relevance" (question AS STRING, answer AS STRING) AS DOUBLE
PUBLIC DECLARE FUNCTION HALLUCINATION LIB "gmb_bsp" ALIAS "ofx_rageval_hallucination" (context AS STRING, answer AS STRING) AS DOUBLE
PUBLIC DECLARE FUNCTION COMPLETENESS LIB "gmb_bsp" ALIAS "ofx_rageval_completeness" (question AS STRING, answer AS STRING) AS DOUBLE

' ── diagnosi, calibrazione, gate, drift, A/B, compare ────────────────────────
PUBLIC DECLARE FUNCTION DIAGNOSE LIB "gmb_bsp" ALIAS "ofx_rageval_diagnose" (result AS STRING) AS STRING
PUBLIC DECLARE FUNCTION DIAGNOSEREPORT LIB "gmb_bsp" ALIAS "ofx_rageval_diagnose_report" () AS STRING
PUBLIC DECLARE FUNCTION CALIBRATE LIB "gmb_bsp" ALIAS "ofx_rageval_calibrate" (cases AS STRING) AS STRING
PUBLIC DECLARE FUNCTION EVALGATE LIB "gmb_bsp" ALIAS "ofx_rageval_eval_gate" (baseline AS STRING, current AS STRING) AS STRING
PUBLIC DECLARE FUNCTION EVALDIFF LIB "gmb_bsp" ALIAS "ofx_rageval_eval_diff" (baseline AS STRING, current AS STRING) AS STRING
PUBLIC DECLARE FUNCTION BASELINE LIB "gmb_bsp" ALIAS "ofx_rageval_baseline" (sample AS STRING) AS STRING
PUBLIC DECLARE FUNCTION DRIFT LIB "gmb_bsp" ALIAS "ofx_rageval_drift" (baseline AS STRING, window AS STRING) AS DOUBLE
PUBLIC DECLARE FUNCTION ABTEST LIB "gmb_bsp" ALIAS "ofx_rageval_ab_test" (variantA AS STRING, variantB AS STRING) AS STRING
PUBLIC DECLARE FUNCTION COMPARE LIB "gmb_bsp" ALIAS "ofx_rageval_compare" (configs AS STRING) AS STRING
