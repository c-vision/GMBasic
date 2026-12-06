' MiniTest: `DRAW TEXT` con lo SCHERMO ACCESO non deve ricorrere/sfondare lo stack.
'
' Perché esiste. Nel profilo wasm32-wasi il glifo "naturale del font" è il bitmap a celle
' (`gmb_ui_wasm_text.c`), e la resa delle celle (`gmb_gfx_cell_glyph`) CHIAMA il glifo
' naturale: se il glifo naturale richiama `gmb_gfx_draw_cell` il cerchio
' (draw_cell → cell_glyph → draw_glyph → draw_cell) si chiude e il wasm muore con
' `RangeError: Maximum call stack size exceeded` alla prima scritta. Questo test tocca
' ESATTAMENTE quel percorso (testo a coordinate pixel con la pagina accesa); sul nativo il
' glifo è SDL_ttf e il ciclo non esiste, quindi il test passa su tutte e quattro le gambe.
'
' L'oracolo NON legge pixel di lettere: i glifi sono diversi fra bitmap a celle e TTF.
' Verifica che il programma COMPLETI e produca l'uscita: una regressione del ciclo si vede
' come assenza di output (wasm abortisce), non come colore sbagliato.
' EXPECT: drawtext-ok
IMPORT GRAPHICS

SCREEN 12
CLS 0
DRAW TEXT "GMBASIC", 8, 8
DRAW TEXT "riga 2", 8, 26, 14
DOEVENTS

' Solo DOPO aver chiuso la pagina: così l'uscita non dipende dal ramo di instradamento
' di PRINT a schermo acceso (divergenza preesistente fra le gambe, dichiarata nella guida).
SCREEN 0
PRINT "drawtext-ok"
