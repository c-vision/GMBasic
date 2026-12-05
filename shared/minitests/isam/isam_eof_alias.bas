' MiniTest ISAM — EOF/BOF/FOUND/RECNO con l'ALIAS esplicito.
' Su C99Native `ISAM.EOF(alias)` finiva su gmb_file_eof(<valore dell'alias>) perché il
' dispatcher dei builtin provava la riga generica (IO/DBF, stesso TokenKind) PRIMA di
' quella "ISAM": un `WHILE NOT ISAM.EOF(X)` non entrava MAI nel ciclo (scansione vuota,
' FOUND sempre falso) mentre IL/PCode/VM-C funzionavano.
' EXPECT: eof_top= 0|rec1= 1|tot= 6|eof_end=-1|found2=-1|recno= 2
IMPORT IO
IMPORT ISAM

TYPE R
  K AS STRING * 4
  V AS LONG
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  KILL W + "/isam_eof_alias.isdb"
  ON ERROR GOTO 0
  MKDIR W
  ISAM OPEN W + "/isam_eof_alias.isdb" OF R ALIAS IX INDEXED BY K

  DIM r AS R
  DIM k AS LONG
  FOR k = 1 TO 3
    r.K = FORMAT(k, "0000")
    r.V = k
    ISAM APPEND IX, r
  NEXT

  ISAM GO IX, TOP
  PRINT "eof_top="; ISAM.EOF(IX)
  ISAM GET IX, r
  PRINT "rec1="; r.V

  DIM tot AS LONG
  tot = 0
  ISAM GO IX, TOP
  WHILE NOT ISAM.EOF(IX)
    ISAM GET IX, r
    tot = tot + r.V
    ISAM SKIP IX
  WEND
  PRINT "tot="; tot
  PRINT "eof_end="; ISAM.EOF(IX)

  ISAM SEEK IX, "0002"
  PRINT "found2="; ISAM.FOUND(IX)
  PRINT "recno="; ISAM.RECNO(IX)
  ISAM CLOSE IX
END SUB
