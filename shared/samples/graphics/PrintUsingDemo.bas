' PrintUsingDemo.bas — P7 blocco 5: PRINT USING + DESIGN + PEEK/POKE, le stesse righe su tutte
' e quattro le gambe (C99Native, IL, PCodeVM, VM/C).
'
' Un registratore di cassa minimo. Tre meccanismi del blocco 5 lavorano insieme:
'   • DESIGN      definisce lo sprite del registratore da RIGHE ASCII (palette base 36);
'   • POKE/PEEK   tengono lo STATO del conto nella memoria virtuale del programma (64 KB);
'   • PRINT USING compone il conto con campi numerici e di stringa (\…\, !, ###, $$, **$).
' Nessuna finestra e nessun disegno: l'output è interamente deterministico, così le quattro
' gambe stampano lo stesso testo (verifica: parity4 su questo file).
'
' Record di stato (memoria virtuale):
'   0 = righe del conto   1 = sconto percentuale   2 = articoli venduti
'   3 = byte di servizio

DIM i AS LONG
DIM unitario AS DOUBLE
DIM totale AS DOUBLE

' ── 1. Lo sprite del registratore nasce da righe ASCII ─────────────────────────
' Ogni carattere è un indice di PALETTE in base 36: '0'-'9' → 0-9, 'A'-'Z'/'a'-'z' →
' 10-35. '.' e lo spazio sono TRASPARENTI. Tutte le righe devono avere la stessa
' larghezza, altrimenti DESIGN solleva un errore catturabile.
DESIGN 1, "3333333" + CHR(10) + "3.....3" + CHR(10) + "3.111.3" + CHR(10) + "3.121.3" + CHR(10) + "3.111.3" + CHR(10) + "3.....3" + CHR(10) + "3333333"
PRINT "[cassa definita]"

' ── 2. Lo stato del conto sta in memoria, non in variabili ─────────────────────
' La memoria si azzera all'avvio del programma: ogni cella va scritta prima di leggerla.
POKE 0, 3            ' tre righe di conto
POKE 1, 10           ' sconto del 10 per cento
POKE 2, 0            ' nessun articolo venduto
PRINT "[stato pronto]"

' ── 3. Intestazione: campi di STRINGA (\…\ a larghezza fissa, ! primo carattere) ─
' "\    \" occupa 6 colonne e centra il testo, "!" una sola: sono campi del formato, non
' testo da stampare. Il resto della riga (spazi, "|") è copiato così com'è.
PRINT USING "| \        \ | \ \ | \            \ |"; "Articolo"; "Q"; "Prezzo"

' ── 4. Le righe del conto: il prezzo unitario cresce col byte letto con PEEK ────
' Ogni iterazione rilegge lo stato con PEEK, lo riscrive con POKE e stampa la riga con
' PRINT USING: ### per la quantità, **$###.## per il prezzo (asterischi di riempimento e
' dollaro flottante).
FOR i = 1 TO PEEK(0)
  POKE 2, PEEK(2) + 1
  unitario = PEEK(2) * 1.5
  PRINT USING "| \        \ | ### |  ###,###.## |"; "Penna " + CHR(48 + i); PEEK(2); unitario
  totale = totale + unitario
NEXT

' ── 5. Sconto e totale: segno finale, migliaia, dollaro flottante ───────────────
' "##%" stampa la percentuale, "$$#,###.##" il totale con il dollaro a sinistra.
PRINT USING "Sconto: ##%"; PEEK(1)
PRINT USING "Totale: $$#,###.##"; totale - totale * PEEK(1) / 100

' ── 6. Una riga composta a pezzi: il ';' finale di PRINT USING non chiude la riga ─
' È lo stesso print_hold di PRINT: il testo formattato resta in attesa e la riga finisce
' quando un PRINT senza ';' la chiude.
PRINT "[";
PRINT USING "###"; PEEK(2);
PRINT " articoli]"

' ── 7. Escape e ripetizione: '_' protegge un carattere, '&' copia una stringa intera ─
PRINT USING "& e &_!"; "PEEK"; "POKE"
PRINT USING "###"; 1; 2; 3          ' i campi finiscono e il formato RIPARTE a capo: 1 2 3 su tre righe

' ── 8. Un formato impossibile è un ERRORE catturabile, mai una stampa sbagliata ──
' '^^^^' (l'esponenziale si fa con FORMAT$) non è un campo di PRINT USING: il motore
' rifiuta il formato e il programma lo intercetta. Nessuna riga a metà, nessun silenzio.
ON ERROR GOTO H
PRINT USING "^^^^"; 1
PRINT "[no-errore]"
GOTO D
H:
PRINT "[errore-formato]"
D:

' ── 9. Il salvataggio si rilegge tutto: i tre byte di stato ─────────────────────
PRINT USING "memoria: ## ## ##"; PEEK(0); PEEK(1); PEEK(2)
PRINT "[fine]"
