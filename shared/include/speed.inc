' speed.inc — namespace SPEED: funzioni via FFI sul motore C (libgmb_db).
'
' PERCHÉ. Memtable, WAL, SST, cursore, indici, manifest e durabilità del database
' SPEED vivono in C (`gmb_db_speed_*` in libgmb_db) — lo stesso motore che usano i
' comandi `SPEED OPEN/USE/PUT/GET/GO/SKIP/SET/CLOSE`. Le funzioni che restituiscono
' un valore erano builtin (IL/PCode sul motore managed, VM/C e C99Native in C): qui
' diventano un modulo FFI (`ofx_speed_*` in `gmb_db_c/src/gmb_speed_ffi.c`) sulla
' STESSA dylib, così comandi e funzioni condividono stato e cursore (§0bis).
'
' Le funzioni operano sul database SPEED CORRENTE (l'ultimo aperto), come su
' VM/C e C99Native; l'alias è accettato per compatibilità di firma. I valori BIT
' sono -1/0, la convenzione comune alle quattro gambe.
'
' NB: le funzioni pubbliche NON si dichiarano direttamente `DECLARE` quando il nome
' è anche una parola chiave del linguaggio (INFO, SETDURABILITY, VALIDATE, EOF, …):
' dentro il corpo la chiamata verrebbe risolta sul TokenKind (es. DBF SETDURABILITY)
' invece che sull'import. Si dichiara sempre un alias `SXF_*` e lo si richiama.
'
' RESTANO builtin:
'   - SELECTED()  → è il token condiviso `Selected` di DBF/ISAM (numero d'area),
'                   non una funzione del motore SPEED;
'   - SETMANY()   → riceve una LIST OF <UDT> (tipo del chiamante), che non ha
'                   corrispondenza nel ponte FFI.
'
' Uso: IMPORT SPEED

NAMESPACE SPEED

' ── INFO([dbAlias]) ─────────────────────────────────────────────────────────
DECLARE FUNCTION SXF_SPEED_INFO LIB "gmb_db" ALIAS "ofx_speed_info" () AS STRING
PUBLIC FUNCTION INFO() AS STRING
    RETURN SXF_SPEED_INFO()
END FUNCTION
PUBLIC FUNCTION INFO(dbAlias AS STRING) AS STRING
    RETURN SXF_SPEED_INFO()
END FUNCTION

' ── SETDURABILITY(mode) / SETDURABILITY(dbAlias, mode) ──────────────────────
DECLARE FUNCTION SXF_SPEED_SETDUR LIB "gmb_db" ALIAS "ofx_speed_setdurability" (mode AS STRING) AS STRING
PUBLIC FUNCTION SETDURABILITY(mode AS STRING) AS STRING
    RETURN SXF_SPEED_SETDUR(mode)
END FUNCTION
PUBLIC FUNCTION SETDURABILITY(dbAlias AS STRING, mode AS STRING) AS STRING
    RETURN SXF_SPEED_SETDUR(mode)
END FUNCTION

' ── FLUSHDURABILITY([dbAlias]) ──────────────────────────────────────────────
DECLARE FUNCTION SXF_SPEED_FLUSH LIB "gmb_db" ALIAS "ofx_speed_flushdurability" () AS LONG
PUBLIC FUNCTION FLUSHDURABILITY() AS BIT
    RETURN SXF_SPEED_FLUSH() <> 0
END FUNCTION
PUBLIC FUNCTION FLUSHDURABILITY(dbAlias AS STRING) AS BIT
    RETURN SXF_SPEED_FLUSH() <> 0
END FUNCTION

' ── BEGINGROUPCOMMIT([dbAlias]) ─────────────────────────────────────────────
DECLARE FUNCTION SXF_SPEED_BEGINGC LIB "gmb_db" ALIAS "ofx_speed_begingroupcommit" () AS LONG
PUBLIC FUNCTION BEGINGROUPCOMMIT() AS BIT
    RETURN SXF_SPEED_BEGINGC() <> 0
END FUNCTION
PUBLIC FUNCTION BEGINGROUPCOMMIT(dbAlias AS STRING) AS BIT
    RETURN SXF_SPEED_BEGINGC() <> 0
END FUNCTION

' ── ENDGROUPCOMMIT([dbAlias]) ───────────────────────────────────────────────
DECLARE FUNCTION SXF_SPEED_ENDGC LIB "gmb_db" ALIAS "ofx_speed_endgroupcommit" () AS LONG
PUBLIC FUNCTION ENDGROUPCOMMIT() AS BIT
    RETURN SXF_SPEED_ENDGC() <> 0
END FUNCTION
PUBLIC FUNCTION ENDGROUPCOMMIT(dbAlias AS STRING) AS BIT
    RETURN SXF_SPEED_ENDGC() <> 0
END FUNCTION

' ── VALIDATE() / (dbAlias) / (dbAlias, full) ────────────────────────────────
' Il controllo è sempre completo (il flag `full` è informativo, come in C99Native).
DECLARE FUNCTION SXF_SPEED_VALIDATE LIB "gmb_db" ALIAS "ofx_speed_validate" () AS LONG
PUBLIC FUNCTION VALIDATE() AS BIT
    RETURN SXF_SPEED_VALIDATE() <> 0
END FUNCTION
PUBLIC FUNCTION VALIDATE(dbAlias AS STRING) AS BIT
    RETURN SXF_SPEED_VALIDATE() <> 0
END FUNCTION
PUBLIC FUNCTION VALIDATE(dbAlias AS STRING, full AS BIT) AS BIT
    RETURN SXF_SPEED_VALIDATE() <> 0
END FUNCTION

' ── EOF([alias]) ────────────────────────────────────────────────────────────
' Il token `EOF` è condiviso con IO/DBF: la dichiarazione qualificata in questo
' namespace è ciò che fa risolvere `SPEED.EOF(alias)` al motore SPEED (prima, su
' C99Native, cadeva sul ramo FILE e rispondeva sempre "vero").
DECLARE FUNCTION SXF_SPEED_EOF LIB "gmb_db" ALIAS "ofx_speed_eof" (alias AS STRING) AS LONG
PUBLIC FUNCTION EOF(OPTIONAL area AS STRING = "") AS BIT
    RETURN SXF_SPEED_EOF(area) <> 0
END FUNCTION
