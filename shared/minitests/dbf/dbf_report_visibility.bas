' MiniTest DBF — REPORT FORM rispetta SET FILTER e SET DELETED.
' Il report (elenco dei campi per record, il form .frx non viene ancora interpretato) deve
' elencare i record VISIBILI nell'ordine attivo: con SET FILTER puo' mostrarne un sottoinsieme,
' con SET DELETED ON esclude i cancellati, con OFF li include.
' EXPECT: eq1=1|eq2=1
IMPORT DBF
IMPORT IO

TYPE TR
  ID AS LONG
  N AS LONG
  D AS STRING * 5
END TYPE

SUB Main()
    DIM p AS STRING
    DIM t1 AS STRING
    DIM t2 AS STRING
    DIM t AS STRING
    p = "/tmp/gmb_mt_repvis.dbf"
    t1 = "/tmp/gmb_mt_repvis_1.txt"
    t2 = "/tmp/gmb_mt_repvis_2.txt"
    KILL p
    KILL t1
    KILL t2
    DBF CREATE p FROM TYPE TR
    DBF USE p ALIAS R EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 1, N: 10, D: "r1"}
    DBF APPEND RECORD {ID: 2, N: 20, D: "r2"}
    DBF APPEND RECORD {ID: 3, N: 30, D: "r3"}
    DBF APPEND RECORD {ID: 4, N: 40, D: "r4"}
    DBF GO 2
    DBF DELETE

    ' --- filtro + cancellati nascosti: resta solo il record 4
    DBF SET DELETED ON
    DBF SET FILTER TO N >= 40
    DBF REPORT FORM "/tmp/gmb_mt_repvis.frx" TO FILE t1
    t = IO.READFILE(t1)
    IF t = "4 40 r4" + CHR(10) THEN
        PRINT "eq1=1"
    ELSE
        PRINT "eq1=0"
    END IF

    ' --- tutte le voci visibili (cancellato compreso, DELETED OFF)
    DBF SET FILTER TO ""
    DBF SET DELETED OFF
    DBF REPORT FORM "/tmp/gmb_mt_repvis.frx" TO FILE t2
    t = IO.READFILE(t2)
    IF t = "1 10 r1" + CHR(10) + "2 20 r2" + CHR(10) + "3 30 r3" + CHR(10) + "4 40 r4" + CHR(10) THEN
        PRINT "eq2=1"
    ELSE
        PRINT "eq2=0"
    END IF
    DBF CLOSE DATABASES
    KILL p
    KILL t1
    KILL t2
END SUB
