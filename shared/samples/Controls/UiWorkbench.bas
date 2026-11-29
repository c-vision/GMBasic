' ============================================================================
' UiWorkbench — banco di prova dell'interfaccia "avanzata" (2026-11).
' ============================================================================
' Mette insieme, in un programma solo, le sei capacità dello strato UI:
'
'   1. layout FLOW    PANEL/LISTBOX con STYLE "flow=grid cols=3 ..." + "group="
'   2. animazione     CONTROL SET "n", "anim", 0, "left:300:0:out"   (snap)
'   3. inspector      AI SET OPTION "ui.inspector", "1"              (overlay)
'   4. filtro daltonia AI SET OPTION "ui.color_filter", "deuteranopia"
'   5. vista testuale LISTBOX ... STYLE "mode=markdown|diff" + "text"
'   6. palette        PALETTE ADD / RUN CALL / TYPE / KEY
'
' L'esecuzione è deterministica anche senza finestra: la palette non si accende
' in headless (nessun overlay nei golden), ma i comandi `PALETTE TYPE/KEY`
' eseguono le azioni, e i valori dei controlli si leggono con CONTROL GET.
' Tutto passa da STYLE, CONTROL SET/GET e dal registro opzioni: nessun comando
' nuovo, quindi le 4 gambe (IL, PCodeVM, VM/C, C99Native) si comportano uguale.
'
' Esecuzione:  tools/sh/gmb_c99native_run.sh ../shared/samples/Controls/UiWorkbench.bas
' Atteso:
'   azioni = 4
'   grid: 5,10 17x6   (quarta cella della griglia 3 colonne)
'   anim: 30 (snap)
'   inspector: on=1 off=0
'   filtro: deuteranopia -> ()
'   1) note.add -> aggiunta voci= 1
'   2) view.diff -> diff
'   3) nessuna azione
'   doc: [Progetto Aurora] righe = 3      (il '#' non compare: è un titolo)
'   diff: 6 righe, riga 4 = [+limit = 64]
'   log: 120 righe, ultima [linea 120]
'   === fine ===
' ============================================================================
IMPORT CONTROLS
IMPORT WINDOWS
IMPORT AI WITH ALIAS

DIM doc      AS STRING
DIM voci     AS DOUBLE
DIM ultimo   AS STRING
DIM stato    AS STRING
DIM riga     AS STRING
DIM riga2    AS STRING
DIM tot      AS DOUBLE
DIM gx       AS DOUBLE
DIM gy       AS DOUBLE
DIM gw       AS DOUBLE
DIM gh       AS DOUBLE
DIM dummy    AS INTEGER
DIM i        AS DOUBLE
DIM logbuf   AS STRING

' Il runner della palette: UN solo parametro (l'id scelto), stato nei globali.
SUB OnCommand(id AS STRING)
    ultimo = id
    SELECT CASE id
        CASE "note.add"
            voci = voci + 1
            doc = doc + CHR$(10) + "- voce " + STR$(voci)
            stato = "aggiunta"
        CASE "note.clear"
            voci = 0
            doc = "# Progetto Aurora"
            stato = "azzera"
        CASE "view.diff"
            stato = "diff"
        CASE ELSE
            stato = "sconosciuta"
    END SELECT
END SUB

SUB Rect(nome AS STRING)
    CONTROL GET nome, "left"   INTO gx
    CONTROL GET nome, "top"    INTO gy
    CONTROL GET nome, "width"  INTO gw
    CONTROL GET nome, "height" INTO gh
END SUB

SUB Main()
    SCREEN 0
    voci = 0
    doc = "# Progetto Aurora"

    ' --- 0) la palette si dichiara PRIMA dei controlli che tocca: le azioni
    '        scrivono nei globali, la vista creata dopo impagina quel testo ----
    PALETTE CLEAR
    PALETTE ADD "note.add",   "Aggiungi una voce",    "Ctrl+N", "Nota"
    PALETTE ADD "note.clear", "Azzera il documento",  "Ctrl+X", "Nota"
    PALETTE ADD "view.diff",  "Mostra le differenze", "Ctrl+D", "Vista"
    PALETTE ADD "file.save",  "Salva",                "Ctrl+S", "File"
    PALETTE RUN CALL OnCommand
    PRINT "azioni = 4"

    ' --- 1) layout FLOW: una griglia 3x2 che dispone i figli da sola ---------
    LISTBOX 4, 2, 56, 16, " " INTO dummy NAME "grid" STYLE "flow=grid cols=3 gap=1 pad=1"
    BUTTON 0, 0, 8, 2, "uno"   NAME "b1" STYLE "group=grid"
    BUTTON 0, 0, 8, 2, "due"   NAME "b2" STYLE "group=grid"
    BUTTON 0, 0, 8, 2, "tre"   NAME "b3" STYLE "group=grid"
    BUTTON 0, 0, 8, 2, "quattro" NAME "b4" STYLE "group=grid"
    CALL Rect("b4")
    PRINT "grid: "; gx; ","; gy; " "; gw; "x"; gh

    ' --- 2) animazione: durata 0 = snap immediato sul target ----------------
    CONTROL SET "b1", "anim", 0, "left:30:0:out"
    CALL Rect("b1")
    PRINT "anim: "; gx; " (snap)"

    ' --- 3) inspector: overlay, non sposta i controlli ----------------------
    AI SET OPTION "ui.inspector", "1"
    PRINT "inspector: on="; AI.OPTION("ui.inspector");
    AI SET OPTION "ui.inspector", "0"
    PRINT " off="; AI.OPTION("ui.inspector")

    ' --- 4) filtro daltonia: voce del registro, "" = spento -----------------
    AI SET OPTION "ui.color_filter", "deuteranopia"
    PRINT "filtro: "; AI.OPTION("ui.color_filter");
    AI SET OPTION "ui.color_filter", ""
    PRINT " -> ("; AI.OPTION("ui.color_filter"); ")"

    ' --- 5) vista testuale: due pannelli, Markdown e diff -------------------
    LISTBOX 4, 20, 56, 12, "" NAME "doc" STYLE "mode=markdown"
    LISTBOX 62, 20, 52, 12, "" NAME "patch" STYLE "mode=diff"

    ' 1) Enter sulla prima voce (note.add): una voce in piu'
    ultimo = "" : stato = ""
    PALETTE OPEN
    PALETTE KEY 13
    PRINT "1) "; ultimo; " -> "; stato; " voci="; voci

    ' 2) filtro per categoria "vista": resta solo view.diff
    ultimo = "" : stato = ""
    PALETTE OPEN
    PALETTE TYPE "vista"
    PALETTE KEY 13
    PRINT "2) "; ultimo; " -> "; stato

    ' 3) nessun risultato: Enter non esegue nulla
    ultimo = ""
    PALETTE OPEN
    PALETTE TYPE "zip"
    PALETTE KEY 13
    IF ultimo = "" THEN PRINT "3) nessuna azione" ELSE PRINT "3) inatteso: "; ultimo

    ' la palette ha scritto in `doc`: la vista lo impagina (il '#' non compare)
    CONTROL SET "doc", "text", doc
    CONTROL GET "doc", "listcount" INTO tot
    CONTROL SET "doc", "index", 0
    CONTROL GETS "doc", "text" INTO riga
    CONTROL SET "doc", "index", 1
    CONTROL GETS "doc", "text" INTO riga2
    PRINT "doc: ["; TRIM$(riga); "] righe ="; tot
    PRINT "     riga 2  = ["; TRIM$(riga2); "]"

    ' il diff ha i marcatori: si vede quale lato e' cambiato
    CONTROL SET "patch", "text", "--- a/core.c" + CHR$(10) + "+++ b/core.c" + CHR$(10) _
                                + "@@ -1,1 +1,1 @@" + CHR$(10) + "-limit = 16" + CHR$(10) _
                                + "+limit = 64" + CHR$(10) + " int hits;" + CHR$(10)
    CONTROL GET "patch", "listcount" INTO tot
    CONTROL SET "patch", "index", 4
    CONTROL GETS "patch", "text" INTO riga
    PRINT "diff: "; tot; " righe, riga 4 = ["; TRIM$(riga); "]"

    ' lista grande virtualizzata: 120 righe senza materializzarle tutte a colonne
    FOR i = 1 TO 120
        logbuf = logbuf + "linea " + STR$(i) + CHR$(10)
    NEXT i
    LISTBOX 4, 34, 110, 6, "" NAME "log" STYLE "virtual=1"
    CONTROL SET "log", "text", logbuf
    CONTROL GET "log", "listcount" INTO tot
    PRINT "log: "; tot; " righe"

    ' ultima riga del log (tail), letta dalla vista
    CONTROL SET "log", "index", tot - 1
    CONTROL GETS "log", "text" INTO riga
    PRINT "     ultima ["; TRIM$(riga); "]"

    PRINT "=== fine ==="
END SUB