' EXPECT: x=01/03/2024 00:00:00|y=24/04/2024 00:00:00|done
'
' DATEADD con la DATA in una VARIABILE numerica (seriale OADate da CTOD).
' Il 3° argomento veniva lasciato double sullo stack IL mentre DateAdd(string, double,
' DateTime) esige DateTime → InvalidProgramException (rc 6) sulla gamba IL, mentre
' PCode/VM-C/C99Native funzionavano. Ora il 3° argomento è convertito a DateTime CLR
' quando inferito numerico (stessa regola di YEAR/MONTH/ISLEAPYEAR).
SUB Main()
  DIM a AS DOUBLE
  DIM b AS DOUBLE
  DIM n AS INTEGER
  a = CTOD("2024-01-01")
  b = CTOD("2024-03-15")
  n = 2
  PRINT "x="; DATEADD("m", n, a)
  PRINT "y="; DATEADD("d", 40, b)
  PRINT "done"
END SUB
