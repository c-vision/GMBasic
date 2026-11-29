' computer.inc — namespace COMPUTER (Computer Use) via FFI.
'
' Il motore è il runtime condiviso gmb_agent_runtime (gmb_cua_runtime.c), esposto dalla
' dylib `libgmb_bsp` (la SHARED della VM, che linka gmb_vm → gmb_agent_runtime). Gli
' adattatori `ofx_computer_*` (native/gmb_vm_c/gmb_cua_ffi.c) convertono il `gmb_string_t`
' di ritorno in `const char*` (ABI di DECLARE ... AS STRING): NESSUNA logica duplicata.
'
' Superficie: 12 funzioni, nessun handle. Ritorni:
'   - STRING: JSON `{"ok",...}` oppure un percorso (registrazione);
'   - DOUBLE: 0 = ok, -1 = errore.
'
' Piattaforma: macOS (Screen Recording + Accessibilità). Sui RID dove l'agent runtime non
' è linkato (Linux/Windows) il loader FFI non trova i simboli: errore esplicito.
'
' Uso: IMPORT COMPUTER
'
' I nomi e le arità sono quelli storici del namespace builtin:
'   SCREENSHOT([path])                SCREENRECORD([path][, fps])
'   SCREENRECORDSTART(path[, fps])    SCREENRECORDSTOP()   SCREENRECORDSTATUS()
'   CLICK(x,y)  DOUBLECLICK(x,y)  MOVE(x,y)  TYPE(text)  KEY(keys)  HOTKEY(combo)
'   WINDOWS()

NAMESPACE COMPUTER

' ── adattatori C (gmb_cua_ffi.c) ─────────────────────────────────────────────
DECLARE FUNCTION SXF_SCREENSHOT LIB "gmb_bsp" ALIAS "ofx_computer_screenshot" (path AS STRING) AS STRING
DECLARE FUNCTION SXF_WINDOWS LIB "gmb_bsp" ALIAS "ofx_computer_windows" () AS STRING
DECLARE FUNCTION SXF_SCREENRECORD LIB "gmb_bsp" ALIAS "ofx_computer_screenrecord" (path AS STRING, fps AS DOUBLE) AS STRING
DECLARE FUNCTION SXF_SCREENRECORDSTART LIB "gmb_bsp" ALIAS "ofx_computer_screenrecord_start" (path AS STRING, fps AS DOUBLE) AS STRING
DECLARE FUNCTION SXF_SCREENRECORDSTOP LIB "gmb_bsp" ALIAS "ofx_computer_screenrecord_stop" () AS STRING
DECLARE FUNCTION SXF_SCREENRECORDSTATUS LIB "gmb_bsp" ALIAS "ofx_computer_screenrecord_status" () AS STRING
DECLARE FUNCTION SXF_CLICK LIB "gmb_bsp" ALIAS "ofx_computer_click" (x AS DOUBLE, y AS DOUBLE) AS DOUBLE
DECLARE FUNCTION SXF_DOUBLECLICK LIB "gmb_bsp" ALIAS "ofx_computer_double_click" (x AS DOUBLE, y AS DOUBLE) AS DOUBLE
DECLARE FUNCTION SXF_MOVE LIB "gmb_bsp" ALIAS "ofx_computer_move" (x AS DOUBLE, y AS DOUBLE) AS DOUBLE
DECLARE FUNCTION SXF_TYPE LIB "gmb_bsp" ALIAS "ofx_computer_type" (text AS STRING) AS DOUBLE
DECLARE FUNCTION SXF_KEY LIB "gmb_bsp" ALIAS "ofx_computer_key" (keys AS STRING) AS DOUBLE
DECLARE FUNCTION SXF_HOTKEY LIB "gmb_bsp" ALIAS "ofx_computer_hotkey" (combo AS STRING) AS DOUBLE

' ── API pubblica (nomi/arità storiche) ───────────────────────────────────────
PUBLIC FUNCTION SCREENSHOT(OPTIONAL path AS STRING = "") AS STRING
    RETURN SXF_SCREENSHOT(path)
END FUNCTION

PUBLIC FUNCTION WINDOWS() AS STRING
    RETURN SXF_WINDOWS()
END FUNCTION

PUBLIC FUNCTION SCREENRECORD(OPTIONAL path AS STRING = "", OPTIONAL fps AS DOUBLE = 10) AS STRING
    RETURN SXF_SCREENRECORD(path, fps)
END FUNCTION

PUBLIC FUNCTION SCREENRECORDSTART(path AS STRING, OPTIONAL fps AS DOUBLE = 10) AS STRING
    RETURN SXF_SCREENRECORDSTART(path, fps)
END FUNCTION

PUBLIC FUNCTION SCREENRECORDSTOP() AS STRING
    RETURN SXF_SCREENRECORDSTOP()
END FUNCTION

PUBLIC FUNCTION SCREENRECORDSTATUS() AS STRING
    RETURN SXF_SCREENRECORDSTATUS()
END FUNCTION

PUBLIC FUNCTION CLICK(x AS DOUBLE, y AS DOUBLE) AS DOUBLE
    RETURN SXF_CLICK(x, y)
END FUNCTION

PUBLIC FUNCTION DOUBLECLICK(x AS DOUBLE, y AS DOUBLE) AS DOUBLE
    RETURN SXF_DOUBLECLICK(x, y)
END FUNCTION

PUBLIC FUNCTION MOVE(x AS DOUBLE, y AS DOUBLE) AS DOUBLE
    RETURN SXF_MOVE(x, y)
END FUNCTION

PUBLIC FUNCTION TYPE(text AS STRING) AS DOUBLE
    RETURN SXF_TYPE(text)
END FUNCTION

PUBLIC FUNCTION KEY(keys AS STRING) AS DOUBLE
    RETURN SXF_KEY(keys)
END FUNCTION

PUBLIC FUNCTION HOTKEY(combo AS STRING) AS DOUBLE
    RETURN SXF_HOTKEY(combo)
END FUNCTION
