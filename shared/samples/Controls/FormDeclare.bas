REM FILE: FormDeclare.bas — pacchetto stdlib: UI dichiarativa (comando FORMDECL).
REM Scenario: una schermata di ricerca descritta in YAML (titolo, campo testo, numero con
REM intervallo, scelta a elenco, interruttore) diventa i controlli del form esistente, senza
REM una riga di layout imperativo. Il programma scrive i valori iniziali con SET/PUT, li
REM rilegge con le funzioni FORMDECL.* e mostra come gli errori restino catturabili.
REM
REM Perche' dichiarativa: il modello di widget e' UNO (gmb_form_add_*), quindi stile, tema,
REM layout e handle sono quelli di sempre; la descrizione decide solo QUALI controlli
REM esistono. Il sample NON apre una finestra: gira identico headless sulle quattro gambe.
IMPORT GRAPHICS

SUB Main()
  DIM y AS STRING
  DIM i AS LONG

  ' ── 1. la descrizione: sequenze a blocchi (il parser del repo non legge i flussi) ──
  y = "title: Ricerca" + CHR$(10)
  y = y + "window:" + CHR$(10)
  y = y + "  width: 320" + CHR$(10)
  y = y + "  height: 200" + CHR$(10)
  y = y + "fields:" + CHR$(10)
  y = y + "  - type: text" + CHR$(10)
  y = y + "    name: cliente" + CHR$(10)
  y = y + "    label: Cliente" + CHR$(10)
  y = y + "  - type: int" + CHR$(10)
  y = y + "    name: anni" + CHR$(10)
  y = y + "    min: 18" + CHR$(10)
  y = y + "    max: 99" + CHR$(10)
  y = y + "  - type: dropdown" + CHR$(10)
  y = y + "    name: colore" + CHR$(10)
  y = y + "    items:" + CHR$(10)
  y = y + "      - rosso" + CHR$(10)
  y = y + "      - verde" + CHR$(10)
  y = y + "  - type: checkbox" + CHR$(10)
  y = y + "    name: consenso" + CHR$(10)

  FORMDECL LOAD y
  PRINT "campi="; FORMDECL.COUNT()

  ' ── 2. lettura del descrittore: nome, tipo e handle di ogni campo ────────────────
  FOR i = 0 TO FORMDECL.COUNT() - 1
    PRINT i; ": "; FORMDECL.NAME(i); " ("; FORMDECL.TYPE(i); ") handle="; FORMDECL.HANDLE(FORMDECL.NAME(i))
  NEXT i

  ' ── 3. valori iniziali: il testo con PUT, i numeri con SET ─────────────────────
  FORMDECL PUT "cliente", "Ada Lovelace"
  FORMDECL SET "anni", 36
  FORMDECL SET "consenso", 1
  PRINT "cliente="; FORMDECL.TEXT("cliente")
  PRINT "anni="; FORMDECL.VALUE("anni"); " consenso="; FORMDECL.VALUE("consenso")

  ' ── 4. FIND collega il nome al suo indice (per liste e array del programma) ─────
  PRINT "indice di colore="; FORMDECL.FIND("colore"); " ignoto="; FORMDECL.FIND("nonesiste")

  ' ── 5. errori dichiarati e catturabili: nome assente, descrizione rotta, doppia LOAD ──
  TRY
    FORMDECL PUT "nonesiste", "x"
    PRINT "nome assente: nessun errore"
  CATCH
    PRINT "nome assente: errore atteso"
  END TRY

  TRY
    FORMDECL LOAD "fields:" + CHR$(10) + "  - type: text" + CHR$(10)
    PRINT "campo senza nome: nessun errore"
  CATCH
    PRINT "campo senza nome: errore atteso"
  END TRY

  TRY
    FORMDECL LOAD y                       ' una descrizione e' gia' viva: serve CLEAR
    PRINT "doppia LOAD: nessun errore"
  CATCH
    PRINT "doppia LOAD: errore atteso (FORMDECL CLEAR prima)"
  END TRY

  ' ── 6. CLEAR azzera il form e dimentica la descrizione ─────────────────────────
  FORMDECL CLEAR
  PRINT "dopo CLEAR campi="; FORMDECL.COUNT(); " anni="; FORMDECL.VALUE("anni")
END SUB
