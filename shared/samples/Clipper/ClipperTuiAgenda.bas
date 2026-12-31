' FILE: Clipper/ClipperTuiAgenda.bas
' TAG: interattivo — READ attende input (in CI: GMB_TUI_SCRIPT; esempio sotto).
'
' App TUI Clipper completa (interfaccia a caratteri nel terminale, NIENTE finestra SDL):
'   - schermata TBROWSE / elenco record ISAM in tabella, con ListBox di selezione:
'     frecce SU/GIU' scelgono la riga, INVIO la apre direttamente in modifica;
'   - voce [CERCA...] nella ListBox per filtrare per codice o nome (INVIO applica,
'     campo vuoto = tutti); voci [PAGINA SUCCESSIVA]/[PAGINA PRECEDENTE],
'     [NUOVO RECORD] e [ESCI] selezionabili con SU/GIU' + INVIO;
'   - form Clipper con molti controlli (@SAY/@GET/READ): TextBox, masked, currency,
'     DatePicker, ComboBox, ListBox, Spinner, CheckBox (x2) e Memo;
'   - scrittura su file: tabella ISAM indicizzata su Codice + report CSV aggiornato;
'   - modifica record con ISAM PUT (e inserimento nuovo con ISAM APPEND);
'   - tutta la navigazione (TAB, Shift+TAB, frecce, conferma) è automatica nel READ.
'
' Esecuzione interattiva (dalla radice del monaco, in un terminale VERO):
'   bash tools/sh/gmb_c99native_run.sh ../shared/samples/Clipper/ClipperTuiAgenda.bas
'
' Nella schermata elenco (unico campo = ListBox):
'   - SU/GIU' cambiare la riga selezionata; INVIO apre la riga in modifica e
'     alla fine del form si torna alla TBROWSE aggiornata;
'   - seleziona [CERCA...] e premi INVIO per aprire il form di ricerca;
'   - [NUOVO RECORD] apre il form vuoto; [ESCI] termina il programma.
'
' Domini: Clipper CONTROLS/ISAM/IO/STRINGS. Lo script compila ed esegue su C99Native.

IMPORT CONTROLS
IMPORT ISAM
IMPORT IO
IMPORT STRINGS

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
    MKDIR "work"
    ON ERROR RESUME NEXT
    KILL "work/agenda_tui.isdb"
    KILL "work/agenda_tui.idx"
    KILL "work/agenda_tui.csv"
    ON ERROR GOTO 0

    ISAM OPEN "work/agenda_tui.isdb" OF TAgenda ALIAS AG INDEXED BY Codice

    ' ── Tre record iniziali (per mostrare subito elenco, ricerca e modifica) ─
    DIM seed AS TAgenda
    seed.Codice = "CL-1042/26"
    seed.Nome = "Mario Rossi"
    seed.Reparto = "IT"
    seed.Priorita = "Alta"
    seed.DataAssunzione = "15/06/2026"
    seed.Eta = 34
    seed.Attivo = 1
    seed.Newsletter = 1
    seed.Saldo = 2500.75
    seed.Note = "Contatto inserito dalla TUI Clipper"
    ISAM APPEND AG, seed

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

    ' ── Liste per i controlli del form di modifica/nuovo ────────────────────
    DIM reparti(3) AS STRING
    reparti(0) = "Vendite"
    reparti(1) = "IT"
    reparti(2) = "Amministrazione"
    reparti(3) = "Logistica"

    DIM prioritaList(2) AS STRING
    prioritaList(0) = "Alta"
    prioritaList(1) = "Media"
    prioritaList(2) = "Bassa"

    ' ── Stato dell'applicazione ─────────────────────────────────────────────
    DIM filtro AS STRING
    DIM ricerca AS STRING
    DIM rigaSel AS STRING
    DIM scelta AS STRING
    DIM messaggio AS STRING
    DIM modo AS STRING
    DIM codiceOriginale AS STRING
    DIM curr AS TAgenda
    DIM nuovo AS TAgenda
    DIM ridEtichette(7) AS STRING
    DIM pagina AS INTEGER
    DIM pagine AS INTEGER
    DIM totale AS INTEGER
    DIM visibili AS INTEGER
    DIM indice AS INTEGER
    DIM riga AS INTEGER
    DIM matchOk AS INTEGER
    DIM target AS INTEGER
    DIM visto AS INTEGER
    DIM trovato AS INTEGER
    DIM uscita AS INTEGER
    DIM esporta AS INTEGER
    DIM nItems AS INTEGER
    DIM idxEt AS INTEGER
    DIM sceltaIdx AS INTEGER
    DIM k AS INTEGER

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

    filtro = ""
    ricerca = ""
    rigaSel = ""
    messaggio = "Seleziona una riga con SU/GIU' e premi INVIO per aprirla in modifica."
    modo = ""
    pagina = 1
    uscita = 0
    esporta = 1

    DO WHILE uscita = 0
        ' ── Export CSV aggiornato dopo ogni modifica/inserimento ────────────
        IF esporta = 1 THEN
            OPEN "work/agenda_tui.csv" FOR OUTPUT AS #1
            PRINT #1, "Codice;Nome;Reparto;Priorita;Eta;Attivo;Saldo"
            ISAM GO AG, TOP
            DO WHILE NOT ISAM.EOF()
                ISAM GET AG, curr
                PRINT #1, TRIM(curr.Codice); ";"; TRIM(curr.Nome); ";"; TRIM(curr.Reparto); ";"; TRIM(curr.Priorita); ";"; curr.Eta; ";"; curr.Attivo; ";"; curr.Saldo
                ISAM SKIP AG, 1
            LOOP
            CLOSE #1
            esporta = 0
        END IF

        ' ── Schermata TBROWSE / ELENCO ──────────────────────────────────────
        @ 1, 2 SAY "╔══════════════════════════════════════════════════════════════╗"
        @ 2, 2 SAY "║" + PADC(" AGENDA TUI - TBROWSE / RICERCA / MODIFICA RECORD ", 62) + "║"
        @ 3, 2 SAY "╚══════════════════════════════════════════════════════════════╝"

        @ 5, 2 SAY " #  CODICE        NOME                      REPARTO      ETA    SALDO"
        @ 6, 2 SAY "--------------------------------------------------------------------"

        ' Primo giro: conta i record che corrispondono al filtro.
        totale = 0
        ISAM GO AG, TOP
        DO WHILE NOT ISAM.EOF()
            ISAM GET AG, curr
            matchOk = 1
            IF LEN(filtro) > 0 THEN
                matchOk = 0
                IF INSTR(UPPER(TRIM(curr.Codice)), filtro) > 0 THEN matchOk = 1
                IF INSTR(UPPER(TRIM(curr.Nome)), filtro) > 0 THEN matchOk = 1
            END IF
            IF matchOk = 1 THEN totale = totale + 1
            ISAM SKIP AG, 1
        LOOP

        pagine = INT((totale + 7) / 8)
        IF pagine < 1 THEN pagine = 1
        IF pagina > pagine THEN pagina = pagine
        IF pagina < 1 THEN pagina = 1

        ' Secondo giro: disegna la pagina corrente (fino a 8 righe) e prepara
        ' le voci della ListBox di selezione.
        visibili = 0
        indice = 0
        ISAM GO AG, TOP
        DO WHILE NOT ISAM.EOF()
            ISAM GET AG, curr
            matchOk = 1
            IF LEN(filtro) > 0 THEN
                matchOk = 0
                IF INSTR(UPPER(TRIM(curr.Codice)), filtro) > 0 THEN matchOk = 1
                IF INSTR(UPPER(TRIM(curr.Nome)), filtro) > 0 THEN matchOk = 1
            END IF
            IF matchOk = 1 THEN
                indice = indice + 1
                IF indice > (pagina - 1) * 8 AND indice <= pagina * 8 THEN
                    riga = 6 + (indice - (pagina - 1) * 8)
                    @ riga, 2 SAY PADL(TRIM$(STR$(indice)), 2) + "  " + PADR(TRIM(curr.Codice), 12) + "  " + PADR(TRIM(curr.Nome), 24) + "  " + PADR(TRIM(curr.Reparto), 11) + "  " + PADL(TRIM$(STR$(curr.Eta)), 4) + "  " + PADL(TRIM$(STR$(curr.Saldo)), 9)
                    ridEtichette(visibili) = PADL(TRIM$(STR$(indice)), 2) + "  " + PADR(TRIM(curr.Codice), 12) + "  " + PADR(TRIM(curr.Nome), 24)
                    visibili = visibili + 1
                END IF
            END IF
            ISAM SKIP AG, 1
        LOOP

        IF visibili = 0 THEN
            @ 8, 4 SAY "(nessun record corrispondente al filtro)"
        END IF

        ' Voci selezionabili nella ListBox: righe della pagina + azioni.
        nItems = visibili + 1
        IF pagina < pagine THEN nItems = nItems + 1
        IF pagina > 1 THEN nItems = nItems + 1
        nItems = nItems + 2
        DIM etichette(nItems - 1) AS STRING
        FOR k = 0 TO visibili - 1
            etichette(k) = ridEtichette(k)
        NEXT k
        idxEt = visibili
        etichette(idxEt) = "[CERCA...]"
        idxEt = idxEt + 1
        IF pagina < pagine THEN
            etichette(idxEt) = "[PAGINA SUCCESSIVA]"
            idxEt = idxEt + 1
        END IF
        IF pagina > 1 THEN
            etichette(idxEt) = "[PAGINA PRECEDENTE]"
            idxEt = idxEt + 1
        END IF
        etichette(idxEt) = "[NUOVO RECORD]"
        idxEt = idxEt + 1
        etichette(idxEt) = "[ESCI]"

        @ 15, 2 SAY "Record " + TRIM$(STR$(totale)) + " - pagina " + TRIM$(STR$(pagina)) + "/" + TRIM$(STR$(pagine)) + " (8 per pagina)"
        @ 16, 2 SAY LEFT$(messaggio, 76)

        @ 18, 2 SAY "Seleziona record (SU/GIU' per scorrere, INVIO per aprire):"
        @ 19, 2 GET rigaSel TYPE "ListBox" ITEMS etichette SIZE 76

        @ 21, 2 SAY "SU/GIU'=riga  INVIO=apri in modifica  [CERCA...]=filtro  [ESCI]=esci"
        READ

        scelta = TRIM(rigaSel)
        IF scelta = "[ESCI]" THEN
            uscita = 1
        ELSEIF scelta = "[CERCA...]" THEN
            ricerca = filtro
            @ 1, 2 SAY "╔══════════════════════════════════════════════════════════════╗"
            @ 2, 2 SAY "║" + PADC(" AGENDA TUI - RICERCA RECORD ", 62) + "║"
            @ 3, 2 SAY "╚══════════════════════════════════════════════════════════════╝"
            @ 6, 4 SAY "Cerca per codice o nome (vuoto = mostra tutti):"
            @ 8, 4 GET ricerca SIZE 40
            @ 10, 4 SAY "INVIO=applica filtro   ESC=annulla"
            READ
            filtro = UPPER(TRIM(ricerca))
            pagina = 1
            rigaSel = ""
            messaggio = "Filtro applicato: [" + filtro + "]"
        ELSEIF scelta = "[NUOVO RECORD]" THEN
            modo = "N"
            messaggio = "Nuovo record"
        ELSEIF scelta = "[PAGINA SUCCESSIVA]" THEN
            IF pagina < pagine THEN pagina = pagina + 1
            rigaSel = ""
            messaggio = "Pagina successiva"
        ELSEIF scelta = "[PAGINA PRECEDENTE]" THEN
            IF pagina > 1 THEN pagina = pagina - 1
            rigaSel = ""
            messaggio = "Pagina precedente"
        ELSE
            sceltaIdx = -1
            FOR k = 0 TO visibili - 1
                IF TRIM(ridEtichette(k)) = scelta THEN sceltaIdx = k
            NEXT k
            IF sceltaIdx >= 0 THEN
                target = (pagina - 1) * 8 + sceltaIdx + 1
                trovato = 0
                visto = 0
                ISAM GO AG, TOP
                DO WHILE NOT ISAM.EOF() AND trovato = 0
                    ISAM GET AG, curr
                    matchOk = 1
                    IF LEN(filtro) > 0 THEN
                        matchOk = 0
                        IF INSTR(UPPER(TRIM(curr.Codice)), filtro) > 0 THEN matchOk = 1
                        IF INSTR(UPPER(TRIM(curr.Nome)), filtro) > 0 THEN matchOk = 1
                    END IF
                    IF matchOk = 1 THEN
                        visto = visto + 1
                        IF visto = target THEN trovato = 1
                    END IF
                    IF trovato = 0 THEN ISAM SKIP AG, 1
                LOOP
                IF trovato = 1 THEN
                    modo = "M"
                    codiceOriginale = TRIM(curr.Codice)
                    nome = TRIM(curr.Nome)
                    codice = TRIM(curr.Codice)
                    saldo = TRIM$(STR$(curr.Saldo))
                    dataAssunzione = TRIM(curr.DataAssunzione)
                    reparto = TRIM(curr.Reparto)
                    priorita = TRIM(curr.Priorita)
                    eta = curr.Eta
                    attivo = curr.Attivo
                    newsletter = curr.Newsletter
                    nota = TRIM(curr.Note)
                    messaggio = "Modifica record " + codiceOriginale
                ELSE
                    messaggio = "Record non trovato"
                END IF
            ELSE
                messaggio = "Seleziona una riga valida"
            END IF
        END IF

        ' ── Form Clipper di inserimento/modifica ────────────────────────────
        IF modo = "N" OR modo = "M" THEN
            IF modo = "N" THEN
                nome = ""
                codice = "CL-" + PADL(TRIM$(STR$(ISAM.LASTREC() + 1)), 4, "0") + "/26"
                saldo = "0,00"
                dataAssunzione = "31/12/2026"
                reparto = "IT"
                priorita = "Alta"
                eta = 30
                attivo = 1
                newsletter = 0
                nota = ""
            END IF

            @ 1, 2 SAY "╔══════════════════════════════════════════════════════════════╗"
            IF modo = "M" THEN
                @ 2, 2 SAY "║" + PADC(" AGENDA TUI - MODIFICA RECORD ", 62) + "║"
            ELSE
                @ 2, 2 SAY "║" + PADC(" AGENDA TUI - NUOVO RECORD ", 62) + "║"
            END IF
            @ 3, 2 SAY "╚══════════════════════════════════════════════════════════════╝"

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

            @ 16, 4 SAY "TAB/SU/GIU'=naviga   INVIO=conferma e salva   ESC=annulla"
            READ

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

            IF modo = "N" THEN
                ISAM APPEND AG, nuovo
                messaggio = "Nuovo record salvato: " + TRIM(nuovo.Codice)
            ELSE
                ISAM SEEK AG, codiceOriginale
                IF ISAM.FOUND() THEN
                    ISAM PUT AG, nuovo
                    messaggio = "Record modificato: " + TRIM(nuovo.Codice)
                ELSE
                    messaggio = "Record originale non trovato: " + codiceOriginale
                END IF
            END IF

            esporta = 1
            modo = ""
            rigaSel = ""
        END IF
    LOOP

    ISAM CLOSE AG
    PRINT "RISULTATO: TUI_AGENDA_OK"
    PRINT "FILE ISAM: work/agenda_tui.isdb"
    PRINT "REPORT CSV: work/agenda_tui.csv"
END SUB
