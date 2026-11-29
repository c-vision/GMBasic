' DesignMemoryDemo.bas — DESIGN + POKE/PEEK, le stesse righe su tutte e quattro le gambe.
'
' Un piccolo gioco a griglia: gli sprite nascono da RIGHE ASCII (DESIGN) e lo STATO della
' partita vive nella MEMORIA VIRTUALE del programma (POKE scrive, PEEK legge) — 64 KB,
' indirizzi 0..65535, un byte per cella. Nessuna finestra e nessun disegno: l'output è
' interamente deterministico, così C99Native, IL, PCodeVM e VM/C stampano le stesse righe.
'
' Record di stato (memoria virtuale):
'   0 = x eroe      1 = y eroe       2 = direzione (1 = destra, 0 = sinistra)
'   3 = passi       4 = muro x       5 = muro y
'   6 = punteggio   7 = byte di servizio

DIM i AS LONG
DIM x AS LONG
DIM y AS LONG
DIM d AS LONG
DIM somma AS LONG

' ── 1. Gli sprite nascono da righe ASCII ─────────────────────────────────────────
' Ogni carattere è un indice di PALETTE in base 36: '0'-'9' → 0-9, 'A'-'Z'/'a'-'z' →
' 10-35. '.' e lo spazio sono TRASPARENTI (il pixel non c'è). Tutte le righe devono
' avere la stessa larghezza, altrimenti DESIGN solleva un errore catturabile.
DESIGN 1, "..11.." + CHR(10) + ".1331." + CHR(10) + "133331" + CHR(10) + "..22.."
DESIGN 2, "666666" + CHR(10) + "6....6" + CHR(10) + "6.66.6" + CHR(10) + "666666"
PRINT "[sprite-eroe]"
PRINT "[sprite-muro]"

' ── 2. Lo stato della partita sta in memoria, non in variabili ───────────────────
' La memoria si azzera all'avvio del programma: ogni cella va scritta prima di leggerla.
POKE 0, 0            ' x eroe: colonna 0
POKE 1, 1            ' y eroe: riga 1
POKE 2, 1            ' direzione: destra
POKE 3, 0            ' passi percorsi
POKE 4, 3            ' muro alla colonna 3 …
POKE 5, 1            ' … riga 1: l'eroe lo trova sulla sua strada
POKE 6, 0            ' punteggio
PRINT "[stato-caricato]"

' ── 3. Sedici passi di pattuglia: leggi la memoria, aggiorna, riscrivi ───────────
' L'eroe cammina sulla riga 1 e rimbalza: sul bordo sinistro e contro il muro a destra.
' Ogni passo rilegge lo stato con PEEK e lo riscrive con POKE: la memoria È il salvataggio.
FOR i = 1 TO 16
  x = PEEK(0)
  y = PEEK(1)
  d = PEEK(2)
  IF d = 1 THEN
    IF x + 1 < PEEK(4) THEN
      x = x + 1
    ELSE
      d = 0                     ' il muro ferma l'eroe: inverte la direzione
    END IF
  ELSE
    IF x > 0 THEN
      x = x - 1
    ELSE
      d = 1                     ' bordo raggiunto: torna a destra
      POKE 6, PEEK(6) + 1       ' un giro completo vale un punto
    END IF
  END IF
  POKE 0, x
  POKE 2, d
  POKE 3, PEEK(3) + 1
  PRINT "passo ["; i; "] x=["; PEEK(0); "] y=["; PEEK(1); "] dir=["; PEEK(2); "]"
NEXT

' ── 4. Il byte è un byte, e i confini sono dichiarati ───────────────────────────
' POKE maschera il valore a 0..255 (300 & 255 = 44); PEEK fuori area vale -1;
' POKE fuori area è un ERRORE runtime catturabile — mai una scrittura fuori dai limiti.
POKE 7, 300
PRINT "[mascherato "; PEEK(7); "]"
PRINT "[fuori-area "; PEEK(65536); "]"
ON ERROR GOTO H
POKE 65536, 1
PRINT "[no-errore]"
GOTO D
H:
PRINT "[errore-catturato]"
D:

' ── 5. Il salvataggio si legge tutto: checksum dei sette byte di stato ───────────
FOR i = 0 TO 6
  somma = somma + PEEK(i)
NEXT
PRINT "[punteggio "; PEEK(6); "]"
PRINT "[checksum "; somma; "]"
PRINT "[fine]"
