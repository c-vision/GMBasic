' MiniTest SPEED — record PIU' GRANDE del buffer di GET: il record JSON supera i
' 16 KB, quindi la GET non deve troncarlo (prima C99Native leggeva in un buffer fisso
' da 16 KB e il campo lungo tornava tagliato, mentre IL/PCode/VM-C lo restituivano
' intero). Il marcatore "Z" al byte 19000 prova che si arriva OLTRE il taglio.
' EXPECT: len=  20000|marca=  19000|seek=  1
IMPORT IO
IMPORT SPEED

TYPE Doc
  ID AS LONG
  Testo AS STRING * 20000
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/longrec_db", TRUE
  ON ERROR GOTO 0
  MKDIR W
  SPEED OPEN W + "/longrec_db" ALIAS D
  SPEED USE "T" FROM D OF Doc ALIAS T INDEXED BY ID

  ' 20000 byte: crescita geometrica, poi marcatore al byte 19000.
  DIM s AS STRING = "x"
  DIM i AS LONG
  FOR i = 1 TO 15
    s = s + s
  NEXT
  s = LEFT$(s, 18999) + "Z" + RIGHT$(s, 1000)
  s = LEFT$(s, 20000)

  DIM r AS Doc
  r.ID = 1 : r.Testo = s : SPEED PUT T, r
  r.ID = 2 : r.Testo = "corto" : SPEED PUT T, r

  r.ID = 0
  r.Testo = ""
  SPEED SEEK T, 1
  SPEED GET T, r
  PRINT "len= " + CONVERSIONS.CSTR(LEN(r.Testo))
  PRINT "marca= " + CONVERSIONS.CSTR(INSTR(r.Testo, "Z"))
  PRINT "seek= " + CONVERSIONS.CSTR(r.ID)
  SPEED CLOSE DATABASES
END SUB
