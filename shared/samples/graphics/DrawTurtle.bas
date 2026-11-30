REM FILE: DrawTurtle.bas — pacchetto stdlib: il turtle di DRAW (GW-BASIC).
REM Scenario: disegnare una cornice con i passi relativi del turtle, ruotare con A, cambiare
REM scala con S, eseguire un comando contenuto in una variabile con X<var$> e leggere i pixel
REM risultanti. Il motore è uno solo (gmb_gfx_draw del runtime C): C99Native, IL, PCode e VM/C
REM danno lo stesso risultato.
REM
REM `X<var$>` richiede che la variabile sia una STRING GLOBALE del programma (il motore grafico
REM non vede le variabili: ogni gamba registra il proprio risolutore; le locali non hanno un
REM nome a runtime, nemmeno nel chunk della VM/C).
IMPORT GRAPHICS
SCREEN 12
CLS 0
DIM p1, p2, p3, p4, p5, p6, p7

' ── 1. un lato con il passo pieno e uno scalato ────────────────────────────────────
PSET (10, 10), 15
DRAW "S4R20"
DRAW "S2D20"                  ' metà passo: 10 px
p1 = GRAPHICS.POINT(30, 10)
p2 = GRAPHICS.POINT(30, 20)

' ── 2. rotazione: A1 porta il passo "destra" in basso ──────────────────────────────
DRAW "S4A1R10"
p3 = GRAPHICS.POINT(30, 30)

' ── 3. X<var$>: una variabile che contiene comandi completi ────────────────────────
Comandi$ = "S4R10D5"
PSET (100, 10), 15
DRAW "X Comandi$"
p4 = GRAPHICS.POINT(110, 10)
p5 = GRAPHICS.POINT(110, 15)

' ── 4. X dentro una riga composta, dopo un salto assoluto ──────────────────────────
PSET (10, 100), 15
DRAW "M100,100A0X Comandi$;"
p6 = GRAPHICS.POINT(110, 100)

' ── 5. una variabile annidata (B$ esegue Comandi$) ─────────────────────────────────
Annidato$ = "X Comandi$"
DRAW "M200,100X Annidato$"
p7 = GRAPHICS.POINT(210, 100)

SCREEN 0
PRINT "p1="; p1; " p2="; p2; " p3="; p3
PRINT "p4="; p4; " p5="; p5; " p6="; p6; " p7="; p7
