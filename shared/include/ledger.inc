' ledger.inc — namespace LEDGER: 17 funzioni via FFI sul motore C (libgmb_db).
' I COMANDI usano l'handle numerico esplicito (niente registro managed).
'
' PERCHÉ. Il journal, l'indice, il cursore e il bilanciamento vivono in C
' (`gmb_db_ledger_*`, libgmb_db). Erano builtin: IL/PCode passavano da
' `NativeLedger`/`DatabaseService`, VM/C e C99Native dal C. Qui sono un modulo
' FFI (`ofx_ledger_*` in `gmb_db_c/src/gmb_ledger_ffi.c`) sulla STESSA dylib
' `libgmb_db`, quindi comandi e funzioni condividono journal e cursore (§0bis).
'
' Le funzioni che rendono collezioni (ACCOUNTS/BALANCE/REGISTER/GET) rendono
' JSON (il wrapper fa JSON.PARSE); ADD/EDIT ricevono il dict dei postings e lo
' serializzano in JSON per lo shim C.
'
' I comandi `LEDGER OPEN/ADD/EDIT/...` restano builtin (stessa dylib).
'
' Uso: IMPORT LEDGER

IMPORT JSON

NAMESPACE LEDGER

PUBLIC DECLARE FUNCTION OPEN LIB "gmb_db" ALIAS "ofx_ledger_open" (path AS STRING) AS LONG

DECLARE FUNCTION SXF_LEDGER_ADD LIB "gmb_db" ALIAS "ofx_ledger_add" (h AS LONG, date AS STRING, desc AS STRING, postingsJson AS STRING) AS LONG
PUBLIC FUNCTION ADD(h AS LONG, date AS STRING, desc AS STRING, postings AS DICT OF STRING, CURRENCY) AS LONG
    RETURN SXF_LEDGER_ADD(h, date, desc, JSON.STRINGIFY(postings))
END FUNCTION

DECLARE FUNCTION SXF_LEDGER_EDIT LIB "gmb_db" ALIAS "ofx_ledger_edit" (h AS LONG, txId AS LONG, date AS STRING, desc AS STRING, postingsJson AS STRING) AS LONG
PUBLIC FUNCTION EDIT(h AS LONG, txId AS LONG, date AS STRING, desc AS STRING, postings AS DICT OF STRING, CURRENCY) AS LONG
    RETURN SXF_LEDGER_EDIT(h, txId, date, desc, JSON.STRINGIFY(postings))
END FUNCTION

DECLARE FUNCTION SXF_LEDGER_VALIDATE LIB "gmb_db" ALIAS "ofx_ledger_validate" (h AS LONG) AS LONG
PUBLIC FUNCTION VALIDATE(h AS LONG) AS BIT
    RETURN SXF_LEDGER_VALIDATE(h) <> 0
END FUNCTION

PUBLIC DECLARE FUNCTION COUNT LIB "gmb_db" ALIAS "ofx_ledger_count" (h AS LONG) AS LONG
PUBLIC DECLARE FUNCTION LASTREC LIB "gmb_db" ALIAS "ofx_ledger_count" (h AS LONG) AS LONG
PUBLIC DECLARE FUNCTION RECNO LIB "gmb_db" ALIAS "ofx_ledger_recno" (h AS LONG) AS LONG

DECLARE FUNCTION SXF_LEDGER_EOF LIB "gmb_db" ALIAS "ofx_ledger_eof" (h AS LONG) AS LONG
PUBLIC FUNCTION EOF(h AS LONG) AS BIT
    RETURN SXF_LEDGER_EOF(h) <> 0
END FUNCTION

DECLARE FUNCTION SXF_LEDGER_BOF LIB "gmb_db" ALIAS "ofx_ledger_bof" (h AS LONG) AS LONG
PUBLIC FUNCTION BOF(h AS LONG) AS BIT
    RETURN SXF_LEDGER_BOF(h) <> 0
END FUNCTION

DECLARE FUNCTION SXF_LEDGER_FOUND LIB "gmb_db" ALIAS "ofx_ledger_found" (h AS LONG) AS LONG
PUBLIC FUNCTION FOUND(h AS LONG) AS BIT
    RETURN SXF_LEDGER_FOUND(h) <> 0
END FUNCTION

DECLARE FUNCTION SXF_LEDGER_ACCOUNTS LIB "gmb_db" ALIAS "ofx_ledger_accounts" (h AS LONG, root AS STRING) AS STRING
PUBLIC FUNCTION ACCOUNTS(h AS LONG, OPTIONAL root AS STRING = "") AS JSON
    RETURN JSON.PARSE(SXF_LEDGER_ACCOUNTS(h, root))
END FUNCTION

DECLARE FUNCTION SXF_LEDGER_BALANCE LIB "gmb_db" ALIAS "ofx_ledger_balance" (h AS LONG, query AS STRING) AS STRING
PUBLIC FUNCTION BALANCE(h AS LONG, OPTIONAL query AS STRING = "") AS JSON
    RETURN JSON.PARSE(SXF_LEDGER_BALANCE(h, query))
END FUNCTION

DECLARE FUNCTION SXF_LEDGER_REGISTER LIB "gmb_db" ALIAS "ofx_ledger_register" (h AS LONG, query AS STRING) AS STRING
PUBLIC FUNCTION REGISTER(h AS LONG, OPTIONAL query AS STRING = "") AS JSON
    RETURN JSON.PARSE(SXF_LEDGER_REGISTER(h, query))
END FUNCTION

DECLARE FUNCTION SXF_LEDGER_GET LIB "gmb_db" ALIAS "ofx_ledger_get" (h AS LONG, txId AS LONG) AS STRING
PUBLIC FUNCTION GET(h AS LONG, OPTIONAL txId AS LONG = 0) AS JSON
    RETURN JSON.PARSE(SXF_LEDGER_GET(h, txId))
END FUNCTION

PUBLIC DECLARE FUNCTION VARIANCE LIB "gmb_db" ALIAS "ofx_ledger_variance" (h AS LONG, account AS STRING, period AS STRING) AS DOUBLE

DECLARE FUNCTION SXF_LEDGER_PLOT LIB "gmb_db" ALIAS "ofx_ledger_plot" (h AS LONG, query AS STRING) AS LONG
PUBLIC FUNCTION PLOT(h AS LONG, query AS STRING, chartType AS STRING) AS LONG
    RETURN SXF_LEDGER_PLOT(h, query)
END FUNCTION

PUBLIC DECLARE FUNCTION IMPORT LIB "gmb_db" ALIAS "ofx_ledger_import" (h AS LONG, csvPath AS STRING, mappingRules AS STRING) AS LONG
