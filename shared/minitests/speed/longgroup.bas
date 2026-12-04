' MiniTest SPEED — GROUP BY su valori LUNGHI: la chiave di gruppo non deve essere
' troncata. Prima ogni valore era copiato in `char part[128]` (e la chiave in 512 byte):
' due gruppi distinti piu' lunghi di 127 caratteri finivano in UN SOLO gruppo.
' EXPECT: gruppi=  2|somma=  3
IMPORT IO
IMPORT SPEED

TYPE Riga
  ID AS LONG
  G AS STRING * 600
END TYPE

TYPE Cnt
  N AS LONG
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/longgroup_db", TRUE
  ON ERROR GOTO 0
  MKDIR W
  SPEED OPEN W + "/longgroup_db" ALIAS D
  SPEED USE "T" FROM D OF Riga ALIAS T INDEXED BY ID

  DIM s AS STRING = "A"
  DIM i AS LONG
  FOR i = 1 TO 10
    s = s + s
  NEXT
  DIM g1 AS STRING
  DIM g2 AS STRING
  g1 = LEFT$(s, 600)
  ' Stesso prefisso di 575 caratteri, coda diversa: con il troncamento a 127
  ' (o a 512) i due valori diventano la STESSA chiave di gruppo.
  g2 = LEFT$(s, 575) + "BBBBBBBBBBBBBBBBBBBBBBBBB"

  DIM r AS Riga
  r.ID = 1 : r.G = g1 : SPEED PUT T, r
  r.ID = 2 : r.G = g2 : SPEED PUT T, r
  r.ID = 3 : r.G = g1 : SPEED PUT T, r

  DIM c() AS Cnt
  SPEED SELECT COUNT(*) AS N INTO c() OF Cnt FROM T GROUP BY T.G
  DIM n AS LONG
  n = 0 : IF UBOUND(c) >= 0 THEN n = UBOUND(c) + 1
  PRINT "gruppi= " + CONVERSIONS.CSTR(n)
  DIM tot AS LONG
  tot = 0
  FOR i = 0 TO n - 1
    tot = tot + c(i).N
  NEXT
  PRINT "somma= " + CONVERSIONS.CSTR(tot)
  SPEED CLOSE DATABASES
END SUB
