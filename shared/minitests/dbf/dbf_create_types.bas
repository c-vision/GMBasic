' MiniTest DBF — DBF CREATE ... FROM TYPE: schema FISICO identico sulle 4 gambe.
' Mappatura canonica tipo BASIC -> campo DBF: STRING*N -> C:N, INTEGER -> 'I'4,
' LONG -> 'N'10, DOUBLE -> 'B'8 (double binario), CURRENCY -> 'Y'8, BIT -> 'L'1.
' Prima INTEGER diventava 'N'10 su PCode/VM, 'I'4 su IL e 'N'18 su C99 (RECSIZE 9/15/23
' sullo stesso TYPE e valori DOUBLE/CURRENCY diversi). Il file e' creato dal motore C:
' qui si verifica che lo schema passato al motore sia lo stesso.
' EXPECT: sz= 41|i= 42|l= 1000000|d= 19.5|c= 12.34|b=-1
IMPORT DBF
IMPORT IO

TYPE TMIX
  S AS STRING * 10
  I AS INTEGER
  L AS LONG
  D AS DOUBLE
  C AS CURRENCY
  B AS BIT
END TYPE

SUB Main()
  DIM p AS STRING
  p = "/tmp/gmb_p_mix.dbf"
  KILL p
  DBF CREATE p FROM TYPE TMIX
  DBF USE p ALIAS M EXCLUSIVE NEW
  DBF APPEND RECORD {S: "x", I: 42, L: 1000000, D: 19.5, C: 12.34, B: TRUE}
  DBF GO TOP
  PRINT "sz="; DBF.RECSIZE()
  PRINT "i="; STR(I)
  PRINT "l="; STR(L)
  PRINT "d="; STR(D)
  PRINT "c="; STR(C)
  PRINT "b="; STR(B)
  DBF CLOSE
  KILL p
END SUB
