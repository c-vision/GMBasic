' MiniTest DBF — scope di REPLACE: ALL / WHILE / FOR / NEXT / REST / RECORD.
' Default Clipper = solo il record corrente; WHILE si ferma al primo che non soddisfa,
' FOR salta i non soddisfacenti e continua, NEXT parte dal corrente, REST arriva a EOF.
' Valori iniziali 10, 50, 20.
' EXPECT: a1= 99|a2= 99|a3= 99|w1= 7|w2= 50|w3= 20|f1= 8|f2= 50|f3= 8|n1= 5|n2= 5|n3= 20|r1= 10|r2= 6|r3= 6|k1= 10|k2= 3|k3= 20
IMPORT DBF
IMPORT IO

TYPE TS
  N AS LONG
END TYPE

SUB Fill(path AS STRING)
    KILL path
    DBF CREATE path FROM TYPE TS
    DBF USE path EXCLUSIVE NEW
    DBF APPEND RECORD {N: 10}
    DBF APPEND RECORD {N: 50}
    DBF APPEND RECORD {N: 20}
END SUB

SUB Dump(prefix AS STRING)
    DIM v AS LONG
    DBF GO TOP
    v = N
    PRINT prefix; "1="; v
    DBF SKIP 1
    v = N
    PRINT prefix; "2="; v
    DBF SKIP 1
    v = N
    PRINT prefix; "3="; v
END SUB

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_srep_1.dbf"
    Fill(p)
    DBF REPLACE N WITH 99 ALL
    Dump("a")

    p = "/tmp/gmb_mt_srep_2.dbf"
    Fill(p)
    DBF GO TOP
    DBF REPLACE N WITH 7 WHILE N < 30
    Dump("w")

    p = "/tmp/gmb_mt_srep_3.dbf"
    Fill(p)
    DBF REPLACE N WITH 8 FOR N < 30
    Dump("f")

    p = "/tmp/gmb_mt_srep_4.dbf"
    Fill(p)
    DBF GO TOP
    DBF REPLACE N WITH 5 NEXT 2
    Dump("n")

    p = "/tmp/gmb_mt_srep_5.dbf"
    Fill(p)
    DBF GO 2
    DBF REPLACE N WITH 6 REST
    Dump("r")

    p = "/tmp/gmb_mt_srep_6.dbf"
    Fill(p)
    DBF REPLACE N WITH 3 RECORD 2
    Dump("k")
    DBF CLOSE DATABASES
    KILL "/tmp/gmb_mt_srep_1.dbf"
    KILL "/tmp/gmb_mt_srep_2.dbf"
    KILL "/tmp/gmb_mt_srep_3.dbf"
    KILL "/tmp/gmb_mt_srep_4.dbf"
    KILL "/tmp/gmb_mt_srep_5.dbf"
    KILL "/tmp/gmb_mt_srep_6.dbf"
END SUB
