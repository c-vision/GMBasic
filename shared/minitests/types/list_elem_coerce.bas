' MiniTest TYPES — assegnazione di un ELEMENTO di LISTA a una variabile tipata: la
' coercizione segue il TIPO DICHIARATO della variabile (canone IL/C99Native).
' Difetto corretto (chunk compiler C#, CompilerInferExpressionType):
'   `l(i)` su una LISTA non inferiva il tipo dell'elemento (InferredType) → EmitCoerceForTarget
'   non vedeva la DATA e NON emetteva CDBL: `DIM n AS DOUBLE : n = l(0)` (LIST OF DATETIME)
'   restava un DateTime su PCode/VM-C (PRINT/TYPENAME = data) contro il seriale OADate di
'   IL/C99Native (una variabile DOUBLE contiene un double). Ora `l(i)` inferisce l'ElementType
'   della ListType, come già avveniva per gli array nativi.
' EXPECT: d= 45293 :DOUBLE|i= 45293|n= 5|m= 7
SUB Main()
  DIM l AS LIST OF DATETIME
  l.Add(DATETIME.CTOD("2024-01-02"))
  DIM d AS DOUBLE
  d = l(0)
  PRINT "d="; d; ":"; TYPENAME(d)
  DIM i AS INTEGER
  i = l(0)
  PRINT "i="; i

  DIM li AS LIST OF INTEGER
  li.Add(5) : li.Add(7)
  DIM n AS DOUBLE
  n = li(0)
  PRINT "n="; n
  DIM m AS INTEGER
  m = li(1)
  PRINT "m="; m
END SUB
