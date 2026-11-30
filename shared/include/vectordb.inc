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
