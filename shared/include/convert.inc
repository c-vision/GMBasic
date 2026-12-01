' convert.inc — namespace CONVERT: conversione documentale via FFI (gmb_doc_c).
'
' PERCHÉ. La conversione file → md/html/text, l'API a handle dei PDF e l'estrazione
' vivono già in C (`native/gmb_doc_c`, `gmb_doc.h`). Erano builtin: IL/PCode passavano
' da `IlRuntime.Doc*`/`NativeDocPdf`/`ConversionLazy`, VM/C e C99Native dal C. Qui
' diventano un modulo FFI con UNA sola implementazione per le 4 gambe (§0bis).
'
' DOVE VIVE. `libgmb_bsp` (linka `gmb_vm`, che include `gmb_doc`): adattatori
' `ofx_doc_*` in `native/gmb_vm_c/gmb_doc_ffi.c`.
'
' Restano builtin le funzioni del **Markdown AST** (`PARSE`, `HEADINGS`, `LINKS`,
' `MDIMAGES`, `TABLES`, `CODEBLOCKS`, `TREE`, `RENDERHTML`, `RENDERTEXT`, `VALIDATE`,
' `QUERY`, `STRIP`, `FORMAT`): lavorano su valori JSON e il parser/renderer è managed
' (`ConversionLib`), senza un motore C equivalente. I comandi `CONVERT … TO …`,
' `CONVBAT`, `WEB2MD`, `CONVERT EXTRACT TO`, `CONVERT RENDER TO` restano builtin ma
' passano dallo stesso motore C.
'
' Uso: IMPORT CONVERT

NAMESPACE CONVERT

' ── conversione file → formato ─────────────────────────────────────────────
PUBLIC DECLARE FUNCTION TOMD LIB "gmb_bsp" ALIAS "ofx_doc_tomd" (path AS STRING) AS STRING
PUBLIC DECLARE FUNCTION TOHTML LIB "gmb_bsp" ALIAS "ofx_doc_tohtml" (path AS STRING) AS STRING
PUBLIC DECLARE FUNCTION TOTEXT LIB "gmb_bsp" ALIAS "ofx_doc_totext" (path AS STRING) AS STRING

DECLARE FUNCTION SXF_CONVERT_BATCH LIB "gmb_bsp" ALIAS "ofx_doc_batch" (dir AS STRING, fmt AS STRING, rec AS LONG) AS STRING
PUBLIC FUNCTION BATCH(dir AS STRING, OPTIONAL fmt AS STRING = "md", OPTIONAL rec AS LONG = 0) AS STRING
    RETURN SXF_CONVERT_BATCH(dir, fmt, rec)
END FUNCTION

PUBLIC DECLARE FUNCTION WEB LIB "gmb_bsp" ALIAS "ofx_doc_web" (url AS STRING) AS STRING
PUBLIC DECLARE FUNCTION FORMATS LIB "gmb_bsp" ALIAS "ofx_doc_formats" () AS STRING

' ── API a handle (PDF) ─────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION OPEN LIB "gmb_bsp" ALIAS "ofx_doc_open" (path AS STRING) AS LONG
PUBLIC DECLARE FUNCTION CLOSE LIB "gmb_bsp" ALIAS "ofx_doc_close" (h AS LONG) AS LONG
PUBLIC DECLARE FUNCTION PAGECOUNT LIB "gmb_bsp" ALIAS "ofx_doc_page_count" (h AS LONG) AS LONG

DECLARE FUNCTION SXF_DOC_TEXT LIB "gmb_bsp" ALIAS "ofx_doc_text" (h AS LONG, page AS LONG) AS STRING
PUBLIC FUNCTION TEXT(h AS LONG, OPTIONAL page AS LONG = -1) AS STRING
    RETURN SXF_DOC_TEXT(h, page)
END FUNCTION

DECLARE FUNCTION SXF_DOC_MARKDOWN LIB "gmb_bsp" ALIAS "ofx_doc_markdown" (h AS LONG, page AS LONG) AS STRING
PUBLIC FUNCTION MARKDOWN(h AS LONG, OPTIONAL page AS LONG = -1) AS STRING
    RETURN SXF_DOC_MARKDOWN(h, page)
END FUNCTION

DECLARE FUNCTION SXF_DOC_HTML LIB "gmb_bsp" ALIAS "ofx_doc_html" (h AS LONG, page AS LONG) AS STRING
PUBLIC FUNCTION HTML(h AS LONG, OPTIONAL page AS LONG = -1) AS STRING
    RETURN SXF_DOC_HTML(h, page)
END FUNCTION

PUBLIC DECLARE FUNCTION METADATA LIB "gmb_bsp" ALIAS "ofx_doc_metadata" (h AS LONG) AS STRING
PUBLIC DECLARE FUNCTION SEARCH LIB "gmb_bsp" ALIAS "ofx_doc_search" (h AS LONG, pattern AS STRING) AS STRING

' IMAGES(h [, page], dir): la pagina è opzionale PRIMA di un argomento obbligatorio —
' due overload per arità (2 = pagina 0, 3 = pagina esplicita).
DECLARE FUNCTION SXF_DOC_IMAGES LIB "gmb_bsp" ALIAS "ofx_doc_images" (h AS LONG, page AS LONG, dir AS STRING) AS LONG
PUBLIC FUNCTION IMAGES(h AS LONG, dir AS STRING) AS LONG
    RETURN SXF_DOC_IMAGES(h, 0, dir)
END FUNCTION
PUBLIC FUNCTION IMAGES(h AS LONG, page AS LONG, dir AS STRING) AS LONG
    RETURN SXF_DOC_IMAGES(h, page, dir)
END FUNCTION

' RENDER(h, page [, dpi], out): dpi opzionale prima di `out` — due overload per arità
' (3 = dpi 150, 4 = dpi esplicito).
DECLARE FUNCTION SXF_DOC_RENDER LIB "gmb_bsp" ALIAS "ofx_doc_render" (h AS LONG, page AS LONG, dpi AS LONG, out AS STRING) AS LONG
PUBLIC FUNCTION RENDER(h AS LONG, page AS LONG, out AS STRING) AS LONG
    RETURN SXF_DOC_RENDER(h, page, 150, out)
END FUNCTION
PUBLIC FUNCTION RENDER(h AS LONG, page AS LONG, dpi AS LONG, out AS STRING) AS LONG
    RETURN SXF_DOC_RENDER(h, page, dpi, out)
END FUNCTION

' ── estrazione ─────────────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION EXTRACT LIB "gmb_bsp" ALIAS "ofx_doc_extract" (path AS STRING) AS STRING
PUBLIC DECLARE FUNCTION EXTRACTENGINE LIB "gmb_bsp" ALIAS "ofx_doc_extract_engine" (path AS STRING) AS STRING
