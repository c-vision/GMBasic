' browser.inc — namespace BROWSER (CUA Browser) via FFI.
'
' Il motore è il runtime condiviso gmb_agent_runtime (gmb_cua_runtime.c + gmb_browser_cdp.c),
' esposto dalla dylib `libgmb_bsp` tramite gli adattatori `ofx_browser_*`
' (GMBasic/native/gmb_vm_c/gmb_cua_ffi.c): convertono il `gmb_string_t` in `const char*`
' (ABI di DECLARE ... AS STRING). NESSUNA logica duplicata: la semantica (CDP) resta in C.
'
' Superficie: 21 funzioni, tutte con ritorno STRING (JSON o esito). I parametri numerici e
' booleani sono STRING come nella superficie storica del builtin: gli adattatori li convertono
' (atoi; truthy = non vuoto e non "0"/"false"/"no").
'
' Piattaforma: richiede un Chrome/Chromium con CDP attivo (GMBASIC_CDP_PORT, default 9222) e
' l'agent runtime linkato (macOS). Senza CDP le funzioni ritornano l'errore esplicito
' "error: CDP connect fallita ...".
'
' Uso: IMPORT BROWSER
'
' Nomi e arità storici:
'   NAVIGATE(url)              SNAPSHOT()                 CLICK(selector)
'   FILL(selector, value)      EVALUATE(expr)             START([engine][, port][, profile])
'   ACCESSTREE()               SCREENSHOT([path])         GETCOOKIES()
'   SETCOOKIE(name, value[, url])                         CLEARCOOKIES()
'   SETHEADER(name, value)     SETUSERAGENT(ua)           HUMANCLICK(selector)
'   HUMANFILL(selector,value)  HUMANSCROLL(dy)            OBSERVE([preset])
'   FIND(text[, regex])        NETLOG([clear])            CONSOLE([clear])   AUTH(op, name)

NAMESPACE BROWSER

' ── funzioni ad arità fissa ──────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION NAVIGATE LIB "gmb_bsp" ALIAS "ofx_browser_navigate" (url AS STRING) AS STRING
PUBLIC DECLARE FUNCTION SNAPSHOT LIB "gmb_bsp" ALIAS "ofx_browser_snapshot" () AS STRING
PUBLIC DECLARE FUNCTION CLICK LIB "gmb_bsp" ALIAS "ofx_browser_click" (selector AS STRING) AS STRING
PUBLIC DECLARE FUNCTION FILL LIB "gmb_bsp" ALIAS "ofx_browser_fill" (selector AS STRING, value AS STRING) AS STRING
PUBLIC DECLARE FUNCTION EVALUATE LIB "gmb_bsp" ALIAS "ofx_browser_evaluate" (expression AS STRING) AS STRING
PUBLIC DECLARE FUNCTION ACCESSTREE LIB "gmb_bsp" ALIAS "ofx_browser_access_tree" () AS STRING
PUBLIC DECLARE FUNCTION GETCOOKIES LIB "gmb_bsp" ALIAS "ofx_browser_get_cookies" () AS STRING
PUBLIC DECLARE FUNCTION CLEARCOOKIES LIB "gmb_bsp" ALIAS "ofx_browser_clear_cookies" () AS STRING
PUBLIC DECLARE FUNCTION SETHEADER LIB "gmb_bsp" ALIAS "ofx_browser_set_header" (name AS STRING, value AS STRING) AS STRING
PUBLIC DECLARE FUNCTION SETUSERAGENT LIB "gmb_bsp" ALIAS "ofx_browser_set_user_agent" (userAgent AS STRING) AS STRING
PUBLIC DECLARE FUNCTION HUMANCLICK LIB "gmb_bsp" ALIAS "ofx_browser_human_click" (selector AS STRING) AS STRING
PUBLIC DECLARE FUNCTION HUMANFILL LIB "gmb_bsp" ALIAS "ofx_browser_human_fill" (selector AS STRING, value AS STRING) AS STRING
PUBLIC DECLARE FUNCTION HUMANSCROLL LIB "gmb_bsp" ALIAS "ofx_browser_human_scroll" (dy AS STRING) AS STRING
PUBLIC DECLARE FUNCTION AUTH LIB "gmb_bsp" ALIAS "ofx_browser_auth" (op AS STRING, name AS STRING) AS STRING

' ── funzioni con parametri opzionali (wrapper: la DECLARE non ha OPTIONAL) ───
DECLARE FUNCTION SXF_START LIB "gmb_bsp" ALIAS "ofx_browser_start" (engine AS STRING, port AS STRING, profile AS STRING) AS STRING
DECLARE FUNCTION SXF_SCREENSHOT LIB "gmb_bsp" ALIAS "ofx_browser_screenshot" (path AS STRING) AS STRING
DECLARE FUNCTION SXF_SETCOOKIE LIB "gmb_bsp" ALIAS "ofx_browser_set_cookie" (name AS STRING, value AS STRING, url AS STRING) AS STRING
DECLARE FUNCTION SXF_OBSERVE LIB "gmb_bsp" ALIAS "ofx_browser_observe" (preset AS STRING) AS STRING
DECLARE FUNCTION SXF_FIND LIB "gmb_bsp" ALIAS "ofx_browser_find" (text AS STRING, regex AS STRING) AS STRING
DECLARE FUNCTION SXF_NETLOG LIB "gmb_bsp" ALIAS "ofx_browser_netlog" (clear AS STRING) AS STRING
DECLARE FUNCTION SXF_CONSOLE LIB "gmb_bsp" ALIAS "ofx_browser_console" (clear AS STRING) AS STRING

PUBLIC FUNCTION START(OPTIONAL engine AS STRING = "", OPTIONAL port AS STRING = "", OPTIONAL profile AS STRING = "") AS STRING
    RETURN SXF_START(engine, port, profile)
END FUNCTION

PUBLIC FUNCTION SCREENSHOT(OPTIONAL path AS STRING = "") AS STRING
    RETURN SXF_SCREENSHOT(path)
END FUNCTION

PUBLIC FUNCTION SETCOOKIE(name AS STRING, value AS STRING, OPTIONAL url AS STRING = "") AS STRING
    RETURN SXF_SETCOOKIE(name, value, url)
END FUNCTION

PUBLIC FUNCTION OBSERVE(OPTIONAL preset AS STRING = "") AS STRING
    RETURN SXF_OBSERVE(preset)
END FUNCTION

PUBLIC FUNCTION FIND(text AS STRING, OPTIONAL regex AS STRING = "") AS STRING
    RETURN SXF_FIND(text, regex)
END FUNCTION

PUBLIC FUNCTION NETLOG(OPTIONAL clear AS STRING = "") AS STRING
    RETURN SXF_NETLOG(clear)
END FUNCTION

PUBLIC FUNCTION CONSOLE(OPTIONAL clear AS STRING = "") AS STRING
    RETURN SXF_CONSOLE(clear)
END FUNCTION
