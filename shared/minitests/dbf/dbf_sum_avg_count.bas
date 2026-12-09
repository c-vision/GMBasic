' MiniTest DBF — SUM / AVERAGE / COUNT (Clipper) su tutte le gambe.
' Espressioni valutate PER RECORD dal motore C (campo nudo e aritmetica sui campi),
' scope ALL/NEXT/REST/FOR/WHILE, SET DELETED rispettato.
' EXPECT: s1= 60 |s2= 200 |a1= 20 |c1= 3 |f1= 50 |w1= 30 |n1= 30 |r1= 50 |a2= 25 |c2= 1 |c3= 2 |c4= 3 |x= 140 |e1= 0 |e2= 0 |e3= 0 |g1= 50 |g2= 2 |g3= 60
IMPORT DBF
IMPORT IO

TYPE TAcc
    N AS LONG
    Q AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_accum.dbf"
    KILL p

    DBF CREATE p FROM TYPE TAcc
    DBF USE p ALIAS A EXCLUSIVE NEW
    DBF APPEND RECORD {N: 10, Q: 2}
    DBF APPEND RECORD {N: 20, Q: 3}
    DBF APPEND RECORD {N: 30, Q: 4}

    DBF SUM N, N * Q TO s1, s2
    DBF AVERAGE N TO a1
    DBF COUNT TO c1

    DBF SUM N TO f1 FOR N > 10
    DBF SUM N TO w1 WHILE N < 30
    DBF SUM N TO n1 NEXT 2
    DBF GO 2
    DBF SUM N TO r1 REST
    DBF AVERAGE N TO a2 FOR N >= 20
    DBF COUNT TO c2 FOR N = 20
    DBF SUM N * Q TO x FOR N <> 20

    ' SET FILTER: lo scope rispetta il filtro attivo (via skip del motore).
    DBF SET FILTER TO N >= 20
    DBF SUM N TO g1
    DBF COUNT TO g2
    DBF SET FILTER TO
    DBF SUM N TO g3

    DBF GO 1
    DBF DELETE
    DBF SET DELETED ON
    DBF COUNT TO c3
    DBF SET DELETED OFF
    DBF COUNT TO c4

    DBF SUM N TO e1 FOR N > 100
    DBF AVERAGE N TO e2 FOR N > 100
    DBF COUNT TO e3 FOR N > 100

    PRINT "s1="; s1; "|s2="; s2; "|a1="; a1; "|c1="; c1; "|f1="; f1; "|w1="; w1; "|n1="; n1; "|r1="; r1; "|a2="; a2; "|c2="; c2; "|c3="; c3; "|c4="; c4; "|x="; x; "|e1="; e1; "|e2="; e2; "|e3="; e3; "|g1="; g1; "|g2="; g2; "|g3="; g3

    DBF CLOSE
    KILL p
END SUB
