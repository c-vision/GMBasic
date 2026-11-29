' ============================================================================
' UiChangelog — un lettore di changelog dove la palette filtra e la vista impagina
' ============================================================================
' Mostra come si compongono le due capacità dello strato UI:
'
'   palette (PALETTE ADD/TYPE/KEY)  ->  cambia lo stato (filtro, versione scelta)
'   vista testuale (mode=markdown)  ->  impagina ciò che lo stato produce
'
' Il documento è un changelog Markdown costruito da un template: le azioni della
' palette scelgono la SEZIONE da mostrare. La palette è dichiarata PRIMA dei
' controlli che modifica, così la vista creata dopo ne impagina il testo.
'
' Deterministico senza finestra (la palette non si accende in headless, ma
' PALETTE TYPE/KEY eseguono le azioni): l'output è lo stesso sulle 4 gambe.
'
' Esecuzione:  tools/sh/gmb_c99native_run.sh ../shared/samples/Controls/UiChangelog.bas
' Atteso:
'   sezione = tutte, righe = 11
'   1) doc.show-ui -> ui, righe = 8
'   2) doc.show-core -> core
'   3) nessun risultato (zz) -> resta core
'   4) filtro per scorciatoia ctrl+u -> ui
'   === fine ===
' ============================================================================
IMPORT CONTROLS

DIM sezione  AS STRING
DIM testo    AS STRING
DIM ultimo   AS STRING
DIM riga     AS STRING
DIM tot      AS DOUBLE
DIM idx      AS DOUBLE

' Costruisce il Markdown della sezione scelta (o di tutte).
SUB Ridisegna()
    testo = "# Changelog" + CHR$(10) + CHR$(10)
    IF sezione = "ui" OR sezione = "tutte" THEN
        testo = testo + "## Interfaccia" + CHR$(10) _
              + "- palette dei comandi (Ctrl+K)" + CHR$(10) _
              + "- vista testuale Markdown/diff" + CHR$(10)
        IF sezione = "ui" THEN testo = testo + CHR$(10) + "> solo la sezione UI"
    END IF
    IF sezione = "core" OR sezione = "tutte" THEN
        testo = testo + "## Motore" + CHR$(10) _
              + "- GPM: park-based, nessun thread esterno" + CHR$(10) _
              + "- runtime condiviso fra le gambe" + CHR$(10)
        IF sezione = "core" THEN testo = testo + CHR$(10) + "> solo la sezione motore"
    END IF
    CONTROL SET "log", "text", testo
    CONTROL GET "log", "listcount" INTO tot
END SUB

' Il runner: un solo parametro (l'id), lo stato vive nei globali.
SUB OnCommand(id AS STRING)
    ultimo = id
    SELECT CASE id
        CASE "doc.show-ui"
            sezione = "ui"
        CASE "doc.show-core"
            sezione = "core"
        CASE "doc.show-all"
            sezione = "tutte"
        CASE ELSE
            sezione = "tutte"
    END SELECT
    idx = 0
    CALL Ridisegna()
END SUB

SUB Main()
    SCREEN 0
    sezione = "tutte"

    ' 1) registro PRIMA del controllo che tocca
    PALETTE CLEAR
    PALETTE ADD "doc.show-all",  "Mostra tutto il changelog", "Ctrl+A", "Vista"
    PALETTE ADD "doc.show-ui",   "Sezione Interfaccia",       "Ctrl+U", "Vista"
    PALETTE ADD "doc.show-core", "Sezione Motore",            "Ctrl+M", "Vista"
    PALETTE RUN CALL OnCommand

    LISTBOX 2, 2, 76, 20, "" NAME "log" STYLE "mode=markdown"
    CALL Ridisegna()
    PRINT "sezione = "; sezione; ", righe ="; tot

    ' 2) Enter sulla seconda voce dell'elenco: freccia giu' poi Enter
    ultimo = ""
    PALETTE OPEN
    PALETTE KEY 6658              ' 0x1A02 = freccia giu' -> doc.show-ui
    PALETTE KEY 13                ' Enter = esegue
    PRINT "1) "; ultimo; " -> "; sezione
    CONTROL GET "log", "listcount" INTO tot
    PRINT "   righe ="; tot

    ' 3) filtro per scorciatoia: resta solo la voce che la contiene
    ultimo = ""
    PALETTE OPEN
    PALETTE TYPE "ctrl+m"
    PALETTE KEY 13
    PRINT "2) "; ultimo; " -> "; sezione

    ' 4) query senza risultati: Enter non esegue nulla, la sezione resta
    ultimo = ""
    PALETTE OPEN
    PALETTE TYPE "zz"
    PALETTE KEY 13
    IF ultimo = "" THEN PRINT "3) nessun risultato (zz)" ELSE PRINT "3) inatteso: "; ultimo
    PRINT "   resta "; sezione

    ' 5) ancora per scorciatoia: torna su "interfaccia"
    ultimo = ""
    PALETTE OPEN
    PALETTE TYPE "ctrl+u"
    PALETTE KEY 13
    PRINT "4) filtro per scorciatoia ctrl+u -> "; sezione

    PRINT "=== fine ==="
END SUB