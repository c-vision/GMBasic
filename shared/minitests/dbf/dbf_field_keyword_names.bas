' MiniTest DBF — campi con nome di KEYWORD-FUNZIONE (VAL, LEN) usati nudi.
' Un nome nudo coincide con un builtin ma SENZA parentesi: non è una chiamata né un
' riferimento di prima classe, è un CAMPO dell'area DBF attiva. Prima PCode/VM-C
' emettevano una closure ("ClosureData"), IL lanciava "callback 'VAL' non compilato".
' EXPECT: v= 77|s=abc|n= 80
IMPORT DBF
TYPE TV
  VAL AS LONG
  LEN AS STRING * 5
END TYPE
SUB Main()
  DIM p AS STRING
  p = "/tmp/gmb_p_val.dbf"
  KILL p
  DBF CREATE p FROM TYPE TV
  DBF USE p ALIAS V EXCLUSIVE NEW
  DBF APPEND RECORD {VAL: 77, LEN: "abc"}
  DBF GO TOP
  PRINT "v="; VAL
  PRINT "s="; LEN
  PRINT "n="; VAL + 3
  DBF CLOSE
  KILL p
END SUB
