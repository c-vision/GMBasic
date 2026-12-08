' MiniTest DBF — APPEND FROM rispetta SET DELETED (globale) e FOR sulla sorgente.
' SET DELETED OFF (default): i record cancellati della SORGENTE vengono copiati;
' SET DELETED ON: esclusi. FOR filtra sempre per condizione (sulla sorgente).
' EXPECT: off= 3|on= 2|fort= 1
IMPORT DBF
IMPORT IO

TYPE TA
  ID AS LONG
  N AS LONG
END TYPE

SUB Main()
    DIM ps AS STRING
    DIM d1 AS STRING
    DIM d2 AS STRING
    DIM d3 AS STRING
    ps = "/tmp/gmb_mt_apv_src.dbf"
    d1 = "/tmp/gmb_mt_apv_1.dbf"
    d2 = "/tmp/gmb_mt_apv_2.dbf"
    d3 = "/tmp/gmb_mt_apv_3.dbf"
    KILL ps
    KILL d1
    KILL d2
    KILL d3
    DBF CREATE ps FROM TYPE TA
    DBF USE ps ALIAS S EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 1, N: 10}
    DBF APPEND RECORD {ID: 2, N: 20}
    DBF APPEND RECORD {ID: 3, N: 30}
    DBF GO 2
    DBF DELETE

    ' --- DELETED OFF: copia anche il cancellato (3 record)
    DBF SET DELETED OFF
    DBF CREATE d1 FROM TYPE TA
    DBF USE d1 ALIAS D1 EXCLUSIVE NEW
    DBF APPEND FROM ps
    PRINT "off="; DBF.LASTREC()

    ' --- DELETED ON: il cancellato non viene copiato (2 record)
    DBF SET DELETED ON
    DBF CREATE d2 FROM TYPE TA
    DBF USE d2 ALIAS D2 EXCLUSIVE NEW
    DBF APPEND FROM ps
    PRINT "on="; DBF.LASTREC()

    ' --- FOR sulla sorgente: solo N >= 30 (1 record)
    DBF SET DELETED OFF
    DBF CREATE d3 FROM TYPE TA
    DBF USE d3 ALIAS D3 EXCLUSIVE NEW
    DBF APPEND FROM ps FOR N >= 30
    PRINT "fort="; DBF.LASTREC()
    DBF CLOSE DATABASES
    KILL ps
    KILL d1
    KILL d2
    KILL d3
END SUB
