' MiniTest ISAM — SORT TO multi-chiave (G asc, N desc, ID asc), FOR e BACKUP.
' Il motore C ordinava su UN SOLO campo: chiavi secondarie e flag /D venivano persi in
' silenzio; BACKUP su VM/C era un no-op (nessun handler). Ora il sort multi-campo è
' nell'engine C (gmb_db_isam_sort_to_multi, ordine fisico verificato dal selfcheck C
' isam_hdr_selfcheck) e BACKUP fa uno snapshot in un file.
' EXPECT: tot=  5|all=  5|for=  2|bk=-1
IMPORT IO
IMPORT ISAM

TYPE R
  ID AS STRING * 4
  G AS STRING * 8
  N AS LONG
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  MKDIR W
  DIM src AS STRING = W + "/sm.isdb"
  DIM dst AS STRING = W + "/sm_sorted.isdb"
  DIM dst2 AS STRING = W + "/sm_for.isdb"
  DIM bk AS STRING = W + "/sm_backup.isdb"
  ON ERROR RESUME NEXT
  KILL src
  KILL dst
  KILL dst2
  KILL bk
  ON ERROR GOTO 0

  ISAM OPEN src OF R ALIAS T INDEXED BY ID
  DIM r AS R
  r.ID = "B1" : r.G = "Roma"   : r.N = 2 : ISAM APPEND T, r
  r.ID = "A1" : r.G = "Roma"   : r.N = 1 : ISAM APPEND T, r
  r.ID = "A2" : r.G = "Milano" : r.N = 3 : ISAM APPEND T, r
  r.ID = "C1" : r.G = "Milano" : r.N = 1 : ISAM APPEND T, r
  r.ID = "A3" : r.G = "Roma"   : r.N = 1 : ISAM APPEND T, r

  ISAM SORT TO dst ON T ON G, N / D, ID
  ISAM SORT TO dst2 ON T ON G, N / D, ID FOR N > 1

  ISAM BACKUP T TO bk

  PRINT "tot= " + CONVERSIONS.CSTR(ISAM.LASTREC(T))

  ISAM OPEN dst OF R ALIAS S1 INDEXED BY ID
  PRINT "all= " + CONVERSIONS.CSTR(ISAM.LASTREC(S1))
  ISAM CLOSE S1

  ISAM OPEN dst2 OF R ALIAS S2 INDEXED BY ID
  PRINT "for= " + CONVERSIONS.CSTR(ISAM.LASTREC(S2))
  ISAM CLOSE S2

  IF IO.FILEEXISTS(bk) THEN PRINT "bk=-1" ELSE PRINT "bk= 0"
  ISAM CLOSE T

  KILL src
  KILL dst
  KILL dst2
  KILL bk
END SUB
