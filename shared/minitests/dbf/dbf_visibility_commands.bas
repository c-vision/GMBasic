' MiniTest DBF — TOTAL / AGGREGATE / LIST rispettano SET DELETED e SET FILTER.
' Il record cancellato sparisce con SET DELETED ON; il filtro limita le righe visibili.
' TOTAL/AGGREGATE usano l'ordine attivo e la finestra visibile (non i record fisici).
' EXPECT: t1rows= 1|t1c=B|t1n= 60|aggrows= 1|lista=1|t2rows= 2|listb=1
IMPORT DBF
IMPORT IO

TYPE TV
  ID AS LONG
  C AS STRING * 5
  N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_vis2.dbf"
    KILL p
    KILL "/tmp/gmb_mt_vis2_t1.dbf"
    KILL "/tmp/gmb_mt_vis2_t2.dbf"
    KILL "/tmp/gmb_mt_vis2_ag.dbf"
    KILL "/tmp/gmb_mt_vis2_l1.txt"
    KILL "/tmp/gmb_mt_vis2_l2.txt"
    KILL "/tmp/gmb_mt_vis2.ntx"
    DBF CREATE p FROM TYPE TV
    DBF USE p ALIAS S EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 1, C: "A", N: 10}
    DBF APPEND RECORD {ID: 2, C: "A", N: 50}
    DBF APPEND RECORD {ID: 3, C: "B", N: 20}
    DBF APPEND RECORD {ID: 4, C: "B", N: 40}
    DBF GO 2
    DBF DELETE
    DBF INDEX ON C TO "/tmp/gmb_mt_vis2.ntx"
    DBF SET ORDER TO 1
    DBF SET DELETED ON
    DBF SET FILTER TO N >= 20

    ' --- TOTAL: visibili B/20 e B/40 -> un gruppo B con somma 60
    DBF TOTAL ON C TO "/tmp/gmb_mt_vis2_t1.dbf" FIELDS N
    DBF USE "/tmp/gmb_mt_vis2_t1.dbf" NEW ALIAS T1
    PRINT "t1rows="; STR(DBF.LASTREC())
    DBF GO TOP
    PRINT "t1c="; C
    PRINT "t1n="; STR(N)
    DBF SELECT S

    ' --- AGGREGATE: un solo gruppo visibile
    DBF AGGREGATE ON C TO "/tmp/gmb_mt_vis2_ag.dbf" COMPUTE SUM(N) AS SN, COUNT(*) AS CN
    DBF USE "/tmp/gmb_mt_vis2_ag.dbf" NEW ALIAS AG
    PRINT "aggrows="; STR(DBF.LASTREC())
    DBF SELECT S

    ' --- LIST: due righe visibili
    DBF LIST TO "/tmp/gmb_mt_vis2_l1.txt" FIELDS ID, C, N
    IF IO.READFILE("/tmp/gmb_mt_vis2_l1.txt") = "3 B 20" + CHR(10) + "4 B 40" + CHR(10) THEN
        PRINT "lista=1"
    ELSE
        PRINT "lista=0"
    END IF

    ' --- DELETED OFF (cancellato visibile) + filtro: gruppi A(50) e B(60)
    DBF SET DELETED OFF
    DBF TOTAL ON C TO "/tmp/gmb_mt_vis2_t2.dbf" FIELDS N
    DBF USE "/tmp/gmb_mt_vis2_t2.dbf" NEW ALIAS T2
    PRINT "t2rows="; STR(DBF.LASTREC())
    DBF SELECT S
    DBF LIST TO "/tmp/gmb_mt_vis2_l2.txt" FIELDS C, N
    IF IO.READFILE("/tmp/gmb_mt_vis2_l2.txt") = "A 50" + CHR(10) + "B 20" + CHR(10) + "B 40" + CHR(10) THEN
        PRINT "listb=1"
    ELSE
        PRINT "listb=0"
    END IF
    DBF CLOSE DATABASES
    KILL p
    KILL "/tmp/gmb_mt_vis2_t1.dbf"
    KILL "/tmp/gmb_mt_vis2_t2.dbf"
    KILL "/tmp/gmb_mt_vis2_ag.dbf"
    KILL "/tmp/gmb_mt_vis2_l1.txt"
    KILL "/tmp/gmb_mt_vis2_l2.txt"
    KILL "/tmp/gmb_mt_vis2.ntx"
END SUB
