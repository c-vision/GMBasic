' FILE: Clipper/ClipperTuiAgenda.bas
' TAG: interattivo — READ attende input (in CI: GMB_TUI_SCRIPT; esempio sotto).
'
' App TUI Clipper completa (interfaccia a caratteri nel terminale, NIENTE finestra SDL):
'   - cornice TUI, form con molti controlli Clipper (@SAY/@GET/READ):
'     TextBox, masked, currency, DatePicker, ComboBox, ListBox, Spinner,
'     CheckBox (x2) e Memo;
'   - scrittura su file: tabella ISAM indicizzata su Codice + report CSV;
'   - ricerca record: ISAM SEEK/FOUND/GET su codice presente, assente e seed.
'
' Esecuzione interattiva (dalla radice del monaco, in un terminale VERO):
'   bash tools/sh/gmb_c99native_run.sh ../shared/samples/Clipper/ClipperTuiAgenda.bas
'   TAB = campo successivo, frecce SU/GIU = cambia spinner/lista/check, INVIO = conferma.
'
' Esecuzione scriptata (CI, valori predefiniti accettati con INVIO):
'   GMB_TUI_SCRIPT=$'\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r\r' \
'     bash tools/sh/gmb_c99native_run.sh ../shared/samples/Clipper/ClipperTuiAgenda.bas
'
' Output atteso (parte non TUI):
'   SCHEDA CONFERMATA ... / FILE ISAM ... / RICERCA CL-1042/26 -> TROVATO ...
'   RICERCA CL-2002/26 -> TROVATO ... / RICERCA CL-9999/99 -> NON TROVATO
'   RISULTATO: TUI_AGENDA_OK
'
' Domini: Clipper CONTROLS/ISAM/IO. Lo script compila ed esegue anche su C99Native.

IMPORT CONTROLS
IMPORT ISAM
IMPORT IO

TYPE TAgenda
    Codice AS STRING * 12
    Nome AS STRING * 30
    Reparto AS STRING * 16
    Priorita AS STRING * 10
    DataAssunzione AS STRING * 10
    Eta AS INTEGER
    Attivo AS INTEGER
    Newsletter AS INTEGER
    Saldo AS DOUBLE
    Note AS STRING * 60
END TYPE

SUB Main()
    CLS

    ' ── Cornice TUI (24 righe x 80 colonne, resa ANSI nel terminale) ────────
    @ 1, 2 SAY "╔══════════════════════════════════════════════════════════════╗"
    @ 2, 2 SAY "║     AGENDA TUI — CONTROLLI CLIPPER + FILE ISAM + RICERCA     ║"
    @ 3, 2 SAY "╚══════════════════════════════════════════════════════════════╝"

    ' ── Valori iniziali del form (modificabili dall'utente o da script) ─────
    DIM nome AS STRING
    DIM codice AS STRING
    DIM saldo AS STRING
    DIM dataAssunzione AS STRING
    DIM reparto AS STRING
    DIM priorita AS STRING
    DIM eta AS INTEGER
    DIM attivo AS INTEGER
    DIM newsletter AS INTEGER
    DIM nota AS STRING

    nome = "Mario Rossi"
    codice = "CL-1042/26"
    saldo = "2500,75"
    dataAssunzione = "15/06/2026"
    reparto = "IT"
    priorita = "Alta"
    eta = 34
    attivo = 1
    newsletter = 1
    nota = "Contatto inserito dalla TUI Clipper"

    ' ── Liste per ComboBox e ListBox ────────────────────────────────────────
    DIM reparti(3) AS STRING
    reparti(0) = "Vendite"
    reparti(1) = "IT"
    reparti(2) = "Amministrazione"
    reparti(3) = "Logistica"

    DIM prioritaList(2) AS STRING
    prioritaList(0) = "Alta"
    prioritaList(1) = "Media"
    prioritaList(2) = "Bassa"

    ' ── Form Clipper: molti tipi di controllo in un solo READ ───────────────
    @ 5, 4 SAY "Nome...............:"
    @ 5, 26 GET nome PICTURE "@!" SIZE 32 VALID LEN(TRIM(nome)) >= 3

    @ 6, 4 SAY "Codice (mascherina):"
    @ 6, 26 GET codice TYPE "masked" PICTURE "AA-9999/99" SIZE 14

    @ 7, 4 SAY "Saldo (currency)...:"
    @ 7, 26 GET saldo TYPE "currency" PICTURE "2" SIZE 12

    @ 8, 4 SAY "Data assunzione....:"
    @ 8, 26 GET dataAssunzione TYPE "DatePicker" SIZE 12

    @ 9, 4 SAY "Reparto............:"
    @ 9, 26 GET reparto TYPE "ComboBox" ITEMS reparti SIZE 18

    @ 10, 4 SAY "Priorita'..........:"
    @ 10, 26 GET priorita TYPE "ListBox" ITEMS prioritaList SIZE 14

    @ 11, 4 SAY "Eta'...............:"
    @ 11, 26 GET eta TYPE "Spinner" RANGE 18, 99 STEP 1 SIZE 8

    @ 12, 4 SAY "Stato..............:"
    @ 12, 26 GET attivo TYPE "CheckBox" CAPTION "Contatto attivo" SIZE 24

    @ 13, 4 SAY "Newsletter.........:"
    @ 13, 26 GET newsletter TYPE "CheckBox" CAPTION "Iscritto newsletter" SIZE 24

    @ 14, 4 SAY "Note...............:"
    @ 14, 26 GET nota TYPE "Memo" SIZE 48

    @ 16, 4 SAY "TAB=successivo   SU/GIU'=cambia valore   INVIO=conferma   ESC=annulla"

    READ

    ' ── Riepilogo dei valori letti dai controlli ────────────────────────────
    PRINT "== SCHEDA CONFERMATA =="
    PRINT "Nome: "; TRIM(nome)
    PRINT "Codice: "; TRIM(codice)
    PRINT "Saldo normalizzato: "; TRIM(saldo)
    PRINT "Data: "; TRIM(dataAssunzione)
    PRINT "Reparto: "; TRIM(reparto); "  Priorita': "; TRIM(priorita)
    PRINT "Eta: "; eta; "  Attivo: "; attivo; "  Newsletter: "; newsletter
    PRINT "Note: "; TRIM(nota)

    ' ── Scrittura su file ISAM indicizzato per Codice ───────────────────────
    MKDIR "work"
    ON ERROR RESUME NEXT
    KILL "work/agenda_tui.isdb"
    KILL "work/agenda_tui.idx"
    KILL "work/agenda_tui.csv"
    ON ERROR GOTO 0

    ISAM OPEN "work/agenda_tui.isdb" OF TAgenda ALIAS AG INDEXED BY Codice

    DIM nuovo AS TAgenda
    nuovo.Codice = TRIM(codice)
    nuovo.Nome = TRIM(nome)
    nuovo.Reparto = TRIM(reparto)
    nuovo.Priorita = TRIM(priorita)
    nuovo.DataAssunzione = TRIM(dataAssunzione)
    nuovo.Eta = eta
    nuovo.Attivo = attivo
    nuovo.Newsletter = newsletter
    nuovo.Saldo = VAL(saldo)
    nuovo.Note = TRIM(nota)
    ISAM APPEND AG, nuovo
    PRINT "SCRITTO su file: "; TRIM(nuovo.Codice); " — "; TRIM(nuovo.Nome)

    ' Due record seed per rendere la ricerca multi-esito.
    DIM seed AS TAgenda
    seed.Codice = "CL-2002/26"
    seed.Nome = "Lucia Bianchi"
    seed.Reparto = "Vendite"
    seed.Priorita = "Media"
    seed.DataAssunzione = "10/01/2025"
    seed.Eta = 29
    seed.Attivo = 1
    seed.Newsletter = 0
    seed.Saldo = 1800.00
    seed.Note = "Seed commerciale"
    ISAM APPEND AG, seed

    seed.Codice = "CL-3003/26"
    seed.Nome = "Marco Verdi"
    seed.Reparto = "Logistica"
    seed.Priorita = "Bassa"
    seed.DataAssunzione = "03/09/2023"
    seed.Eta = 41
    seed.Attivo = 0
    seed.Newsletter = 1
    seed.Saldo = 2100.50
    seed.Note = "Seed magazzino"
    ISAM APPEND AG, seed

    PRINT "FILE ISAM: work/agenda_tui.isdb — record totali: "; ISAM.LASTREC()

    ' ── Report CSV di tutti i record inseriti ───────────────────────────────
    OPEN "work/agenda_tui.csv" FOR OUTPUT AS #1
    PRINT #1, "Codice;Nome;Reparto;Priorita;Eta;Attivo;Saldo"
    PRINT #1, TRIM(nuovo.Codice); ";"; TRIM(nuovo.Nome); ";"; TRIM(nuovo.Reparto); ";"; TRIM(nuovo.Priorita); ";"; nuovo.Eta; ";"; nuovo.Attivo; ";"; nuovo.Saldo
    PRINT #1, "CL-2002/26;Lucia Bianchi;Vendite;Media;29;1;1800"
    PRINT #1, "CL-3003/26;Marco Verdi;Logistica;Bassa;41;0;2100.5"
    CLOSE #1
    PRINT "REPORT CSV: work/agenda_tui.csv"

    ' ── Ricerca record su indice ISAM (presente / seed / assente) ───────────
    DIM trovato AS TAgenda

    ISAM SEEK AG, TRIM(codice)
    IF ISAM.FOUND() THEN
        ISAM GET AG, trovato
        PRINT "RICERCA "; TRIM(codice); " -> TROVATO: "; TRIM(trovato.Nome); " ("; TRIM(trovato.Reparto); ", eta "; trovato.Eta; ", saldo "; trovato.Saldo; ")"
    ELSE
        PRINT "RICERCA "; TRIM(codice); " -> NON TROVATO"
    END IF

    ISAM SEEK AG, "CL-2002/26"
    IF ISAM.FOUND() THEN
        ISAM GET AG, trovato
        PRINT "RICERCA CL-2002/26 -> TROVATO: "; TRIM(trovato.Nome); " ("; TRIM(trovato.Reparto); ")"
    ELSE
        PRINT "RICERCA CL-2002/26 -> NON TROVATO"
    END IF

    ISAM SEEK AG, "CL-9999/99"
    IF ISAM.FOUND() THEN
        PRINT "RICERCA CL-9999/99 -> TROVATO (inatteso)"
    ELSE
        PRINT "RICERCA CL-9999/99 -> NON TROVATO"
    END IF

    ISAM GO AG, TOP
    PRINT "NAVIGAZIONE: TOP BOF="; ISAM.BOF(); " EOF="; ISAM.EOF()
    ISAM GO AG, BOTTOM
    PRINT "NAVIGAZIONE: BOTTOM BOF="; ISAM.BOF(); " EOF="; ISAM.EOF()

    ISAM CLOSE AG
    PRINT "RISULTATO: TUI_AGENDA_OK"
END SUB
