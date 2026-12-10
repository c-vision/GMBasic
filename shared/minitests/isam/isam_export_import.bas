' MiniTest ISAM — EXPORT/IMPORT AS JSON e CSV sul motore C (una sola implementazione
' per IL/PCode, VM/C e C99Native). Self-contained: crea i .isdb in work/.
' Due aree distinte per non duplicare la PK unica (A1/B2) nello stesso indice.
' EXPECT: countJ=  2|jrec= A1/alfa|jrec= B2/beta|countC=  2|crec= A1/alfa|crec= B2/beta
IMPORT IO
IMPORT ISAM

TYPE R
  ID AS STRING * 10
  V AS STRING * 20
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  MKDIR W
  DIM src AS STRING = W + "/isam_xi_src.isdb"
  DIM dstJ AS STRING = W + "/isam_xi_dstj.isdb"
  DIM dstC AS STRING = W + "/isam_xi_dstc.isdb"
  DIM js AS STRING = W + "/isam_xi.json"
  DIM cs AS STRING = W + "/isam_xi.csv"
  KILL src
  KILL dstJ
  KILL dstC
  KILL js
  KILL cs

  DIM r AS R
  ISAM OPEN src OF R ALIAS S INDEXED BY ID
  r.ID = "A1" : r.V = "alfa" : ISAM APPEND S, r
  r.ID = "B2" : r.V = "beta" : ISAM APPEND S, r
  ISAM EXPORT S TO js AS JSON
  ISAM EXPORT S TO cs AS CSV
  ISAM CLOSE S

  ISAM OPEN dstJ OF R ALIAS J INDEXED BY ID
  ISAM IMPORT J FROM js AS JSON
  PRINT "countJ= "; ISAM.LASTREC(J)
  ISAM GO J, TOP
  WHILE NOT ISAM.EOF(J)
    ISAM GET J, r
    PRINT "jrec= "; TRIM(r.ID); "/"; r.V
    ISAM SKIP J, 1
  WEND
  ISAM CLOSE J

  ISAM OPEN dstC OF R ALIAS C INDEXED BY ID
  ISAM IMPORT C FROM cs AS CSV
  PRINT "countC= "; ISAM.LASTREC(C)
  ISAM GO C, TOP
  WHILE NOT ISAM.EOF(C)
    ISAM GET C, r
    PRINT "crec= "; TRIM(r.ID); "/"; r.V
    ISAM SKIP C, 1
  WEND
  ISAM CLOSE C
END SUB
