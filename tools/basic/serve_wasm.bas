' FILE: tools/basic/serve_wasm.bas
' =================================================================================================
'   serve_wasm — serve la pagina wasm (tools/sh/wasm_browser) + il modulo .wasm col server HTTP
'                INTEGRATO di GMBASIC. Sostituisce `tools/sh/wasm_browser/serve.mjs` (Node).
' =================================================================================================
' USO
'   bash tools/sh/gmb_c99native_run.sh ../tools/basic/serve_wasm.bas   ' compila -> bin/serve_wasm
'   tools/basic/bin/serve_wasm <dir> [porta] [file.wasm]
'
'   <dir>       cartella che contiene index.html, worker.mjs, canvas.mjs, vfs.mjs, wasi_min.mjs,
'               audio.mjs e il modulo prodotto da `wasm_test_boot.sh` (default del modulo: prog.wasm)
'   [porta]     default 8811
'   [file.wasm] default prog.wasm (il nome che `wasm_test_boot.sh` scrive nella workdir)
'
' Aprire:  http://127.0.0.1:<porta>/?wasm=<file.wasm>
'
' PERCHÉ NON `HTTP STATIC` (due limiti reali del server statico):
'   1) `HTTP STATIC "/", dir` non ha il fallback index.html su "/" -> GET / darebbe 404;
'   2) i moduli ES (.mjs) devono arrivare con un MIME JavaScript: la tabella MIME condivisa
'      (gmb_http_guess_content_type, parità col reference C#) mappa solo .js e per .mjs
'      risponde application/octet-stream -> il browser RIFIUTA il module script.
'   Qui il Content-Type lo decide il programma e il path "/" serve index.html.
'
' PERCHÉ COOP/COEP: senza `Cross-Origin-Opener-Policy: same-origin` +
'   `Cross-Origin-Embedder-Policy: require-corp` la pagina NON è cross-origin isolated, quindi
'   `SharedArrayBuffer` non esiste e il profilo canvas perde tastiera/mouse (il rendering
'   funziona lo stesso). Sono gli stessi due header che aggiungeva serve.mjs.
'
' NOTA 4 GAMBE: le route sono esplicite (una per file) apposta. La wildcard `HTTP ROUTE "GET", "*"`
'   è un catch-all solo nelle gambe C (VM/C e C99Native): nel router gestito (IL/PCode) "*" è un
'   path letterale. Con le route esplicite la ricetta vale su tutte e quattro le gambe.
' =================================================================================================
IMPORT HTTP

GLOBAL g_dir AS STRING = "."
GLOBAL g_wasm AS STRING = "prog.wasm"
GLOBAL g_port AS LONG = 8811
GLOBAL g_run AS LONG = 1

SUB Main
    DIM n AS LONG = COMMANDCOUNT()
    IF n >= 1 AND LEN(COMMAND$(1)) > 0 THEN g_dir = COMMAND$(1)
    IF n >= 2 AND LEN(COMMAND$(2)) > 0 THEN g_port = VAL(COMMAND$(2))
    IF n >= 3 AND LEN(COMMAND$(3)) > 0 THEN g_wasm = COMMAND$(3)

    DIM cfg AS HTTPCONFIG = NEW HTTPCONFIG
    cfg.Port = g_port
    cfg.RateLimitRequestsPerMinute = 0     ' una pagina = 6 file; nessun limite per i reload
    HTTP CONFIG cfg

    ' Un handler per ogni file della pagina: "/" -> index.html (§ nota sopra).
    HTTP ROUTE "GET", "/", PageRoute()
    HTTP ROUTE "GET", "/index.html", PageRoute()
    HTTP ROUTE "GET", "/worker.mjs", PageRoute()
    HTTP ROUTE "GET", "/canvas.mjs", PageRoute()
    HTTP ROUTE "GET", "/vfs.mjs", PageRoute()
    HTTP ROUTE "GET", "/wasi_min.mjs", PageRoute()
    HTTP ROUTE "GET", "/audio.mjs", PageRoute()       ' F12 passo D: audio sul canvas
    HTTP ROUTE "GET", "/" + g_wasm, PageRoute()
    HTTP ROUTE "GET", "/__quit", QuitRoute()

    HTTP SERVER g_port
    PRINT "serve_wasm: "; g_dir
    PRINT "apri       : http://127.0.0.1:"; g_port; "/?wasm="; g_wasm
    PRINT "stop       : http://127.0.0.1:"; g_port; "/__quit"

    WHILE g_run = 1
        SLEEP 200
    WEND
    HTTP SERVER STOP
    PRINT "serve_wasm: fermato"
END SUB

' Content-Type per estensione. Non si usa la tabella condivisa perché le gambe C e il reference
' gestito mappano .js ma non .mjs/.wasm (vedi §PERCHÉ NON HTTP STATIC).
FUNCTION PageType$(p AS STRING) AS STRING
    DIM low AS STRING = LCASE$(p)
    IF RIGHT$(low, 5) = ".html" OR RIGHT$(low, 4) = ".htm" THEN RETURN "text/html; charset=utf-8"
    IF RIGHT$(low, 3) = ".js" OR RIGHT$(low, 4) = ".mjs" THEN RETURN "application/javascript"
    IF RIGHT$(low, 3) = ".css" THEN RETURN "text/css; charset=utf-8"
    IF RIGHT$(low, 5) = ".wasm" THEN RETURN "application/wasm"
    IF RIGHT$(low, 4) = ".png" THEN RETURN "image/png"
    RETURN "application/octet-stream"
END FUNCTION

SUB PageRoute(req AS HTTPREQUEST, res AS HTTPRESPONSE)
    DIM p AS STRING = req.Path
    IF INSTR(p, "..") > 0 THEN
        res.SetStatus(403)
        res.Send("forbidden")
        RETURN
    END IF
    IF p = "/" THEN p = "/index.html"

    res.SetHeader("Cross-Origin-Opener-Policy", "same-origin")
    res.SetHeader("Cross-Origin-Embedder-Policy", "require-corp")
    res.SetHeader("Cache-Control", "no-store")
    res.SendFile(g_dir + p, PageType$(p))
END SUB

SUB QuitRoute(req AS HTTPREQUEST, res AS HTTPRESPONSE)
    g_run = 0
    res.Send("bye")
END SUB
