' FILE: Clipper/ClipperTuiAgenda.bas
' TAG: interattivo — READ attende input (in CI: GMB_TUI_SCRIPT; esempio sotto).
'
' App TUI Clipper completa (interfaccia a caratteri nel terminale, NIENTE finestra SDL):
'   - TBROWSE: la tabella È la lista selezionabile (SU/GIU' spostano l'evidenziazione
'     sulla riga; INVIO apre subito il record in modifica e al salvataggio si torna
'     alla TBROWSE aggiornata);
'   - riga integrata nel TBROWSE per FILTRO (testo su codice/nome/reparto) e ORDINE
'     (Codice/Nome/Reparto/Eta'/Saldo, crescente o decrescente): nessun form separato;
'   - paginazione (6 righe per pagina) e voci [NUOVO RECORD] / [ESCI] nella lista;
'   - form Clipper con molti controlli (@SAY/@GET/READ): TextBox, masked, currency,
'     DatePicker, ComboBox, Spinner, CheckBox (x2) e Memo;
'   - scrittura su file: tabella ISAM indicizzata su Codice + report CSV aggiornato;
'   - modifica record con ISAM PUT (e inserimento nuovo con ISAM APPEND);
'   - tutta la navigazione (TAB, Shift+TAB, frecce, conferma) è automatica nel READ.
'
' Esecuzione interattiva (dalla radice del monaco, in un terminale VERO):
'   bash tools/sh/gmb_c99native_run.sh ../shared/samples/Clipper/ClipperTuiAgenda.bas
'
' Nella schermata TBROWSE:
'   - SU/GIU' muovono la selezione direttamente sulle righe della tabella;
'   - INVIO sulla riga apre il record in modifica;
'   - TAB porta alla riga integrata Ordina/Filtro: frecce su Ordina cambiano
'     l'ordinamento, in Filtro si scrive il testo (vuoto = tutti) e INVIO applica;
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

    DIM sortItems(9) AS STRING
    sortItems(0) = "Codice A-Z"
    sortItems(1) = "Codice Z-A"
    sortItems(2) = "Nome A-Z"
    sortItems(3) = "Nome Z-A"
    sortItems(4) = "Reparto A-Z"
    sortItems(5) = "Reparto Z-A"
    sortItems(6) = "Eta' crescente"
    sortItems(7) = "Eta' decrescente"
    sortItems(8) = "Saldo crescente"
    sortItems(9) = "Saldo decrescente"

    ' ── Stato dell'applicazione ─────────────────────────────────────────────
    DIM filtro AS STRING
    DIM filtroEdit AS STRING
    DIM sortCorrente AS STRING
    DIM sortSel AS STRING
    DIM rigaSel AS STRING
    DIM scelta AS STRING
    DIM codiceScelto AS STRING
    DIM messaggio AS STRING
    DIM modo AS STRING
    DIM codiceOriginale AS STRING
    DIM curr AS TAgenda
    DIM nuovo AS TAgenda
    DIM ridEtichette(5) AS STRING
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
    DIM sortMode AS INTEGER
    DIM s AS INTEGER
    DIM i AS INTEGER
    DIM fatto AS INTEGER
    DIM scambia AS INTEGER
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
    DIM nuovoFiltro AS STRING
    DIM nuovoSort AS STRING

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
    filtroEdit = ""
    sortCorrente = "Codice A-Z"
    sortSel = sortCorrente
    rigaSel = ""
    messaggio = "SU/GIU' seleziona la riga; INVIO apre in modifica. TAB: Ordina/Filtro."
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

        ' ── TBROWSE: carica in memoria i record filtrati, poi ordina ───────
        totale = 0
        ISAM GO AG, TOP
        DO WHILE NOT ISAM.EOF()
            ISAM GET AG, curr
            matchOk = 1
            IF LEN(filtro) > 0 THEN
                matchOk = 0
                IF INSTR(UPPER(TRIM(curr.Codice)), filtro) > 0 THEN matchOk = 1
                IF INSTR(UPPER(TRIM(curr.Nome)), filtro) > 0 THEN matchOk = 1
                IF INSTR(UPPER(TRIM(curr.Reparto)), filtro) > 0 THEN matchOk = 1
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

        sortMode = 0
        FOR s = 0 TO 9
            IF sortItems(s) = sortCorrente THEN sortMode = s
        NEXT s

        IF totale > 1 THEN
            fatto = 0
            DO WHILE fatto = 0
                fatto = 1
                FOR i = 0 TO totale - 2
                    scambia = 0
                    IF sortMode = 0 THEN
                        IF vCod(i) > vCod(i + 1) THEN scambia = 1
                    ELSEIF sortMode = 1 THEN
                        IF vCod(i) < vCod(i + 1) THEN scambia = 1
                    ELSEIF sortMode = 2 THEN
                        IF UPPER(vNom(i)) > UPPER(vNom(i + 1)) THEN scambia = 1
                    ELSEIF sortMode = 3 THEN
                        IF UPPER(vNom(i)) < UPPER(vNom(i + 1)) THEN scambia = 1
                    ELSEIF sortMode = 4 THEN
                        IF UPPER(vRep(i)) > UPPER(vRep(i + 1)) THEN scambia = 1
                    ELSEIF sortMode = 5 THEN
                        IF UPPER(vRep(i)) < UPPER(vRep(i + 1)) THEN scambia = 1
                    ELSEIF sortMode = 6 THEN
                        IF vEta(i) > vEta(i + 1) THEN scambia = 1
                    ELSEIF sortMode = 7 THEN
                        IF vEta(i) < vEta(i + 1) THEN scambia = 1
                    ELSEIF sortMode = 8 THEN
                        IF vSal(i) > vSal(i + 1) THEN scambia = 1
                    ELSEIF sortMode = 9 THEN
                        IF vSal(i) < vSal(i + 1) THEN scambia = 1
                    END IF
                    IF scambia = 1 THEN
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

        pagine = INT((totale + 5) / 6)
        IF pagine < 1 THEN pagine = 1
        IF pagina > pagine THEN pagina = pagine
        IF pagina < 1 THEN pagina = 1

        ' Righe visibili della pagina corrente.
        visibili = 0
        FOR indice = (pagina - 1) * 6 + 1 TO pagina * 6
            IF indice <= totale THEN
                idx = indice - 1
                ridEtichette(visibili) = PADL(TRIM$(STR$(indice)), 2) + " " + PADR(vCod(idx), 12) + " " + PADR(vNom(idx), 18) + " " + PADR(vRep(idx), 8) + " " + PADL(TRIM$(STR$(vEta(idx))), 3) + " " + PADL(TRIM$(STR$(vSal(idx))), 8)
                visibili = visibili + 1
            END IF
        NEXT indice

        ' Voci della ListBox: righe della pagina + azioni.
        nItems = visibili
        IF pagina < pagine THEN nItems = nItems + 1
        IF pagina > 1 THEN nItems = nItems + 1
        nItems = nItems + 2
        DIM etichette(nItems - 1) AS STRING
        FOR k = 0 TO visibili - 1
            etichette(k) = ridEtichette(k)
        NEXT k
        idxEt = visibili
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

        ' ── Schermata TBROWSE ───────────────────────────────────────────────
        @ 1, 2 SAY "╔══════════════════════════════════════════════════════════════╗"
        @ 2, 2 SAY "║" + PADC(" AGENDA TUI - TBROWSE / RICERCA / MODIFICA RECORD ", 62) + "║"
        @ 3, 2 SAY "╚══════════════════════════════════════════════════════════════╝"

        @ 5, 2 SAY " # " + PADR("CODICE", 12) + " " + PADR("NOME", 18) + " " + PADR("REPARTO", 8) + " " + PADL("ETA", 3) + " " + PADL("SALDO", 8)
        @ 6, 2 SAY "------------------------------------------------------------"

        @ 17, 2 SAY "Record " + TRIM$(STR$(totale)) + " - pagina " + TRIM$(STR$(pagina)) + "/" + TRIM$(STR$(pagine)) + " (6 per pagina)"
        @ 18, 2 SAY "Ordina:"
        @ 18, 41 SAY "Filtro:"
        @ 19, 2 SAY LEFT$(messaggio, 76)
        @ 21, 2 SAY "SU/GIU'=riga  INVIO=apri  TAB=Ordina/Filtro  INVIO su Filtro=applica"

        ' Campi: ListBox righe (primo), Ordina, Filtro (ultimo -> INVIO applica).
        filtroEdit = filtro
        sortSel = sortCorrente
        @ 7, 2 GET rigaSel TYPE "ListBox" ITEMS etichette SIZE 60
        @ 18, 10 GET sortSel TYPE "ComboBox" ITEMS sortItems SIZE 28
        @ 18, 48 GET filtroEdit SIZE 24
        READ

        nuovoFiltro = UPPER(TRIM(filtroEdit))
        nuovoSort = TRIM(sortSel)
        IF nuovoFiltro <> filtro OR nuovoSort <> sortCorrente THEN
            filtro = nuovoFiltro
            sortCorrente = nuovoSort
            pagina = 1
            rigaSel = ""
            messaggio = "Filtro/ordine applicati: scegli la riga e premi INVIO."
        ELSE
            scelta = TRIM(rigaSel)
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
                    idxSel = (pagina - 1) * 6 + sceltaIdx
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

            @ 1, 2 SAY "╔══════════════════════════════════════════════════════════════╗"
            IF modo = "M" THEN
                @ 2, 2 SAY "║" + PADC(" AGENDA TUI - MODIFICA RECORD ", 62) + "║"
            ELSE
                @ 2, 2 SAY "║" + PADC(" AGENDA TUI - NUOVO RECORD ", 62) + "║"
            END IF
            @ 3, 2 SAY "╚══════════════════════════════════════════════════════════════╝"

            @ 5, 4 SAY "Nome...............:"
            @ 6, 4 SAY "Codice (mascherina):"
            @ 7, 4 SAY "Saldo (currency)...:"
            @ 8, 4 SAY "Data assunzione....:"
            @ 9, 4 SAY "Reparto............:"
            @ 10, 4 SAY "Priorita'..........:"
            @ 11, 4 SAY "Eta'...............:"
            @ 12, 4 SAY "Stato..............:"
            @ 12, 31 SAY "Contatto attivo"
            @ 13, 4 SAY "Newsletter.........:"
            @ 13, 31 SAY "Iscritto newsletter"
            @ 14, 4 SAY "Note...............:"
            @ 16, 4 SAY "TAB/SU/GIU'=naviga   INVIO=conferma e salva   ESC=annulla"

            @ 5, 26 GET nome PICTURE "@!" SIZE 32
            @ 6, 26 GET codice TYPE "masked" PICTURE "AA-9999/99" SIZE 14
            @ 7, 26 GET saldo TYPE "currency" PICTURE "2" SIZE 12
            @ 8, 26 GET dataAssunzione TYPE "DatePicker" SIZE 12
            @ 9, 26 GET reparto TYPE "ComboBox" ITEMS reparti SIZE 18
            @ 10, 26 GET priorita TYPE "ComboBox" ITEMS prioritaList SIZE 14
            @ 11, 26 GET eta TYPE "Spinner" RANGE 18, 99 STEP 1 SIZE 8
            @ 12, 26 GET attivo TYPE "CheckBox" SIZE 3
            @ 13, 26 GET newsletter TYPE "CheckBox" SIZE 3
            @ 14, 26 GET nota TYPE "Memo" SIZE 48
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
