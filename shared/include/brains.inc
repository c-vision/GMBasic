' brains.inc — namespace BRAINS (grafo del cervello) via FFI.
'
' Il motore è il runtime C condiviso (gmb_runtime_c/src/gmb_secondbrain.c:
' gmb_graph_query_multi / gmb_graph_brain_query), esposto da `libgmb_bsp` tramite gli
' adattatori `ofx_brains_*` (native/gmb_vm_c/gmb_cua_ffi.c). Dal 2026-11-29 è FFI anche
' su IL/PCode: prima usavano `gmb_pkg_brain_lookup` (altra API); il canone è il motore C.
'
' I COMANDI legacy `BRAINS BUILD/UPDATE/FIND PATH/RDD` restano builtin (dispatcher nel
' parser). Queste 9 funzioni sono di sola lettura: caricano il grafo JSON del brain e
' rispondono; nessuno stato condiviso da allineare.
'
' Uso: IMPORT BRAINS
'
' QUERYMULTI(query[, brains]) -> STRING (JSON, merge multi-brain)
' BYTAG(brain, tag) / BYFOLDER(brain, folder) / NEIGHBORS(brain, node) -> STRING
' PATH(brain, fromNode, toNode) -> STRING
' ADJACENCY(brain) / STATS(brain) / DOT(brain) -> STRING
' ISVALID(brain) -> DOUBLE (0/1)

NAMESPACE BRAINS

' ── primitive (motore C, JSON) ───────────────────────────────────────────────
DECLARE FUNCTION SXF_QUERYMULTI LIB "gmb_bsp" ALIAS "ofx_brains_query_multi" (query AS STRING, brains AS STRING) AS STRING
DECLARE FUNCTION SXF_QUERY LIB "gmb_bsp" ALIAS "ofx_brains_query" (brain AS STRING, op AS STRING, a1 AS STRING, a2 AS STRING) AS STRING
DECLARE FUNCTION SXF_ISVALID LIB "gmb_bsp" ALIAS "ofx_brains_is_valid" (brain AS STRING) AS DOUBLE

' ── API pubblica (nomi/arità storici) ────────────────────────────────────────
PUBLIC FUNCTION QUERYMULTI(query AS STRING, OPTIONAL brains AS STRING = "") AS STRING
    RETURN SXF_QUERYMULTI(query, brains)
END FUNCTION

PUBLIC FUNCTION BYTAG(brain AS STRING, tag AS STRING) AS STRING
    RETURN SXF_QUERY(brain, "BYTAG", tag, "")
END FUNCTION

PUBLIC FUNCTION BYFOLDER(brain AS STRING, folder AS STRING) AS STRING
    RETURN SXF_QUERY(brain, "BYFOLDER", folder, "")
END FUNCTION

PUBLIC FUNCTION NEIGHBORS(brain AS STRING, node AS STRING) AS STRING
    RETURN SXF_QUERY(brain, "NEIGHBORS", node, "")
END FUNCTION

PUBLIC FUNCTION PATH(brain AS STRING, fromNode AS STRING, toNode AS STRING) AS STRING
    RETURN SXF_QUERY(brain, "PATH", fromNode, toNode)
END FUNCTION

PUBLIC FUNCTION ADJACENCY(brain AS STRING) AS STRING
    RETURN SXF_QUERY(brain, "ADJACENCY", "", "")
END FUNCTION

PUBLIC FUNCTION STATS(brain AS STRING) AS STRING
    RETURN SXF_QUERY(brain, "STATS", "", "")
END FUNCTION

PUBLIC FUNCTION DOT(brain AS STRING) AS STRING
    RETURN SXF_QUERY(brain, "DOT", "", "")
END FUNCTION

PUBLIC FUNCTION ISVALID(brain AS STRING) AS DOUBLE
    RETURN SXF_ISVALID(brain)
END FUNCTION
