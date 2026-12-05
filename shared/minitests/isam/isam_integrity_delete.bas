' MiniTest ISAM — INTEGRITY dopo DELETE soft (senza PACK).
' DELETE è soft (il tombstone resta nell'indice per RECALL): il confronto
' header.ActiveRecordCount vs indice deve contare solo i record ATTIVI, altrimenti
' INTEGRITY dichiarava invalido un DB sano dopo qualunque DELETE (bug in C e C#).
' EXPECT: pre=  1|post=  1|lastrec=  7|recall=  8|pack=  1|after=  7
IMPORT IO
IMPORT ISAM

TYPE R
  K AS STRING * 12
  V AS LONG
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  KILL W + "/integ.isdb"
  ON ERROR GOTO 0
  MKDIR W
  ISAM OPEN W + "/integ.isdb" OF R ALIAS X INDEXED BY K

  DIM r AS R
  DIM i AS LONG
  DIM ok AS LONG
  FOR i = 1 TO 10
    r.K = FORMAT(i, "000000000000")
    r.V = i
    ISAM APPEND X, r
  NEXT

  DIM q AS STRING = CHR$(34)
  ok = 0
  IF INSTR(ISAM.INTEGRITY(X), q + "valid" + q + ":true") > 0 THEN ok = 1
  PRINT "pre= " + CONVERSIONS.CSTR(ok)

  ' 3 DELETE soft (2, 5, 8): nessun PACK
  DIM keys(3) AS STRING
  keys(0) = FORMAT(2, "000000000000")
  keys(1) = FORMAT(5, "000000000000")
  keys(2) = FORMAT(8, "000000000000")
  FOR i = 0 TO 2
    ISAM SEEK X, keys(i)
    ISAM DELETE X
  NEXT
  ok = 0
  IF INSTR(ISAM.INTEGRITY(X), q + "valid" + q + ":true") > 0 THEN ok = 1
  PRINT "post= " + CONVERSIONS.CSTR(ok)
  PRINT "lastrec= " + CONVERSIONS.CSTR(ISAM.LASTREC(X))

  ' RECALL del record corrente (8): torna attivo
  ISAM RECALL X
  PRINT "recall= " + CONVERSIONS.CSTR(ISAM.LASTREC(X))
  ' e di nuovo DELETE per PACK
  ISAM SEEK X, keys(2)
  ISAM DELETE X

  ISAM PACK X
  ok = 0
  IF INSTR(ISAM.INTEGRITY(X), q + "valid" + q + ":true") > 0 THEN ok = 1
  PRINT "pack= " + CONVERSIONS.CSTR(ok)
  PRINT "after= " + CONVERSIONS.CSTR(ISAM.LASTREC(X))
  ISAM CLOSE X
END SUB
