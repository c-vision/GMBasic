' MiniTest DBF — SCOPE (ALL/NEXT/REST/RECORD) su COPY/SORT/TOTAL/APPEND FROM.
' Clipper ammette <scope> su questi comandi: ALL (default) dal primo record, NEXT n/REST
' dal record CORRENTE, RECORD n solo quel record fisico. NEXT conta i record ESAMINATI
' (visibili), non i match del FOR. APPEND FROM applica lo scope al file SORGENTE.
' EXPECT: c1= 2|c2= 3|c3= 1|s1= 3|s2= 1|t1= 3|t2= 1|a1= 2|a2= 6|a3= 1|c4= 2|a4= 2
IMPORT DBF
IMPORT IO

TYPE TR
  N AS LONG
  K AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    DIM src AS STRING
    DIM idx AS STRING
    p = "/tmp/gmb_mt_range.dbf"
    src = "/tmp/gmb_mt_range_src.dbf"
    idx = "/tmp/gmb_mt_range.ntx"
    KILL p
    KILL src
    KILL idx
    DBF CREATE p FROM TYPE TR
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {N: 1, K: 1}
    DBF APPEND RECORD {N: 2, K: 2}
    DBF APPEND RECORD {N: 3, K: 3}
    DBF APPEND RECORD {N: 4, K: 4}
    DBF APPEND RECORD {N: 5, K: 5}
    DBF APPEND RECORD {N: 6, K: 6}

    ' --- COPY: NEXT dal corrente, REST dal corrente, RECORD fisico
    DBF GO 3
    DBF COPY TO "/tmp/gmb_mt_range_c1.dbf" NEXT 2
    DBF GO 4
    DBF COPY TO "/tmp/gmb_mt_range_c2.dbf" REST
    DBF COPY TO "/tmp/gmb_mt_range_c3.dbf" RECORD 2

    ' --- SORT: stesso scope sul file SORGENTE
    DBF GO 2
    DBF SORT TO "/tmp/gmb_mt_range_s1.dbf" ON N NEXT 3
    DBF SORT TO "/tmp/gmb_mt_range_s2.dbf" ON N RECORD 5

    ' --- TOTAL (indice attivo): NEXT 3 e RECORD 4
    DBF INDEX ON K TO idx
    DBF SET ORDER TO 1
    DBF GO TOP
    DBF TOTAL ON K TO "/tmp/gmb_mt_range_t1.dbf" FIELDS N NEXT 3
    DBF TOTAL ON K TO "/tmp/gmb_mt_range_t2.dbf" FIELDS N RECORD 4
    DBF SET ORDER TO 0

    ' --- APPEND FROM: lo scope vale per il file SORGENTE
    DBF COPY TO src
    DBF CREATE "/tmp/gmb_mt_range_a1.dbf" FROM TYPE TR
    DBF USE "/tmp/gmb_mt_range_a1.dbf" ALIAS A1 EXCLUSIVE NEW
    DBF APPEND FROM src NEXT 2
    DBF CREATE "/tmp/gmb_mt_range_a2.dbf" FROM TYPE TR
    DBF USE "/tmp/gmb_mt_range_a2.dbf" ALIAS A2 EXCLUSIVE NEW
    DBF APPEND FROM src REST
    DBF CREATE "/tmp/gmb_mt_range_a3.dbf" FROM TYPE TR
    DBF USE "/tmp/gmb_mt_range_a3.dbf" ALIAS A3 EXCLUSIVE NEW
    DBF APPEND FROM src RECORD 3

    ' --- NEXT + FOR: conta i 4 esaminati, copia i soli N > 2 (rec 3,4)
    DBF SELECT D
    DBF GO 1
    DBF COPY TO "/tmp/gmb_mt_range_c4.dbf" NEXT 4 FOR N > 2
    ' --- APPEND FROM NEXT + FOR sulla sorgente
    DBF CREATE "/tmp/gmb_mt_range_a4.dbf" FROM TYPE TR
    DBF USE "/tmp/gmb_mt_range_a4.dbf" ALIAS A4 EXCLUSIVE NEW
    DBF APPEND FROM src NEXT 4 FOR N > 2

    DBF USE "/tmp/gmb_mt_range_c1.dbf" ALIAS C1 NEW
    PRINT "c1="; STR(DBF.LASTREC())
    DBF USE "/tmp/gmb_mt_range_c2.dbf" ALIAS C2 NEW
    PRINT "c2="; STR(DBF.LASTREC())
    DBF USE "/tmp/gmb_mt_range_c3.dbf" ALIAS C3 NEW
    PRINT "c3="; STR(DBF.LASTREC())
    DBF USE "/tmp/gmb_mt_range_s1.dbf" ALIAS S1 NEW
    PRINT "s1="; STR(DBF.LASTREC())
    DBF USE "/tmp/gmb_mt_range_s2.dbf" ALIAS S2 NEW
    PRINT "s2="; STR(DBF.LASTREC())
    DBF USE "/tmp/gmb_mt_range_t1.dbf" ALIAS T1 NEW
    PRINT "t1="; STR(DBF.LASTREC())
    DBF USE "/tmp/gmb_mt_range_t2.dbf" ALIAS T2 NEW
    PRINT "t2="; STR(DBF.LASTREC())
    DBF USE "/tmp/gmb_mt_range_a1.dbf" ALIAS A1X NEW
    PRINT "a1="; STR(DBF.LASTREC())
    DBF USE "/tmp/gmb_mt_range_a2.dbf" ALIAS A2X NEW
    PRINT "a2="; STR(DBF.LASTREC())
    DBF USE "/tmp/gmb_mt_range_a3.dbf" ALIAS A3X NEW
    PRINT "a3="; STR(DBF.LASTREC())
    DBF USE "/tmp/gmb_mt_range_c4.dbf" ALIAS C4 NEW
    PRINT "c4="; STR(DBF.LASTREC())
    DBF USE "/tmp/gmb_mt_range_a4.dbf" ALIAS A4X NEW
    PRINT "a4="; STR(DBF.LASTREC())

    DBF CLOSE DATABASES
    KILL p
    KILL src
    KILL idx
    KILL "/tmp/gmb_mt_range_c1.dbf"
    KILL "/tmp/gmb_mt_range_c2.dbf"
    KILL "/tmp/gmb_mt_range_c3.dbf"
    KILL "/tmp/gmb_mt_range_c4.dbf"
    KILL "/tmp/gmb_mt_range_s1.dbf"
    KILL "/tmp/gmb_mt_range_s2.dbf"
    KILL "/tmp/gmb_mt_range_t1.dbf"
    KILL "/tmp/gmb_mt_range_t2.dbf"
    KILL "/tmp/gmb_mt_range_a1.dbf"
    KILL "/tmp/gmb_mt_range_a2.dbf"
    KILL "/tmp/gmb_mt_range_a3.dbf"
    KILL "/tmp/gmb_mt_range_a4.dbf"
END SUB
