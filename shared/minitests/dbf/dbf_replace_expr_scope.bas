' MiniTest DBF — REPLACE con scope: il VALORE e' valutato PER RECORD.
' `REPLACE N WITH N * 10 ALL` deve dare 10,20,30 (non il valore calcolato una volta sola);
' NEXT n parte dal record corrente, REST arriva a EOF.
' EXPECT: a= 10|b= 20|c= 30|d= 20|e= 21|f= 32
IMPORT DBF
IMPORT IO

TYPE TZ
    N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_replexpr.dbf"
    KILL p
    DBF CREATE p FROM TYPE TZ
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {N: 1}
    DBF APPEND RECORD {N: 2}
    DBF APPEND RECORD {N: 3}

    ' Valore DIPENDENTE DAL RECORD: valutato per ogni record.
    DBF REPLACE N WITH N * 10 ALL
    DBF GO TOP
    PRINT "a="; STR(N)
    DBF SKIP 1
    PRINT "b="; STR(N)
    DBF SKIP 1
    PRINT "c="; STR(N)

    ' NEXT 2 dal record corrente (rec 3): tocca solo rec 3 (30->31)
    DBF REPLACE N WITH N + 1 NEXT 2
    DBF GO 2
    PRINT "d="; STR(N)

    ' REST dal rec 2: rec2 20->21 e rec3 31->32
    DBF REPLACE N WITH N + 1 REST
    DBF GO 2
    PRINT "e="; STR(N)
    DBF GO 3
    PRINT "f="; STR(N)

    DBF CLOSE DATABASES
    KILL p
END SUB
