' MiniTest ISAM — lo STESSO file .isdb è leggibile dalle 4 gambe.
' parity4 esegue le gambe in sequenza nella stessa cartella: la prima crea il file, le
' altre lo rileggono. Con due motori (C# su IL/PCode e C su VM-C/C99) l'encoding delle
' chiavi numeriche era diverso e SEEK/GET fallivano sul file dell'altra gamba; ora c'è UN
' solo motore (C) e il file è lo stesso per tutte.
' EXPECT: count=  3|seek=  2|first=000000000001/ 1|last=000000000003/ 3
IMPORT IO
IMPORT ISAM

TYPE R
  K AS STRING * 12
  V AS LONG
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  MKDIR W
  DIM path AS STRING = W + "/crossleg.isdb"
  DIM r AS R

  IF NOT IO.FILEEXISTS(path) THEN
    ISAM OPEN path OF R ALIAS X INDEXED BY K
    r.K = "000000000001" : r.V = 1 : ISAM APPEND X, r
    r.K = "000000000002" : r.V = 2 : ISAM APPEND X, r
    r.K = "000000000003" : r.V = 3 : ISAM APPEND X, r
    ISAM CLOSE X
  END IF

  ISAM OPEN path OF R ALIAS X INDEXED BY K
  PRINT "count= " + CONVERSIONS.CSTR(ISAM.LASTREC(X))

  ISAM SEEK X, "000000000002"
  IF ISAM.FOUND(X) THEN ISAM GET X, r
  PRINT "seek= " + CONVERSIONS.CSTR(r.V)

  ISAM GO X, TOP
  ISAM GET X, r
  PRINT "first=" + r.K + "/" + CONVERSIONS.CSTR(r.V)

  ISAM GO X, BOTTOM
  ISAM GET X, r
  PRINT "last=" + r.K + "/" + CONVERSIONS.CSTR(r.V)

  ISAM CLOSE X
END SUB
