REM FILE: LayerSurface.bas — pacchetto stdlib: superficie dei cinque layer (comando LAYER).
REM Scenario: un layer "tile" 8x4 di INDICI di palette e un layer "sprite" 4x2 con priorita'
REM piu' alta, composti nella pagina attiva con LAYER BLIT. Usa TUTTI i sottocomandi del
REM comando una volta: CREATE, PALETTE, CLEAR, SET, GET, PRIORITY, BLIT, FREE.
REM
REM Perche' indici e non colori: un layer e' un bitmap di indici con palette propria (e' la
REM ragione per cui esiste). LAYER SET scrive un indice, LAYER GET lo rilegge e LAYER PALETTE
REM decide che colore quell'indice ha. Il ponte verso lo schermo e' uno solo: LAYER BLIT
REM compone tutti i layer, dal piu' basso al piu' alto, nella pagina attiva (serve SCREEN).
REM Il sample NON apre una finestra: gira identico headless su tutte e quattro le gambe, e
REM mostra il contratto di BLIT senza pagina (errore atteso e catturabile).
IMPORT GRAPHICS

SUB Main()
  DIM a AS LONG, b AS LONG
  DIM x AS LONG, y AS LONG, idx AS LONG

  ' ── 1. due layer: 8x4 di kind 1 (tile) e 4x2 di kind 4 (sprite) ────────────────
  LAYER CREATE 1, 8, 4 INTO a
  LAYER CREATE 4, 4, 2 INTO b
  PRINT "handle="; a; ","; b

  ' ── 2. palette del primo layer: indice 1 rosso, indice 2 verde; poi pulizia a 1 ──
  LAYER PALETTE a, 1, 16711680
  LAYER PALETTE a, 2, 65280
  LAYER CLEAR a, 1

  ' ── 3. una riga di indici 2 sul layer e la rilettura di un pixel ────────────────
  FOR x = 0 TO 7
    LAYER SET a, x, 1, 2
  NEXT x
  LAYER GET a, 3, 1 INTO idx
  PRINT "idx="; idx; " larghezza=8"

  ' ── 4. il secondo layer sta sopra: priorita' 9 e un blocco 2x2 di indice 2 ───────
  LAYER PRIORITY b, 9
  LAYER PALETTE b, 2, 255
  FOR y = 0 TO 1
    FOR x = 0 TO 1
      LAYER SET b, x, y, 2
    NEXT x
  NEXT y
  LAYER GET b, 1, 0 INTO idx
  PRINT "sprite idx="; idx

  ' ── 4bis. LETTURE come FUNZIONI qualificate (P7 blocco 8bis): WIDTH/HEIGHT,
  '    PRIORITY, GET e COUNT. Canone: leggere rende -1, scrivere è un errore. Quindi
  '    handle ignoto o coordinate fuori dal layer rendono -1 (come CANVAS GET), sia
  '    qui sia nel comando LAYER GET … INTO; CLEAR/SET/FREE/BLIT/PALETTE sollevano.
  PRINT "w="; LAYER.WIDTH(a); " h="; LAYER.HEIGHT(a); " pri="; LAYER.PRIORITY(b)
  PRINT "idx fn="; LAYER.GET(a, 3, 1); " oob="; LAYER.GET(a, 99, 0); " n="; LAYER.COUNT()

  ' ── 5. composizione: serve una pagina attiva (SCREEN 12). Senza, BLIT e' un errore
  '    atteso — mai un comando muto — e qui lo si cattura.
  TRY
    LAYER BLIT
    PRINT "blit ok"
  CATCH
    PRINT "blit: errore atteso (nessuna pagina attiva)"
  END TRY

  ' ── 6. chiusura: FREE e doppio FREE (errore atteso, catturabile) ────────────────
  LAYER FREE a
  LAYER FREE b
  PRINT "free ok"
  TRY
    LAYER FREE a
    PRINT "doppio free: nessun errore"
  CATCH
    PRINT "doppio free: errore atteso"
  END TRY

  ' ── 7. operazioni GLOBALI: backdrop sotto tutti i layer e reset del motore ─────
  LAYER BACKDROP 8421504                ' 0x808080
  PRINT "backdrop ok"
  LAYER RESET                           ' libera tutti i layer e azzera il backdrop
  PRINT "dopo reset n="; LAYER.COUNT(); " w="; LAYER.WIDTH(a)
END SUB
