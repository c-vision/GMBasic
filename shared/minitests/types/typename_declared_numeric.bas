' MiniTest — TYPENAME di uno SCALARE NUMERICO DICHIARATO = "DOUBLE" (2026-12-16).
' Tutte e quattro le gambe rappresentano i numerici come double; il nome del tipo non
' dipende dalla dichiarazione (CURRENCY/INTEGER/LONG/BYTE/SBYTE/QUAD/UQUAD/SINGLE) né
' dal box CLR. Prima divergevano:
'   - IL: boxava il tipo CLR → CURRENCY (decimal), LONG (int64), BYTE (byte), SINGLE;
'   - PCode/VM-C: il CURRENCY è un decimal → "CURRENCY" su PCode e "DOUBLE" su VM-C
'     (stesso bytecode!);
'   - C99Native era già DOUBLE.
' Restano fuori (e hanno il loro oracolo separato):
'   - campo DBF NUDO late-binding di tipo Y → CURRENCY (dbf/bare_currency_y_print_str.bas);
'   - BIT → "BIT", DATA/ORA → "DATETIME", STRING → "STRING", collezioni/array/UDT;
'   - variabili VARIANTI/ANY → nome del VALORE a runtime (misc/typename.bas).
' EXPECT: cur=DOUBLE|sbyte=DOUBLE|quad=DOUBLE|uquad=DOUBLE|int=DOUBLE|long=DOUBLE|byte=DOUBLE|single=DOUBLE|elem=DOUBLE|fn=DOUBLE|cint=DOUBLE
FUNCTION CurFn() AS CURRENCY
  CurFn = 1.25
END FUNCTION
SUB Main()
  DIM c AS CURRENCY
  c = 1.5
  PRINT "cur="; TYPENAME(c)
  DIM s AS SBYTE
  s = -3
  PRINT "sbyte="; TYPENAME(s)
  DIM q AS QUAD
  q = 5
  PRINT "quad="; TYPENAME(q)
  DIM u AS UQUAD
  u = 7
  PRINT "uquad="; TYPENAME(u)
  DIM i AS INTEGER
  i = 5
  PRINT "int="; TYPENAME(i)
  DIM l AS LONG
  l = 5
  PRINT "long="; TYPENAME(l)
  DIM b AS BYTE
  b = 5
  PRINT "byte="; TYPENAME(b)
  DIM sg AS SINGLE
  sg = 1.5
  PRINT "single="; TYPENAME(sg)
  ' Elemento di un array tipizzato CURRENCY
  DIM arr(2) AS CURRENCY
  arr(0) = 1
  PRINT "elem="; TYPENAME(arr(0))
  ' Ritorno di una FUNCTION AS CURRENCY
  PRINT "fn="; TYPENAME(CurFn())
  ' Conversione CINT: il runtime IL restituiva un Int64 → "LONG"
  PRINT "cint="; TYPENAME(CINT(c))
END SUB
