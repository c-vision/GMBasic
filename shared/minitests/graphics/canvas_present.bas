' MiniTest: la PAGINA GRAFICA viene PRESENTATA al confine di frame (DOEVENTS).
' In headless è la faccia no-op dichiarata dal profilo; nel browser (wasm, --ui canvas)
' è il frame che il <canvas> dipinge. L'output del PROGRAMMA non cambia: il present è
' un canale separato (stderr/lato browser), quindi l'oracolo resta questo.
' EXPECT: 4|15|7|canvas-ok
IMPORT GRAPHICS

SCREEN 12
CLS 4
LINE (10, 10)-(50, 50), 15
LINE -(80, 50), 15
PSET (100, 100), 7
DIM a, b, c
a = GRAPHICS.POINT(0, 0)
b = GRAPHICS.POINT(80, 50)
c = GRAPHICS.POINT(100, 100)
DOEVENTS
SCREEN 0
PRINT a
PRINT b
PRINT c
PRINT "canvas-ok"
