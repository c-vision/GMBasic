' convert.inc — namespace CONVERT: conversione documentale e Markdown AST via FFI.
'
' PERCHÉ. Tutto il namespace vive in C: la conversione file → md/html/text, l'API a
' handle dei PDF e l'estrazione in `native/gmb_doc_c` (`gmb_doc.h`), il Markdown AST
' in `native/gmb_runtime_c/src/gmb_md.c` (`gmb_md.h`). Erano builtin: IL/PCode
' passavano da `IlRuntime.Doc*`/`NativeDocPdf`/`ConversionLazy`/`MdSupport`, VM/C e
' C99Native dal C. Ora sono un modulo FFI con UNA sola implementazione per le 4 gambe
' (§0bis).
'
' DOVE VIVE. `libgmb_bsp` (linka `gmb_vm`, che include `gmb_doc` e il runtime
' condiviso): adattatori `ofx_doc_*` in `native/gmb_vm_c/gmb_doc_ffi.c` e
' `ofx_md_*` in `native/gmb_vm_c/gmb_md_ffi.c`.
'
' I comandi `CONVERT … TO …`, `CONVBAT`, `WEB2MD`, `CONVERT EXTRACT TO`,
' `CONVERT RENDER TO` restano builtin ma passano dallo stesso motore C.
'
' Uso: IMPORT CONVERT

' JSON.PARSE è usato dai wrapper per ricostruire il valore dal testo JSON. L'IMPORT
' rende caricato il namespace JSON: senza, una chiamata qualificata `JSON.PARSE` dentro
' il namespace CONVERT (che dichiara una funzione `PARSE`) non trova il builtin e il
' linker la lega alla funzione utente PARSE → ricorsione infinita.
IMPORT JSON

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

' ═══════════════════════════════════════════════════════════════════════════
' Markdown AST — motore C unico (`gmb_md.c`), ponte JSON testuale.
' Il BASIC serializza il doc con JSON.STRINGIFY e ricostruisce i risultati con
' JSON.PARSE: l'ABI FFI non trasporta `gmb_val_t`, il VALORE (dict/list AST)
' resta identico su tutte e 4 le gambe.
' ═══════════════════════════════════════════════════════════════════════════

PUBLIC DECLARE FUNCTION SXF_MD_PARSE LIB "gmb_bsp" ALIAS "ofx_md_parse" (text AS STRING) AS STRING
PUBLIC FUNCTION PARSE(text AS STRING) AS JSON
    RETURN JSON.PARSE(SXF_MD_PARSE(text))
END FUNCTION

PUBLIC DECLARE FUNCTION SXF_MD_HEADINGS LIB "gmb_bsp" ALIAS "ofx_md_headings" (docJson AS STRING, level AS LONG) AS STRING
PUBLIC FUNCTION HEADINGS(doc AS JSON, OPTIONAL level AS LONG = 0) AS JSON
    RETURN JSON.PARSE(SXF_MD_HEADINGS(JSON.STRINGIFY(doc), level))
END FUNCTION

PUBLIC DECLARE FUNCTION SXF_MD_LINKS LIB "gmb_bsp" ALIAS "ofx_md_links" (docJson AS STRING) AS STRING
PUBLIC FUNCTION LINKS(doc AS JSON) AS JSON
    RETURN JSON.PARSE(SXF_MD_LINKS(JSON.STRINGIFY(doc)))
END FUNCTION

PUBLIC DECLARE FUNCTION SXF_MD_IMAGES LIB "gmb_bsp" ALIAS "ofx_md_images" (docJson AS STRING) AS STRING
PUBLIC FUNCTION MDIMAGES(doc AS JSON) AS JSON
    RETURN JSON.PARSE(SXF_MD_IMAGES(JSON.STRINGIFY(doc)))
END FUNCTION

PUBLIC DECLARE FUNCTION SXF_MD_TABLES LIB "gmb_bsp" ALIAS "ofx_md_tables" (docJson AS STRING) AS STRING
PUBLIC FUNCTION TABLES(doc AS JSON) AS JSON
    RETURN JSON.PARSE(SXF_MD_TABLES(JSON.STRINGIFY(doc)))
END FUNCTION

PUBLIC DECLARE FUNCTION SXF_MD_CODEBLOCKS LIB "gmb_bsp" ALIAS "ofx_md_codeblocks" (docJson AS STRING) AS STRING
PUBLIC FUNCTION CODEBLOCKS(doc AS JSON) AS JSON
    RETURN JSON.PARSE(SXF_MD_CODEBLOCKS(JSON.STRINGIFY(doc)))
END FUNCTION

PUBLIC DECLARE FUNCTION SXF_MD_QUERY LIB "gmb_bsp" ALIAS "ofx_md_query" (docJson AS STRING, selector AS STRING) AS STRING
PUBLIC FUNCTION QUERY(doc AS JSON, selector AS STRING) AS JSON
    RETURN JSON.PARSE(SXF_MD_QUERY(JSON.STRINGIFY(doc), selector))
END FUNCTION

DECLARE FUNCTION SXF_MD_TREE LIB "gmb_bsp" ALIAS "ofx_md_tree" (docJson AS STRING) AS STRING
PUBLIC FUNCTION TREE(doc AS JSON) AS STRING
    RETURN SXF_MD_TREE(JSON.STRINGIFY(doc))
END FUNCTION

DECLARE FUNCTION SXF_MD_HTML LIB "gmb_bsp" ALIAS "ofx_md_to_html" (docJson AS STRING) AS STRING
PUBLIC FUNCTION RENDERHTML(doc AS JSON) AS STRING
    RETURN SXF_MD_HTML(JSON.STRINGIFY(doc))
END FUNCTION

DECLARE FUNCTION SXF_MD_TEXT LIB "gmb_bsp" ALIAS "ofx_md_to_text" (docJson AS STRING) AS STRING
PUBLIC FUNCTION RENDERTEXT(doc AS JSON) AS STRING
    RETURN SXF_MD_TEXT(JSON.STRINGIFY(doc))
END FUNCTION

DECLARE FUNCTION SXF_MD_FORMAT LIB "gmb_bsp" ALIAS "ofx_md_format" (docJson AS STRING) AS STRING
PUBLIC FUNCTION FORMAT(doc AS JSON) AS STRING
    RETURN SXF_MD_FORMAT(JSON.STRINGIFY(doc))
END FUNCTION

PUBLIC DECLARE FUNCTION VALIDATE LIB "gmb_bsp" ALIAS "ofx_md_validate" (text AS STRING) AS STRING
PUBLIC DECLARE FUNCTION STRIP LIB "gmb_bsp" ALIAS "ofx_md_strip" (text AS STRING) AS STRING
