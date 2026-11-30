' EXPECT: 15|0|15|15|15|15
' DRAW X<var$>: esegue la stringa contenuta in una STRING GLOBALE del programma — P7 blocco 6.
' Il motore grafico (gmb_gfx_draw) non vede le variabili BASIC: ogni gamba registra il proprio
' risolutore (gmb_gfx_draw_set_var_fn, lo stampo di gmb_eval_env_get_fn) e il comando si esegue
' con la STESSA semantica su tutte e quattro le gambe. Canone del blocco: la variabile risolta è
' GLOBALE (il chunk della VM/C trasporta solo i nomi dei globali, global_names); nessuna gamba
' vede le locali, così la superficie è identica.
' Verifica: `tools/sh/parity4 --gfx shared/minitests/graphics/draw_x_var.bas`
' → il == pcode == vmc == c99n == EXPECT (i pixel si leggono a schermo attivo, si stampano dopo
' SCREEN 0). Senza `--gfx` la gamba IL non ha un motore grafico che drena le operazioni.
IMPORT GRAPHICS
SCREEN 12
CLS 0
DIM p1, p2, p3, p4, p5, p6
A$ = "R10"
B$ = "X A$"
C$ = "S4D5"

' 1. X esegue il contenuto della variabile dal punto corrente: 10 px a destra
PSET (10, 10), 15
DRAW "X A$"
p1 = GRAPHICS.POINT(20, 10)
p2 = GRAPHICS.POINT(30, 10)

' 2. X dentro una stringa composta (il resto della riga continua: qui D5 scende di 5)
PSET (10, 40), 15
DRAW "X A$;D5"
p3 = GRAPHICS.POINT(20, 45)

' 3. annidamento: B$ = "X A$" esegue A$ (10 px a destra)
PSET (10, 80), 15
DRAW "X B$"
p4 = GRAPHICS.POINT(20, 80)

' 4. una variabile che è un comando completo (scala + passo), come nel riferimento
PSET (10, 120), 15
DRAW "X C$"
p5 = GRAPHICS.POINT(10, 125)

' 5. X in mezzo a una riga di comandi: M salta, poi X esegue A$ dalla nuova posizione
PSET (10, 160), 15
DRAW "M100,160X A$"
p6 = GRAPHICS.POINT(110, 160)

SCREEN 0
PRINT p1
PRINT p2
PRINT p3
PRINT p4
PRINT p5
PRINT p6
