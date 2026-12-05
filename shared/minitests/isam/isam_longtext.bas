' MiniTest ISAM — campo di testo LUNGO (900 byte su STRING * 1000).
' Il motore C troncava i campi di testo a 255 byte (parser di INSERT e buffer di
' lettura [256]): ora i buffer sono dimensionati dallo schema. Il marcatore "Z" al
' byte 500 prova che si arriva OLTRE il vecchio limite.
' EXPECT: len=  900|marker=  500|primo=  1
IMPORT IO
IMPORT ISAM

TYPE T
  K AS STRING * 12
  Testo AS STRING * 1000
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  KILL W + "/lt.isdb"
  ON ERROR GOTO 0
  MKDIR W
  ISAM OPEN W + "/lt.isdb" OF T ALIAS L INDEXED BY K

  ' 900 byte: crescita geometrica, marcatore Z al byte 500.
  DIM s AS STRING = "a"
  DIM i AS LONG
  FOR i = 1 TO 10
    s = s + s
  NEXT
  s = LEFT$(s, 499) + "Z" + RIGHT$(s, 1000)
  s = LEFT$(s, 900)

  DIM r AS T
  r.K = FORMAT(1, "000000000000")
  r.Testo = s
  ISAM APPEND L, r

  r.Testo = ""
  ISAM GO L, TOP
  ISAM GET L, r
  PRINT "len= " + CONVERSIONS.CSTR(LEN(r.Testo))
  PRINT "marker= " + CONVERSIONS.CSTR(INSTR(r.Testo, "Z"))
  DIM ok AS LONG
  ok = 0
  IF LEFT$(r.Testo, 1) = "a" THEN ok = 1
  PRINT "primo= " + CONVERSIONS.CSTR(ok)
  ISAM CLOSE L
END SUB
