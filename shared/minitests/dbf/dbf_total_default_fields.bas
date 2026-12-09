' MiniTest DBF — TOTAL ON senza FIELDS: somma TUTTI i campi NUMERICI (tranne la chiave).
' Clipper: se FIELDS e' omesso il gruppo somma ogni campo numerico del file; prima non
' veniva sommato nulla e il record del gruppo copiava i valori del PRIMO record di ciascun
' gruppo (A -> N=1,M=2 invece di N=4,M=6).
' EXPECT: a=A/ 4/ 6|b=B/ 5/ 6
IMPORT DBF
IMPORT IO

TYPE TT
    K AS STRING * 3
    N AS LONG
    M AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    DIM t AS STRING
    DIM idx AS STRING
    p = "/tmp/gmb_mt_totdef.dbf"
    t = "/tmp/gmb_mt_totdef_out.dbf"
    idx = "/tmp/gmb_mt_totdef.ntx"
    KILL p
    KILL t
    KILL idx
    DBF CREATE p FROM TYPE TT
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A", N: 1, M: 2}
    DBF APPEND RECORD {K: "A", N: 3, M: 4}
    DBF APPEND RECORD {K: "B", N: 5, M: 6}
    DBF INDEX ON K TO idx
    DBF SET ORDER TO 1
    DBF TOTAL ON K TO t
    DBF USE t ALIAS T NEW
    DBF GO TOP
    PRINT "a="; K; "/"; STR(N); "/"; STR(M)
    DBF SKIP 1
    PRINT "b="; K; "/"; STR(N); "/"; STR(M)
    DBF CLOSE DATABASES
    KILL p
    KILL t
    KILL idx
END SUB
