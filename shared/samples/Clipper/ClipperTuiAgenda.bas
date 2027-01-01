' FILE: Clipper/ClipperTuiAgenda.bas
' TAG: interattivo — READ attende input (in CI: GMB_TUI_SCRIPT; esempio sotto).
'
' App TUI Clipper completa (interfaccia a caratteri nel terminale, NIENTE finestra SDL):
'   - TBROWSE: ogni colonna dell'header mostra ▲▼ per l'ordinamento; SU/GIU' spostano
'     la selezione sulla riga e INVIO apre subito il record in modifica;
'   - SINISTRA/DESTRA e PgUp/PgDn cambiano pagina quando la lista ha il fuoco
'     (nessun editing attivo); SPAZIO (o F5) ordina la colonna corrente, click
'     sull'header ordina direttamente la colonna cliccata;
'   - S (o F3, /) apre/chiude la RIGA FILTRO sotto l'header: un campo editabile per
'     colonna (Codice, Nome, Reparto, Eta', Saldo), INVIO conferma e filtra (AND);
'   - paginazione (5 righe per pagina) e voci [NUOVO RECORD] / [ESCI] nella lista;
'   - form Clipper con molti controlli (@SAY/@GET/READ): TextBox, masked, currency,
'     DatePicker, ComboBox, Spinner, CheckBox (x2) e Memo;
'   - scrittura su file: tabella ISAM indicizzata su Codice + report CSV aggiornato;
'   - modifica record con ISAM PUT (e inserimento nuovo con ISAM APPEND);
'   - tutta la navigazione (TAB, Shift+TAB, frecce, conferma) è automatica nel READ.
'
' Esecuzione interattiva (dalla radice del monaco, in un terminale VERO):
'   bash tools/sh/gmb_c99native_run.sh ../shared/samples/Clipper/ClipperTuiAgenda.bas
' Stesso programma nella finestra SDLConsole (celle SDL):
'   ./ClipperTuiAgenda --sdl
'
' Domini: Clipper CONTROLS/ISAM/IO/STRINGS. Lo script compila ed esegue su C99Native.

IMPORT CONTROLS
IMPORT ISAM
IMPORT IO
IMPORT STRINGS

DECLARE SUB      gmb_tui_sdl_start    LIB "gmb_runtime_core" (w AS LONG, h AS LONG)
DECLARE SUB      gmb_tui_sdl_stop     LIB "gmb_runtime_core" ()
DECLARE FUNCTION gmb_read_last_state  LIB "gmb_runtime_core" () AS LONG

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
    sdlMode = 0
    gfxMode = 0
    IF COMMANDCOUNT() >= 1 THEN
        IF COMMAND$(1) = "--sdl" THEN
            gmb_tui_sdl_start(100, 40)
            sdlMode = 1
        ELSEIF COMMAND$(1) = "--gfx" THEN
            SCREEN 12, 1100, 620, 32
            WINDOW THEME "soft"
            gfxMode = 1
            PANEL 0, 0, 1100, 72, "" NAME "gfx_top"
            BIGTEXT 24, 10, "AGENDA CLIENTI" STYLE "font=26" NAME "gfx_title"
            LABEL 350, 30, 720, "Clipper · TBROWSE / ricerca / modifica record" NAME "gfx_sub"
            PANEL 20, 92, 820, 476, "" NAME "gfx_cardL"
            PANEL 860, 92, 220, 476, "AZIONI" NAME "gfx_cardR"
            STATUSBAR 20, 580, 1060, "Clic su una riga per aprire · Nuovo / Precedente / Successiva / Esci" NAME "gfx_foot"
        END IF
    END IF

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

    seed.Codice = "CL-4004/26"
    seed.Nome = "Giulia Neri"
    seed.Reparto = "Amministrazione"
    seed.Priorita = "Media"
    seed.DataAssunzione = "12/03/2024"
    seed.Eta = 31
    seed.Attivo = 1
    seed.Newsletter = 0
    seed.Saldo = 2350.00
    seed.Note = "Seed amministrazione"
    ISAM APPEND AG, seed

    seed.Codice = "CL-5005/26"
    seed.Nome = "Paolo Blu"
    seed.Reparto = "IT"
    seed.Priorita = "Alta"
    seed.DataAssunzione = "05/11/2022"
    seed.Eta = 45
    seed.Attivo = 1
    seed.Newsletter = 1
    seed.Saldo = 3100.25
    seed.Note = "Seed sviluppo"
    ISAM APPEND AG, seed

    seed.Codice = "CL-6006/26"
    seed.Nome = "Elena Rosa"
    seed.Reparto = "Vendite"
    seed.Priorita = "Bassa"
    seed.DataAssunzione = "18/07/2025"
    seed.Eta = 27
    seed.Attivo = 1
    seed.Newsletter = 1
    seed.Saldo = 1650.80
    seed.Note = "Seed vendite"
    ISAM APPEND AG, seed

    seed.Codice = "CL-7007/26"
    seed.Nome = "Luca Gialli"
    seed.Reparto = "Logistica"
    seed.Priorita = "Media"
    seed.DataAssunzione = "22/02/2021"
    seed.Eta = 38
    seed.Attivo = 0
    seed.Newsletter = 0
    seed.Saldo = 2750.40
    seed.Note = "Seed logistica"
    ISAM APPEND AG, seed

    seed.Codice = "CL-8008/26"
    seed.Nome = "Sara Viola"
    seed.Reparto = "Amministrazione"
    seed.Priorita = "Alta"
    seed.DataAssunzione = "09/09/2020"
    seed.Eta = 52
    seed.Attivo = 1
    seed.Newsletter = 0
    seed.Saldo = 3900.00
    seed.Note = "Seed direzione"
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

    DIM colNames(4) AS STRING
    colNames(0) = "Codice"
    colNames(1) = "Nome"
    colNames(2) = "Reparto"
    colNames(3) = "Eta'"
    colNames(4) = "Saldo"

    ' ── Stato dell'applicazione ─────────────────────────────────────────────
    DIM filtroCod AS STRING
    DIM filtroNom AS STRING
    DIM filtroRep AS STRING
    DIM filtroEta AS STRING
    DIM filtroSal AS STRING
    DIM mostraFiltro AS INTEGER
    DIM colSel AS INTEGER
    DIM sortCol AS INTEGER
    DIM sortAsc AS INTEGER
    DIM rigaSel AS STRING
    DIM scelta AS STRING
    DIM codiceScelto AS STRING
    DIM messaggio AS STRING
    DIM modo AS STRING
    DIM codiceOriginale AS STRING
    DIM curr AS TAgenda
    DIM nuovo AS TAgenda
    DIM ridEtichette(16) AS STRING
    DIM vCod(63) AS STRING
    DIM vNom(63) AS STRING
    DIM vRep(63) AS STRING
    DIM vEta(63) AS INTEGER
    DIM vSal(63) AS DOUBLE
    DIM pagina AS INTEGER
    DIM pagine AS INTEGER
    DIM totale AS INTEGER
    DIM visibili AS INTEGER
    DIM indice AS INTEGER
    DIM idx AS INTEGER
    DIM idxSel AS INTEGER
    DIM s AS INTEGER
    DIM i AS INTEGER
    DIM fatto AS INTEGER
    DIM scambia AS INTEGER
    DIM cmp AS INTEGER
    DIM matchOk AS INTEGER
    DIM uscita AS INTEGER
    DIM esporta AS INTEGER
    DIM nItems AS INTEGER
    DIM idxEt AS INTEGER
    DIM sceltaIdx AS INTEGER
    DIM k AS INTEGER
    DIM tmpS AS STRING
    DIM tmpN AS INTEGER
    DIM tmpD AS DOUBLE
    DIM rigaLista AS INTEGER
    DIM rigaSep AS INTEGER
    DIM hdr AS STRING
    DIM clickX AS INTEGER
    DIM newCol AS INTEGER
    DIM sdlMode AS INTEGER
    DIM gfxMode AS INTEGER
    DIM perPage AS INTEGER
    DIM gBtnNuovo AS STRING
    DIM gBtnPrec AS STRING
    DIM gBtnSucc AS STRING
    DIM gBtnEsci AS STRING
    DIM lblNom AS STRING
    DIM lblCod AS STRING
    DIM lblSal AS STRING
    DIM lblData AS STRING
    DIM lblRep AS STRING
    DIM lblPri AS STRING
    DIM lblEta AS STRING
    DIM lblStato AS STRING
    DIM lblNews AS STRING
    DIM lblNote AS STRING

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
    DIM btnSalva AS STRING
    DIM btnAnnulla AS STRING

    filtroCod = ""
    filtroNom = ""
    filtroRep = ""
    filtroEta = ""
    filtroSal = ""
    mostraFiltro = 0
    colSel = 0
    sortCol = 0
    sortAsc = 1
    rigaSel = ""
    messaggio = "Elenco record: SU/GIU' seleziona, INVIO apre; SINISTRA/DESTRA e PgUp/PgDn cambiano pagina."
    modo = ""
    pagina = 1
    perPage = 5
    IF gfxMode = 1 THEN
        perPage = 8
        messaggio = "Seleziona un cliente dalla lista oppure crea un nuovo record."
    END IF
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

        ' ── TBROWSE: carica in memoria i record filtrati per colonna ────────
        totale = 0
        ISAM GO AG, TOP
        DO WHILE NOT ISAM.EOF()
            ISAM GET AG, curr
            matchOk = 1
            IF LEN(TRIM(filtroCod)) > 0 THEN
                IF INSTR(UPPER(TRIM(curr.Codice)), UPPER(TRIM(filtroCod))) = 0 THEN matchOk = 0
            END IF
            IF LEN(TRIM(filtroNom)) > 0 THEN
                IF INSTR(UPPER(TRIM(curr.Nome)), UPPER(TRIM(filtroNom))) = 0 THEN matchOk = 0
            END IF
            IF LEN(TRIM(filtroRep)) > 0 THEN
                IF INSTR(UPPER(TRIM(curr.Reparto)), UPPER(TRIM(filtroRep))) = 0 THEN matchOk = 0
            END IF
            IF LEN(TRIM(filtroEta)) > 0 THEN
                IF INSTR(TRIM$(STR$(curr.Eta)), TRIM(filtroEta)) = 0 THEN matchOk = 0
            END IF
            IF LEN(TRIM(filtroSal)) > 0 THEN
                IF INSTR(TRIM$(STR$(curr.Saldo)), TRIM(filtroSal)) = 0 THEN matchOk = 0
            END IF
            IF matchOk = 1 AND totale < 64 THEN
                vCod(totale) = TRIM(curr.Codice)
                vNom(totale) = TRIM(curr.Nome)
                vRep(totale) = TRIM(curr.Reparto)
                vEta(totale) = curr.Eta
                vSal(totale) = curr.Saldo
                totale = totale + 1
            END IF
            ISAM SKIP AG, 1
        LOOP

        IF totale > 1 THEN
            fatto = 0
            DO WHILE fatto = 0
                fatto = 1
                FOR i = 0 TO totale - 2
                    cmp = 0
                    IF sortCol = 0 THEN
                        IF vCod(i) > vCod(i + 1) THEN cmp = 1
                        IF vCod(i) < vCod(i + 1) THEN cmp = -1
                    ELSEIF sortCol = 1 THEN
                        IF UPPER(vNom(i)) > UPPER(vNom(i + 1)) THEN cmp = 1
                        IF UPPER(vNom(i)) < UPPER(vNom(i + 1)) THEN cmp = -1
                    ELSEIF sortCol = 2 THEN
                        IF UPPER(vRep(i)) > UPPER(vRep(i + 1)) THEN cmp = 1
                        IF UPPER(vRep(i)) < UPPER(vRep(i + 1)) THEN cmp = -1
                    ELSEIF sortCol = 3 THEN
                        IF vEta(i) > vEta(i + 1) THEN cmp = 1
                        IF vEta(i) < vEta(i + 1) THEN cmp = -1
                    ELSE
                        IF vSal(i) > vSal(i + 1) THEN cmp = 1
                        IF vSal(i) < vSal(i + 1) THEN cmp = -1
                    END IF
                    IF sortAsc = 0 THEN cmp = -cmp
                    IF cmp > 0 THEN
                        tmpS = vCod(i): vCod(i) = vCod(i + 1): vCod(i + 1) = tmpS
                        tmpS = vNom(i): vNom(i) = vNom(i + 1): vNom(i + 1) = tmpS
                        tmpS = vRep(i): vRep(i) = vRep(i + 1): vRep(i + 1) = tmpS
                        tmpN = vEta(i): vEta(i) = vEta(i + 1): vEta(i + 1) = tmpN
                        tmpD = vSal(i): vSal(i) = vSal(i + 1): vSal(i + 1) = tmpD
                        fatto = 0
                    END IF
                NEXT i
            LOOP
        END IF

        pagine = INT((totale + perPage - 1) / perPage)
        IF pagine < 1 THEN pagine = 1
        IF pagina > pagine THEN pagina = pagine
        IF pagina < 1 THEN pagina = 1

        ' Righe visibili della pagina corrente (perPage per pagina).
        visibili = 0
        FOR indice = (pagina - 1) * perPage + 1 TO pagina * perPage
            IF indice <= totale THEN
                idx = indice - 1
                ridEtichette(visibili) = PADL(TRIM$(STR$(indice)), 2) + " " + PADR(vCod(idx), 12) + " " + PADR(vNom(idx), 18) + " " + PADR(vRep(idx), 10) + " " + PADL(TRIM$(STR$(vEta(idx))), 6) + " " + PADL(TRIM$(STR$(vSal(idx))), 8)
                visibili = visibili + 1
            END IF
        NEXT indice

        ' Voci della ListBox: in grafica solo i record (le azioni sono pulsanti pixel).
        nItems = visibili
        IF gfxMode = 0 THEN
            IF pagina < pagine THEN nItems = nItems + 1
            IF pagina > 1 THEN nItems = nItems + 1
            nItems = nItems + 2
        END IF
        IF nItems < 1 THEN nItems = 1
        DIM etichette(nItems - 1) AS STRING
        FOR k = 0 TO visibili - 1
            etichette(k) = ridEtichette(k)
        NEXT k
        IF visibili = 0 THEN etichette(0) = "(nessun record)"
        idxEt = visibili
        IF gfxMode = 0 THEN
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
        END IF

        ' ── Schermata TBROWSE ───────────────────────────────────────────────
        IF gfxMode = 0 THEN
            @ 1, 2 SAY "╔══════════════════════════════════════════════════════════════╗"
            @ 2, 2 SAY "║" + PADC(" AGENDA TUI - TBROWSE / RICERCA / MODIFICA RECORD ", 62) + "║"
            @ 3, 2 SAY "╚══════════════════════════════════════════════════════════════╝"

            hdr = " # " + "CODICE▲▼    " + " " + "NOME▲▼            " + " " + "REPARTO▲▼ " + " " + "ETA'▲▼" + " " + "SALDO▲▼ "
            @ 5, 2 SAY hdr
        ELSE
            @ 4, 5 SAY "ELENCO CLIENTI"
            @ 5, 5 SAY "CODICE · NOME · REPARTO · ETA' · SALDO"
        END IF

        IF mostraFiltro = 1 THEN
            rigaSep = 7
            rigaLista = 8
        ELSE
            rigaSep = 6
            rigaLista = 7
        END IF
        IF gfxMode = 0 THEN
            @ rigaSep, 2 SAY "-------------------------------------------------------------"
        END IF

        IF gfxMode = 1 THEN
            @ 16, 5 SAY "Record " + TRIM$(STR$(totale)) + " - pagina " + TRIM$(STR$(pagina)) + "/" + TRIM$(STR$(pagine)) + " (" + TRIM$(STR$(perPage)) + " per pagina)"
            @ 17, 5 SAY LEFT$(messaggio, 80)
        ELSE
            @ 17, 2 SAY "Record " + TRIM$(STR$(totale)) + " - pagina " + TRIM$(STR$(pagina)) + "/" + TRIM$(STR$(pagine)) + " (5 per pagina)"
            @ 18, 2 SAY LEFT$(messaggio, 76)
            @ 20, 2 SAY "SU/GIU'=riga INVIO=apri <-/-> PgUp/PgDn=pagina SPAZIO=ordina S/F3=filtro"
        END IF

        ' ListBox = tabella; in grafica le azioni sono pulsanti pixel a destra.
        IF gfxMode = 1 THEN
            CONTROL SET "gfx_cardR", "visible", 1
            CONTROL SET "gfx_cardL", "width", 820
            @ rigaLista, 5 GET rigaSel TYPE "ListBox" ITEMS etichette SIZE 76
            gBtnNuovo = "Nuovo"
            gBtnPrec = "Precedente"
            gBtnSucc = "Successiva"
            gBtnEsci = "Esci"
            @ 7, 89 GET gBtnNuovo TYPE "Button" SIZE 16
            @ 9, 89 GET gBtnPrec TYPE "Button" SIZE 16
            @ 11, 89 GET gBtnSucc TYPE "Button" SIZE 16
            @ 13, 89 GET gBtnEsci TYPE "Button" SIZE 16
        ELSE
            @ rigaLista, 2 GET rigaSel TYPE "ListBox" ITEMS etichette SIZE 61
            @ 6, 5 GET filtroCod TYPE "Filter" WHEN mostraFiltro SIZE 12
            @ 6, 18 GET filtroNom TYPE "Filter" WHEN mostraFiltro SIZE 18
            @ 6, 37 GET filtroRep TYPE "Filter" WHEN mostraFiltro SIZE 10
            @ 6, 48 GET filtroEta TYPE "Filter" WHEN mostraFiltro SIZE 6
            @ 6, 55 GET filtroSal TYPE "Filter" WHEN mostraFiltro SIZE 8
        END IF
        READ

        IF gfxMode = 1 THEN
            IF gBtnNuovo = "1" THEN
                scelta = "[NUOVO RECORD]"
            ELSEIF gBtnPrec = "1" THEN
                scelta = "[PAGINA PRECEDENTE]"
            ELSEIF gBtnSucc = "1" THEN
                scelta = "[PAGINA SUCCESSIVA]"
            ELSEIF gBtnEsci = "1" THEN
                scelta = "[ESCI]"
            ELSE
                scelta = TRIM(rigaSel)
            END IF
        ELSE
            scelta = TRIM(rigaSel)
        END IF
        IF (sdlMode = 1 OR gfxMode = 1) AND gmb_read_last_state() = 2 THEN
            ' ESC nella SDLConsole: esce dal programma (sulla browse).
            uscita = 1
            scelta = ""
        END IF
        IF uscita = 0 AND LEFT$(scelta, 9) = "__TB_HDR_" THEN
            ' Click del mouse su una colonna dell'header: ordina quella colonna.
            clickX = VAL(MID$(scelta, 10, 5))
            newCol = -1
            IF clickX >= 2 AND clickX <= 16 THEN
                newCol = 0
            ELSEIF clickX >= 17 AND clickX <= 35 THEN
                newCol = 1
            ELSEIF clickX >= 36 AND clickX <= 46 THEN
                newCol = 2
            ELSEIF clickX >= 47 AND clickX <= 53 THEN
                newCol = 3
            ELSEIF clickX >= 54 AND clickX <= 62 THEN
                newCol = 4
            END IF
            IF newCol >= 0 THEN
                colSel = newCol
                IF sortCol = newCol THEN
                    sortAsc = 1 - sortAsc
                ELSE
                    sortCol = newCol
                    sortAsc = 1
                END IF
                IF sortAsc = 1 THEN
                    messaggio = "Ordina: " + colNames(sortCol) + " crescente"
                ELSE
                    messaggio = "Ordina: " + colNames(sortCol) + " decrescente"
                END IF
                pagina = 1
            END IF
            rigaSel = ""
        ELSEIF scelta = "__TB_FILTER__" THEN
            IF mostraFiltro = 1 THEN
                mostraFiltro = 0
                messaggio = "Riga filtro chiusa"
            ELSE
                mostraFiltro = 1
                messaggio = "Riga filtro: TAB sui campi, INVIO per applicare"
            END IF
            rigaSel = ""
        ELSEIF scelta = "__TB_LEFT__" THEN
            ' SINISTRA o PgUp (solo con la lista attiva, nessun editing): pagina precedente.
            IF pagina > 1 THEN
                pagina = pagina - 1
                messaggio = "Pagina precedente"
            ELSE
                messaggio = "Sei sulla prima pagina"
            END IF
            rigaSel = ""
        ELSEIF scelta = "__TB_RIGHT__" THEN
            ' DESTRA o PgDn (solo con la lista attiva, nessun editing): pagina successiva.
            IF pagina < pagine THEN
                pagina = pagina + 1
                messaggio = "Pagina successiva"
            ELSE
                messaggio = "Sei sull'ultima pagina"
            END IF
            rigaSel = ""
        ELSEIF scelta = "__TB_SORT__" THEN
            IF sortCol = colSel THEN
                sortAsc = 1 - sortAsc
            ELSE
                sortCol = colSel
                sortAsc = 1
            END IF
            IF sortAsc = 1 THEN
                messaggio = "Ordina: " + colNames(sortCol) + " crescente"
            ELSE
                messaggio = "Ordina: " + colNames(sortCol) + " decrescente"
            END IF
            pagina = 1
            rigaSel = ""
        ELSEIF mostraFiltro = 1 THEN
            mostraFiltro = 0
            pagina = 1
            rigaSel = ""
            messaggio = "Filtri applicati"
        ELSE
            IF scelta = "[ESCI]" THEN
                uscita = 1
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
                    idxSel = (pagina - 1) * perPage + sceltaIdx
                    codiceScelto = vCod(idxSel)
                    ISAM SEEK AG, codiceScelto
                    IF ISAM.FOUND() THEN
                        ISAM GET AG, curr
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
                        messaggio = "Record non trovato: " + codiceScelto
                    END IF
                ELSE
                    messaggio = "Seleziona una riga valida"
                END IF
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

            IF gfxMode = 1 THEN
                CONTROL SET "gfx_cardR", "visible", 0
                CONTROL SET "gfx_cardL", "width", 1052
                IF modo = "M" THEN
                    @ 4, 6 SAY "MODIFICA RECORD"
                ELSE
                    @ 4, 6 SAY "NUOVO RECORD"
                END IF
            ELSE
                @ 1, 2 SAY "╔══════════════════════════════════════════════════════════════╗"
                IF modo = "M" THEN
                    @ 2, 2 SAY "║" + PADC(" AGENDA TUI - MODIFICA RECORD ", 62) + "║"
                ELSE
                    @ 2, 2 SAY "║" + PADC(" AGENDA TUI - NUOVO RECORD ", 62) + "║"
                END IF
                @ 3, 2 SAY "╚══════════════════════════════════════════════════════════════╝"
            END IF

            IF gfxMode = 1 THEN
                lblNom = "Nome"
                lblCod = "Codice"
                lblSal = "Saldo"
                lblData = "Data assunzione"
                lblRep = "Reparto"
                lblPri = "Priorita'"
                lblEta = "Eta'"
                lblStato = "Stato"
                lblNews = "Newsletter"
                lblNote = "Note"
            ELSE
                lblNom = "Nome...............:"
                lblCod = "Codice (mascherina):"
                lblSal = "Saldo (currency)...:"
                lblData = "Data assunzione....:"
                lblRep = "Reparto............:"
                lblPri = "Priorita'..........:"
                lblEta = "Eta'...............:"
                lblStato = "Stato..............:"
                lblNews = "Newsletter.........:"
                lblNote = "Note...............:"
            END IF
            @ 5, 6 SAY lblNom
            @ 6, 6 SAY lblCod
            @ 7, 6 SAY lblSal
            @ 8, 6 SAY lblData
            @ 9, 6 SAY lblRep
            @ 10, 6 SAY lblPri
            @ 11, 6 SAY lblEta
            @ 12, 6 SAY lblStato
            @ 12, 34 SAY "Contatto attivo"
            @ 13, 6 SAY lblNews
            @ 13, 34 SAY "Iscritto newsletter"
            @ 14, 6 SAY lblNote
            IF gfxMode = 1 THEN
                @ 16, 6 SAY "Compila i campi e premi SALVA oppure ANNULLA (ESC annulla)"
            ELSE
                @ 16, 6 SAY "TAB/SU/GIU'=campi   [SALVA]/[ANNULLA]: clic o INVIO   ESC=annulla"
            END IF
            @ 18, 6 SAY "Azioni:"

            btnSalva = "SALVA"
            btnAnnulla = "ANNULLA"

            @ 5, 28 GET nome PICTURE "@!" SIZE 44
            @ 6, 28 GET codice TYPE "masked" PICTURE "AA-9999/99" SIZE 24
            @ 7, 28 GET saldo TYPE "currency" PICTURE "2" SIZE 20
            @ 8, 28 GET dataAssunzione TYPE "DatePicker" SIZE 20
            @ 9, 28 GET reparto TYPE "ComboBox" ITEMS reparti SIZE 28
            @ 10, 28 GET priorita TYPE "ComboBox" ITEMS prioritaList SIZE 24
            @ 11, 28 GET eta TYPE "Spinner" RANGE 18, 99 STEP 1 SIZE 12
            @ 12, 28 GET attivo TYPE "CheckBox" SIZE 4
            @ 13, 28 GET newsletter TYPE "CheckBox" SIZE 4
            IF gfxMode = 1 THEN
                @ 14, 28 GET nota TYPE "Memo" SIZE 44
            ELSE
                @ 14, 28 GET nota TYPE "Memo" SIZE 44
            END IF
            @ 18, 14 GET btnSalva TYPE "Button" SIZE 12
            @ 18, 25 GET btnAnnulla TYPE "Button" SIZE 14
            READ

            IF gmb_read_last_state() = 2 OR TRIM(btnAnnulla) = "1" THEN
                messaggio = "Modifica annullata"
                modo = ""
                rigaSel = ""
            ELSE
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
        END IF
    LOOP

    ISAM CLOSE AG
    PRINT "RISULTATO: TUI_AGENDA_OK"
    PRINT "FILE ISAM: work/agenda_tui.isdb"
    PRINT "REPORT CSV: work/agenda_tui.csv"
    IF sdlMode = 1 THEN gmb_tui_sdl_stop()
    IF gfxMode = 1 THEN SCREEN 0
END SUB
