' MiniTest ISAM — campo di testo MOLTO lungo (20000 byte su STRING * 25000).
' Supera i vecchi buffer fissi del CSV di APPEND (cella 1024, riga 16 KB): il valore
' deve arrivare intero nel motore e tornare intero con GET.
' EXPECT: len= 20000|marker= 19000|primo=-1
IMPORT IO
IMPORT ISAM

TYPE TBig
  K AS STRING * 12
  Testo AS STRING * 25000
END TYPE

SUB Main()
  DIM p AS STRING = "/tmp/gmb_mt_isam_big.isdb"
  ON ERROR RESUME NEXT
  KILL p
  ON ERROR GOTO 0
  ISAM OPEN p OF TBig ALIAS B INDEXED BY K

  ' 20000 byte: crescita geometrica, marcatore Z al byte 19000 (oltre i 16 KB).
  DIM s AS STRING = "a"
  DIM i AS LONG
  FOR i = 1 TO 15
    s = s + s
  NEXT
  s = LEFT$(s, 18999) + "Z" + RIGHT$(s, 1000)
  s = LEFT$(s, 20000)

  DIM r AS TBig
  r.K = FORMAT(1, "000000000000")
  r.Testo = s
  ISAM APPEND B, r

  r.Testo = ""
  ISAM GO B, TOP
  ISAM GET B, r
  PRINT "len="; LEN(r.Testo)
  PRINT "marker="; INSTR(r.Testo, "Z")
  PRINT "primo="; (LEFT$(r.Testo, 1) = "a")
  ISAM CLOSE B
  KILL p
END SUB
