' MiniTest ISAM — SET FILTER con letterali tra APICI SINGOLI (idioma SQL).
' Nel linguaggio l'apice singolo apre un COMMENTO: il testo del filtro veniva
' troncato e il filtro risultava SEMPRE FALSO (0 righe) senza errore, mentre il
' pushdown degli indici leggeva correttamente '...'. Ora il valutatore runtime
' normalizza '...' -> "..." (con '' = apice letterale) su tutte le gambe.
' EXPECT: single= 2|macro= 2|escape= 1|double= 1|literal= 1|total= 4
IMPORT ISAM

TYPE R
  ID AS STRING * 4
  CITY AS STRING * 16
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  KILL W + "/fq.isdb"
  ON ERROR GOTO 0
  MKDIR W
  ISAM OPEN W + "/fq.isdb" OF R ALIAS T INDEXED BY ID
  DIM r AS R
  r.ID = "A1" : r.CITY = "Roma"    : ISAM APPEND T, r
  r.ID = "A2" : r.CITY = "Roma"    : ISAM APPEND T, r
  r.ID = "B1" : r.CITY = "Milano"  : ISAM APPEND T, r
  r.ID = "C1" : r.CITY = "O'Brien" : ISAM APPEND T, r

  DIM n AS LONG
  DIM s AS STRING
  DIM q AS STRING = CHR$(34)

  ' 1. filtro scritto come stringa (idioma SQL)
  ISAM SET FILTER TO "CITY = 'Roma'" ON T
  ISAM GO T, TOP
  n = 0
  WHILE NOT ISAM.EOF(T)
    n = n + 1
    ISAM SKIP T, 1
  WEND
  PRINT "single=" + CONVERSIONS.CSTR(n)

  ' 2. filtro passato come macro &(s)
  s = "CITY = 'Roma'"
  ISAM SET FILTER TO &(s) ON T
  ISAM GO T, TOP
  n = 0
  WHILE NOT ISAM.EOF(T)
    n = n + 1
    ISAM SKIP T, 1
  WEND
  PRINT "macro=" + CONVERSIONS.CSTR(n)

  ' 3. apice letterale con escape SQL '' dentro il letterale
  s = "CITY = 'O''Brien'"
  ISAM SET FILTER TO &(s) ON T
  ISAM GO T, TOP
  n = 0
  WHILE NOT ISAM.EOF(T)
    n = n + 1
    ISAM SKIP T, 1
  WEND
  PRINT "escape=" + CONVERSIONS.CSTR(n)

  ' 4. stesso filtro costruito a runtime con le doppie virgolette BASIC
  s = "CITY = " + q + "O'Brien" + q
  ISAM SET FILTER TO &(s) ON T
  ISAM GO T, TOP
  n = 0
  WHILE NOT ISAM.EOF(T)
    n = n + 1
    ISAM SKIP T, 1
  WEND
  PRINT "double=" + CONVERSIONS.CSTR(n)

  ' 5. letterale BASIC con le virgolette interne raddoppiate
  ISAM SET FILTER TO "CITY = ""O'Brien""" ON T
  ISAM GO T, TOP
  n = 0
  WHILE NOT ISAM.EOF(T)
    n = n + 1
    ISAM SKIP T, 1
  WEND
  PRINT "literal=" + CONVERSIONS.CSTR(n)

  ' 6. filtro azzerato: tutti i record
  ISAM SET FILTER TO "" ON T
  ISAM GO T, TOP
  n = 0
  WHILE NOT ISAM.EOF(T)
    n = n + 1
    ISAM SKIP T, 1
  WEND
  PRINT "total=" + CONVERSIONS.CSTR(n)

  ISAM CLOSE T
END SUB
