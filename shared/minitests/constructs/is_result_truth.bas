' MiniTest CONSTRUCTS — il risultato di un test di tipo `IS` è la VERITÀ BASIC (-1/0),
' anche quando entra in un confronto, in aritmetica o in una condizione.
'
' Regressioni coperte (2026-12-01):
'  - `(r IS INTEGER) = 1` su IL: il test di tipo lasciava un `bool` CLR (0/1) e
'    `EmitDoubleArgument` ne saltava la conversione perché `x IS <TypeExpr>` era
'    classificato come "IS non-tipo" → `ceq` bool/double = IL invalido, ILOptim
'    rifiutava l'import ("typeL == typeR", CompareInst). Ora: -1/0 come la verità.
'  - `(n IS INTEGER) + 0` / `* 2` davano 1 / 2 su IL (bool) e -1 / -2 sulle gambe C.
'  - `IF <DATA> THEN` su IL: il DateTime restava grezzo davanti al `brfalse` e ILOptim
'    falliva l'import ("Const.CreateZero"). La verità di una DATA è il SERIALE ≠ 0
'    (DATA vuota = 0 = falso).
'
' EXPECT: m1=-1|m2= 0|m3= 0|m4=-1|m5=-1|m6=-2|m7=-1|m8= 0|m9= 1|a=true|b=false|c=true|d=true|e= 1|w= 0
IMPORT DATETIME

SUB Main()
  DIM r AS DATE
  r = CTOD("2026-11-30")
  DIM e AS DATE
  DIM n AS DOUBLE
  n = 1.5

  ' (1-4) il test di tipo è una VERITÀ (-1 vero / 0 falso), non un 1/0 CLR
  PRINT "m1="; (r IS INTEGER) = 0
  PRINT "m2="; (r IS INTEGER) = 1
  PRINT "m3="; (n IS INTEGER) = 1
  PRINT "m4="; (n IS INTEGER) = -1

  ' (5-6) aritmetica sul risultato: -1, non 1
  PRINT "m5="; (n IS INTEGER) + 0
  PRINT "m6="; (n IS INTEGER) * 2

  ' (7-8) DATA valorizzata = vero, DATA vuota = falso
  PRINT "m7="; (r IS DATE) + 0
  PRINT "m8="; (e IS DATE) + 0

  ' (9) AND bitwise con la verità
  PRINT "m9="; (n IS INTEGER) AND 1

  ' (10) condizione su una DATA (verità = seriale ≠ 0)
  IF r THEN PRINT "a=true" ELSE PRINT "a=false"
  IF e THEN PRINT "b=true" ELSE PRINT "b=false"
  IF NOT e THEN PRINT "c=true" ELSE PRINT "c=false"
  DIM t AS DATETIME
  t = DATETIME.DATESERIAL(2026, 1, 2) + DATETIME.TIMESERIAL(3, 4, 5)
  IF t THEN PRINT "d=true" ELSE PRINT "d=false"

  ' (11) WHILE su una DATA: un giro solo (poi la DATA diventa seriale 0 → falso)
  DIM w AS DATE
  w = CTOD("2026-12-25")
  DIM k AS INTEGER
  WHILE w
    k = k + 1
    w = 0
  WEND
  PRINT "e="; k
  PRINT "w="; CDBL(w)
END SUB
