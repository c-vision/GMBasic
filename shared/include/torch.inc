' torch.inc — namespace TORCH (77 funzioni): binding ML nativo via FFI.
'
' PERCHÉ. TORCH è il binding a un runtime esterno opzionale (libtorch via `gmb_torch`):
' non è un namespace di default, `TORCH.*` richiede `IMPORT TORCH` (torch_import_gate).
' Le 77 funzioni erano builtin con la logica già in C (`gmb_ml.h`): IL/PCode passavano da
' `MlNativeEngine` (P/Invoke), VM/C e C99Native chiamavano `gmb_ml_*` direttamente.
' Qui diventano un MODULO FFI con UNA sola implementazione per le 4 gambe (§0bis).
'
' DOVE VIVE. `libgmb_bsp` (la dylib FFI della VM/C, che linka `gmb_torch`): adattatori
' `ofx_torch_*` in `native/gmb_vm_c/gmb_torch_ffi.c`.
'
' ABI. Handle = LONG (>0; negativo = errore). BOOL BASIC: ALLCLOSE = -1/0, LOADED = 1/0.
' Gli array usano la coppia `<F>_N`/`<F>_I` con cache per-thread; array vuoto = UBOUND -1.
' Se la lib ML non è disponibile le chiamate non abortiscono: tornano i codici d'errore
' documentati dell'API (handle < 0, 0, "") — mai `exit` dentro P/Invoke.
'
' Uso: IMPORT TORCH

NAMESPACE TORCH

' ── device / loader ─────────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION DEVICE LIB "gmb_bsp" ALIAS "ofx_torch_device" () AS STRING
PUBLIC DECLARE FUNCTION LIBPATH LIB "gmb_bsp" ALIAS "ofx_torch_libpath" () AS STRING
PUBLIC DECLARE FUNCTION LOADED LIB "gmb_bsp" ALIAS "ofx_torch_loaded" () AS LONG
PUBLIC DECLARE FUNCTION AVAILABLE LIB "gmb_bsp" ALIAS "ofx_torch_available" () AS STRING

' ── tensor: costruttori ─────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION CREATE LIB "gmb_bsp" ALIAS "ofx_torch_create" (rows AS LONG, cols AS LONG) AS LONG
PUBLIC DECLARE FUNCTION FROM LIB "gmb_bsp" ALIAS "ofx_torch_from" (data() AS DOUBLE) AS LONG
PUBLIC DECLARE FUNCTION ZEROS LIB "gmb_bsp" ALIAS "ofx_torch_zeros" (rows AS LONG, cols AS LONG) AS LONG
PUBLIC DECLARE FUNCTION ONES LIB "gmb_bsp" ALIAS "ofx_torch_ones" (rows AS LONG, cols AS LONG) AS LONG
PUBLIC DECLARE FUNCTION EYE LIB "gmb_bsp" ALIAS "ofx_torch_eye" (n AS LONG) AS LONG
PUBLIC DECLARE FUNCTION RANDN LIB "gmb_bsp" ALIAS "ofx_torch_randn" (rows AS LONG, cols AS LONG) AS LONG
PUBLIC DECLARE FUNCTION FREE LIB "gmb_bsp" ALIAS "ofx_torch_free" (h AS LONG) AS LONG

' ── tensor: aritmetica ──────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION ADD LIB "gmb_bsp" ALIAS "ofx_torch_add" (a AS LONG, b AS LONG) AS LONG
PUBLIC DECLARE FUNCTION SUB LIB "gmb_bsp" ALIAS "ofx_torch_sub" (a AS LONG, b AS LONG) AS LONG
PUBLIC DECLARE FUNCTION MUL LIB "gmb_bsp" ALIAS "ofx_torch_mul" (a AS LONG, b AS LONG) AS LONG
PUBLIC DECLARE FUNCTION DIV LIB "gmb_bsp" ALIAS "ofx_torch_div" (a AS LONG, b AS LONG) AS LONG
PUBLIC DECLARE FUNCTION MATMUL LIB "gmb_bsp" ALIAS "ofx_torch_matmul" (a AS LONG, b AS LONG) AS LONG

' ── tensor: accesso ─────────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION GET LIB "gmb_bsp" ALIAS "ofx_torch_get" (h AS LONG, i AS LONG, j AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION SET LIB "gmb_bsp" ALIAS "ofx_torch_set" (h AS LONG, i AS LONG, j AS LONG, v AS DOUBLE) AS DOUBLE

' ── tensor: riduzioni / confronto ───────────────────────────────────────────
PUBLIC DECLARE FUNCTION ALLCLOSE LIB "gmb_bsp" ALIAS "ofx_torch_allclose" (a AS LONG, b AS LONG, tol AS DOUBLE) AS LONG
PUBLIC DECLARE FUNCTION SUM LIB "gmb_bsp" ALIAS "ofx_torch_sum" (h AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION MEAN LIB "gmb_bsp" ALIAS "ofx_torch_mean" (h AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION MAX LIB "gmb_bsp" ALIAS "ofx_torch_max" (h AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION MIN LIB "gmb_bsp" ALIAS "ofx_torch_min" (h AS LONG) AS DOUBLE

' ── attivazioni / operazioni puntuali ───────────────────────────────────────
PUBLIC DECLARE FUNCTION RELU LIB "gmb_bsp" ALIAS "ofx_torch_relu" (a AS LONG) AS LONG
PUBLIC DECLARE FUNCTION SIGMOID LIB "gmb_bsp" ALIAS "ofx_torch_sigmoid" (a AS LONG) AS LONG
PUBLIC DECLARE FUNCTION TANH LIB "gmb_bsp" ALIAS "ofx_torch_tanh" (a AS LONG) AS LONG
PUBLIC DECLARE FUNCTION SOFTMAX LIB "gmb_bsp" ALIAS "ofx_torch_softmax" (a AS LONG) AS LONG
PUBLIC DECLARE FUNCTION EXP LIB "gmb_bsp" ALIAS "ofx_torch_exp" (a AS LONG) AS LONG
PUBLIC DECLARE FUNCTION LOG LIB "gmb_bsp" ALIAS "ofx_torch_log" (a AS LONG) AS LONG
PUBLIC DECLARE FUNCTION SQRT LIB "gmb_bsp" ALIAS "ofx_torch_sqrt" (a AS LONG) AS LONG
PUBLIC DECLARE FUNCTION ABS LIB "gmb_bsp" ALIAS "ofx_torch_abs" (a AS LONG) AS LONG
PUBLIC DECLARE FUNCTION GELU LIB "gmb_bsp" ALIAS "ofx_torch_gelu" (a AS LONG) AS LONG
PUBLIC DECLARE FUNCTION POW LIB "gmb_bsp" ALIAS "ofx_torch_pow" (a AS LONG, p AS DOUBLE) AS LONG
PUBLIC DECLARE FUNCTION TRANSPOSE LIB "gmb_bsp" ALIAS "ofx_torch_transpose" (a AS LONG) AS LONG
PUBLIC DECLARE FUNCTION RESHAPE LIB "gmb_bsp" ALIAS "ofx_torch_reshape" (a AS LONG, rows AS LONG, cols AS LONG) AS LONG
PUBLIC DECLARE FUNCTION PERMUTE LIB "gmb_bsp" ALIAS "ofx_torch_permute" (a AS LONG, d0 AS LONG, d1 AS LONG) AS LONG
PUBLIC DECLARE FUNCTION SLICE LIB "gmb_bsp" ALIAS "ofx_torch_slice" (a AS LONG, dim AS LONG, start AS LONG, end AS LONG) AS LONG
PUBLIC DECLARE FUNCTION CONCAT LIB "gmb_bsp" ALIAS "ofx_torch_concat" (a AS LONG, b AS LONG) AS LONG
PUBLIC DECLARE FUNCTION STACK LIB "gmb_bsp" ALIAS "ofx_torch_stack" (a AS LONG, b AS LONG) AS LONG
PUBLIC DECLARE FUNCTION SPLIT LIB "gmb_bsp" ALIAS "ofx_torch_split" (a AS LONG, index AS LONG, n AS LONG) AS LONG
PUBLIC DECLARE FUNCTION ARGMAX LIB "gmb_bsp" ALIAS "ofx_torch_argmax" (h AS LONG) AS LONG

' ── info del tensore ────────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION DTYPE LIB "gmb_bsp" ALIAS "ofx_torch_dtype" (h AS LONG) AS STRING
PUBLIC DECLARE FUNCTION DEVICEOF LIB "gmb_bsp" ALIAS "ofx_torch_deviceof" (h AS LONG) AS STRING
PUBLIC DECLARE FUNCTION SIMILARITY LIB "gmb_bsp" ALIAS "ofx_torch_similarity" (a AS LONG, b AS LONG, metric AS STRING) AS DOUBLE

' ── metriche testuali ───────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION BLEU LIB "gmb_bsp" ALIAS "ofx_torch_bleu" (ref AS STRING, hyp AS STRING) AS DOUBLE
PUBLIC DECLARE FUNCTION ROUGE LIB "gmb_bsp" ALIAS "ofx_torch_rouge" (ref AS STRING, hyp AS STRING) AS DOUBLE

' ── model / training ────────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION MODELCREATE LIB "gmb_bsp" ALIAS "ofx_torch_model_create" (arch AS STRING, cfg AS STRING) AS LONG
DECLARE FUNCTION SXF_TORCH_TRAINSTEP LIB "gmb_bsp" ALIAS "ofx_torch_train_step" (h AS LONG, x AS LONG, y AS LONG, opt AS STRING, loss AS STRING, lr AS DOUBLE, opts AS STRING) AS LONG
PUBLIC FUNCTION MODELTRAINSTEP(h AS LONG, x AS LONG, y AS LONG, opt AS STRING, loss AS STRING, lr AS DOUBLE, OPTIONAL opts AS STRING = "") AS LONG
    RETURN SXF_TORCH_TRAINSTEP(h, x, y, opt, loss, lr, opts)
END FUNCTION
PUBLIC DECLARE FUNCTION MODELLOSS LIB "gmb_bsp" ALIAS "ofx_torch_model_loss" (h AS LONG, x AS LONG, y AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION MODELFORWARD LIB "gmb_bsp" ALIAS "ofx_torch_model_forward" (h AS LONG, a AS LONG) AS LONG
PUBLIC DECLARE FUNCTION MODELPARAMETERS LIB "gmb_bsp" ALIAS "ofx_torch_model_parameters" (h AS LONG) AS LONG
PUBLIC DECLARE FUNCTION MODELSTATE LIB "gmb_bsp" ALIAS "ofx_torch_model_state" (h AS LONG) AS STRING
PUBLIC DECLARE FUNCTION MODELFREE LIB "gmb_bsp" ALIAS "ofx_torch_model_free" (h AS LONG) AS LONG
PUBLIC DECLARE FUNCTION MODELINPUT LIB "gmb_bsp" ALIAS "ofx_torch_model_input" (h AS LONG) AS LONG
PUBLIC DECLARE FUNCTION MODELOUTPUT LIB "gmb_bsp" ALIAS "ofx_torch_model_output" (h AS LONG) AS LONG
PUBLIC DECLARE FUNCTION MODELSAVE LIB "gmb_bsp" ALIAS "ofx_torch_model_save" (h AS LONG, path AS STRING) AS LONG
PUBLIC DECLARE FUNCTION MODELLOAD LIB "gmb_bsp" ALIAS "ofx_torch_model_load" (h AS LONG, path AS STRING) AS LONG
PUBLIC DECLARE FUNCTION MODELRESET LIB "gmb_bsp" ALIAS "ofx_torch_model_reset" (h AS LONG) AS LONG
DECLARE FUNCTION SXF_TORCH_MODELEXPORT LIB "gmb_bsp" ALIAS "ofx_torch_model_export" (h AS LONG, path AS STRING, format AS STRING) AS LONG
PUBLIC FUNCTION MODELEXPORT(h AS LONG, path AS STRING, OPTIONAL format AS STRING = "flat") AS LONG
    RETURN SXF_TORCH_MODELEXPORT(h, path, format)
END FUNCTION
DECLARE FUNCTION SXF_TORCH_DPOSTEP LIB "gmb_bsp" ALIAS "ofx_torch_model_dpo_step" (h AS LONG, ref AS LONG, x AS LONG, chosen AS LONG, rejected AS LONG, opts AS STRING) AS DOUBLE
PUBLIC FUNCTION MODELDPOSTEP(h AS LONG, ref AS LONG, x AS LONG, chosen AS LONG, rejected AS LONG, OPTIONAL opts AS STRING = "") AS DOUBLE
    RETURN SXF_TORCH_DPOSTEP(h, ref, x, chosen, rejected, opts)
END FUNCTION
PUBLIC DECLARE FUNCTION LOSSMSE LIB "gmb_bsp" ALIAS "ofx_torch_loss_mse" (a AS LONG, b AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION LOSSCROSSENTROPY LIB "gmb_bsp" ALIAS "ofx_torch_loss_ce" (a AS LONG, b AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION LOSSBINARY LIB "gmb_bsp" ALIAS "ofx_torch_loss_binary" (a AS LONG, b AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION ACCURACY LIB "gmb_bsp" ALIAS "ofx_torch_accuracy" (a AS LONG, b AS LONG) AS DOUBLE

' ── pipeline dati testuale / imatrix ────────────────────────────────────────
PUBLIC DECLARE FUNCTION TEXTENCODE LIB "gmb_bsp" ALIAS "ofx_torch_text_encode" (text AS STRING) AS LONG
PUBLIC DECLARE FUNCTION TEXTDECODE LIB "gmb_bsp" ALIAS "ofx_torch_textdecode" (h AS LONG) AS STRING
DECLARE FUNCTION SXF_TORCH_DATASETLOAD LIB "gmb_bsp" ALIAS "ofx_torch_dataset_load" (path AS STRING, opts AS STRING) AS LONG
PUBLIC FUNCTION DATASETLOAD(path AS STRING, OPTIONAL opts AS STRING = "") AS LONG
    RETURN SXF_TORCH_DATASETLOAD(path, opts)
END FUNCTION
PUBLIC DECLARE FUNCTION IMATRIXLOAD LIB "gmb_bsp" ALIAS "ofx_torch_imatrix_load" (path AS STRING) AS LONG
PUBLIC DECLARE FUNCTION IMATRIXRANKS LIB "gmb_bsp" ALIAS "ofx_torch_imatrix_ranks" (path AS STRING, min_rank AS LONG, max_rank AS LONG) AS LONG

' ═══════════════════════════════════════════════════════════════════════════
' Array-returning: la dylib espone <F>_N (costruisce e ritorna la lunghezza) e
' <F>_I (elemento i) con cache per-thread. Array vuoto quando n <= 0.
' ═══════════════════════════════════════════════════════════════════════════

DECLARE FUNCTION SXF_TORCH_TOARRAY_N LIB "gmb_bsp" ALIAS "ofx_torch_toarray_n" (h AS LONG) AS LONG
DECLARE FUNCTION SXF_TORCH_TOARRAY_I LIB "gmb_bsp" ALIAS "ofx_torch_toarray_i" (h AS LONG, idx AS LONG) AS DOUBLE
PUBLIC FUNCTION TOARRAY(h AS LONG) AS ARRAY OF DOUBLE
    DIM n AS LONG
    n = SXF_TORCH_TOARRAY_N(h)
    IF n <= 0 THEN
        DIM vuoto() AS DOUBLE
        RETURN vuoto
    END IF
    DIM o(n - 1) AS DOUBLE
    DIM i AS LONG
    FOR i = 0 TO n - 1
        o(i) = SXF_TORCH_TOARRAY_I(h, i)
    NEXT
    RETURN o
END FUNCTION

DECLARE FUNCTION SXF_TORCH_SHAPE_N LIB "gmb_bsp" ALIAS "ofx_torch_shape_n" (h AS LONG) AS LONG
DECLARE FUNCTION SXF_TORCH_SHAPE_I LIB "gmb_bsp" ALIAS "ofx_torch_shape_i" (h AS LONG, idx AS LONG) AS DOUBLE
PUBLIC FUNCTION SHAPE(h AS LONG) AS ARRAY OF LONG
    DIM n AS LONG
    n = SXF_TORCH_SHAPE_N(h)
    IF n <= 0 THEN
        DIM vuoto() AS LONG
        RETURN vuoto
    END IF
    DIM o(n - 1) AS LONG
    DIM i AS LONG
    FOR i = 0 TO n - 1
        o(i) = SXF_TORCH_SHAPE_I(h, i)
    NEXT
    RETURN o
END FUNCTION

DECLARE FUNCTION SXF_TORCH_TOPK_N LIB "gmb_bsp" ALIAS "ofx_torch_topk_n" (h AS LONG, k AS LONG) AS LONG
DECLARE FUNCTION SXF_TORCH_TOPK_I LIB "gmb_bsp" ALIAS "ofx_torch_topk_i" (h AS LONG, k AS LONG, idx AS LONG) AS DOUBLE
PUBLIC FUNCTION TOPK(h AS LONG, k AS LONG) AS ARRAY OF DOUBLE
    DIM n AS LONG
    n = SXF_TORCH_TOPK_N(h, k)
    IF n <= 0 THEN
        DIM vuoto() AS DOUBLE
        RETURN vuoto
    END IF
    DIM o(n - 1) AS DOUBLE
    DIM i AS LONG
    FOR i = 0 TO n - 1
        o(i) = SXF_TORCH_TOPK_I(h, k, i)
    NEXT
    RETURN o
END FUNCTION

DECLARE FUNCTION SXF_TORCH_ARGSORT_N LIB "gmb_bsp" ALIAS "ofx_torch_argsort_n" (h AS LONG) AS LONG
DECLARE FUNCTION SXF_TORCH_ARGSORT_I LIB "gmb_bsp" ALIAS "ofx_torch_argsort_i" (h AS LONG, idx AS LONG) AS DOUBLE
PUBLIC FUNCTION ARGSORT(h AS LONG) AS ARRAY OF DOUBLE
    DIM n AS LONG
    n = SXF_TORCH_ARGSORT_N(h)
    IF n <= 0 THEN
        DIM vuoto() AS DOUBLE
        RETURN vuoto
    END IF
    DIM o(n - 1) AS DOUBLE
    DIM i AS LONG
    FOR i = 0 TO n - 1
        o(i) = SXF_TORCH_ARGSORT_I(h, i)
    NEXT
    RETURN o
END FUNCTION

DECLARE FUNCTION SXF_TORCH_ONEHOT_N LIB "gmb_bsp" ALIAS "ofx_torch_onehot_n" (idx AS LONG, n AS LONG) AS LONG
DECLARE FUNCTION SXF_TORCH_ONEHOT_I LIB "gmb_bsp" ALIAS "ofx_torch_onehot_i" (idx AS LONG, n AS LONG, i AS LONG) AS DOUBLE
PUBLIC FUNCTION ONEHOT(idx AS LONG, n AS LONG) AS ARRAY OF DOUBLE
    DIM k AS LONG
    k = SXF_TORCH_ONEHOT_N(idx, n)
    IF k <= 0 THEN
        DIM vuoto() AS DOUBLE
        RETURN vuoto
    END IF
    DIM o(k - 1) AS DOUBLE
    DIM i AS LONG
    FOR i = 0 TO k - 1
        o(i) = SXF_TORCH_ONEHOT_I(idx, n, i)
    NEXT
    RETURN o
END FUNCTION

DECLARE FUNCTION SXF_TORCH_CLIP_N LIB "gmb_bsp" ALIAS "ofx_torch_clip_n" (h AS LONG, lo AS DOUBLE, hi AS DOUBLE) AS LONG
DECLARE FUNCTION SXF_TORCH_CLIP_I LIB "gmb_bsp" ALIAS "ofx_torch_clip_i" (h AS LONG, lo AS DOUBLE, hi AS DOUBLE, idx AS LONG) AS DOUBLE
PUBLIC FUNCTION CLIP(h AS LONG, lo AS DOUBLE, hi AS DOUBLE) AS ARRAY OF DOUBLE
    DIM n AS LONG
    n = SXF_TORCH_CLIP_N(h, lo, hi)
    IF n <= 0 THEN
        DIM vuoto() AS DOUBLE
        RETURN vuoto
    END IF
    DIM o(n - 1) AS DOUBLE
    DIM i AS LONG
    FOR i = 0 TO n - 1
        o(i) = SXF_TORCH_CLIP_I(h, lo, hi, i)
    NEXT
    RETURN o
END FUNCTION

DECLARE FUNCTION SXF_TORCH_NORMALIZE_N LIB "gmb_bsp" ALIAS "ofx_torch_normalize_n" (h AS LONG) AS LONG
DECLARE FUNCTION SXF_TORCH_NORMALIZE_I LIB "gmb_bsp" ALIAS "ofx_torch_normalize_i" (h AS LONG, idx AS LONG) AS DOUBLE
PUBLIC FUNCTION NORMALIZE(h AS LONG) AS ARRAY OF DOUBLE
    DIM n AS LONG
    n = SXF_TORCH_NORMALIZE_N(h)
    IF n <= 0 THEN
        DIM vuoto() AS DOUBLE
        RETURN vuoto
    END IF
    DIM o(n - 1) AS DOUBLE
    DIM i AS LONG
    FOR i = 0 TO n - 1
        o(i) = SXF_TORCH_NORMALIZE_I(h, i)
    NEXT
    RETURN o
END FUNCTION

DECLARE FUNCTION SXF_TORCH_STANDARDIZE_N LIB "gmb_bsp" ALIAS "ofx_torch_standardize_n" (h AS LONG) AS LONG
DECLARE FUNCTION SXF_TORCH_STANDARDIZE_I LIB "gmb_bsp" ALIAS "ofx_torch_standardize_i" (h AS LONG, idx AS LONG) AS DOUBLE
PUBLIC FUNCTION STANDARDIZE(h AS LONG) AS ARRAY OF DOUBLE
    DIM n AS LONG
    n = SXF_TORCH_STANDARDIZE_N(h)
    IF n <= 0 THEN
        DIM vuoto() AS DOUBLE
        RETURN vuoto
    END IF
    DIM o(n - 1) AS DOUBLE
    DIM i AS LONG
    FOR i = 0 TO n - 1
        o(i) = SXF_TORCH_STANDARDIZE_I(h, i)
    NEXT
    RETURN o
END FUNCTION
