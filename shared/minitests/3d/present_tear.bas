' EXPECT: A_uniforme= 1  A_valore= 1090453504  B_uniforme= 1  B_valore= 1074730793  cambia= 1  ripetuta= 1
' present_tear — `SCENE PRESENT`: il frame si copia INTERO, non a pezzi.
'
' Il piano (§6, accettazione di P3) cita questo test come misura del tearing. Il
' tearing vero (mezzo frame vecchio e mezzo nuovo) non si vede senza un display,
' ma la sua causa misurabile sì: una copia parziale o una banda stantia. Qui si
' verifica esattamente questo, in modo headless e deterministico:
'
'   1. frame A = quad rosso che riempie il target → dopo PRESENT tutti i punti
'      campionati della pagina sono UGUALI (la copia è uniforme, nessun buco);
'   2. frame B = stesso quad spostato fuori inquadratura → dopo PRESENT tutti i
'      punti sono di nuovo uguali fra loro (nessuna banda del frame A sopravvive)
'      e il valore è cambiato rispetto al frame A;
'   3. una seconda PRESENT senza RENDER lascia la pagina identica (idempotente).
'
' I punti sono 25 su una griglia 5x5: bastano a scoprire un ritaglio parziale
' (una copia a metà lascerebbe valori del frame precedente nella metà non scritta).
IMPORT SCENE
IMPORT GRAPHICS

SUB Main()
  DIM v AS LONG, a0 AS LONG, b0 AS LONG
  DIM auni AS INTEGER, buni AS INTEGER, ca AS INTEGER, cb AS INTEGER

  CANVAS NEW 32, 24 INTO pg
  CANVAS USE pg
  CANVAS CLEAR pg, 1

  ' ── frame A: quad rosso a tutto schermo ─────────────────────────────────
  SCENE RESET
  SCENE VIEW 32, 24, 60
  SCENE OBJECT 255, 0, 0
  ' ±3 e non ±2: a 32x24 (aspect 4:3) la semi-larghezza a distanza 3 è 2,31,
  ' quindi un quad ±2 lascerebbe due bande di sfondo e la copia NON sarebbe
  ' uniforme — un falso positivo del test, non un difetto del present.
  SCENE VERTEX -3, -3, 0, 0, 1
  SCENE VERTEX  3, -3, 0, 1, 1
  SCENE VERTEX  3,  3, 0, 1, 0
  SCENE VERTEX -3,  3, 0, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE RENDER
  SCENE PRESENT

  auni = 1
  ca = 0
  FOR gy = 0 TO 4
    FOR gx = 0 TO 4
      CANVAS GET pg, gx * 7 + 1, gy * 5 + 1 INTO v
      IF ca = 0 THEN
        a0 = v
        ca = 1
      ELSEIF v <> a0 THEN
        auni = 0
      END IF
    NEXT gx
  NEXT gy

  ' ── frame B: il quad fuori inquadratura (target = sfondo) ───────────────
  SCENE OBJPOS 0, 60, 0, 0
  SCENE RENDER
  SCENE PRESENT

  buni = 1
  cb = 0
  FOR gy = 0 TO 4
    FOR gx = 0 TO 4
      CANVAS GET pg, gx * 7 + 1, gy * 5 + 1 INTO v
      IF cb = 0 THEN
        b0 = v
        cb = 1
      ELSEIF v <> b0 THEN
        buni = 0
      END IF
    NEXT gx
  NEXT gy

  IF a0 <> b0 THEN ca = 1 ELSE ca = 0   ' ca riusata come flag "i due frame differiscono"

  ' ── idempotenza: la stessa PRESENT non cambia la pagina ─────────────────
  SCENE PRESENT
  CANVAS GET pg, 16, 12 INTO v
  IF v = b0 THEN cb = 1 ELSE cb = 0

  PRINT "A_uniforme="; auni; " A_valore="; a0;
  PRINT " B_uniforme="; buni; " B_valore="; b0;
  PRINT " cambia="; ca; " ripetuta="; cb

  IF auni = 0 OR buni = 0 THEN
    PRINT "ERRORE: la copia nella pagina non e' uniforme (copia parziale / banda stantia)"
  END IF
  IF ca = 0 THEN
    PRINT "ERRORE: il frame B ha lo stesso valore del frame A (la pagina non si aggiorna)"
  END IF
  IF cb = 0 THEN
    PRINT "ERRORE: una seconda PRESENT senza RENDER cambia la pagina"
  END IF
END SUB
