' MiniTest DBF — scope di DELETE/RECALL: ALL / NEXT / REST / FOR / WHILE / RECORD.
' Clipper: WHILE si FERMA al primo record che non soddisfa (non "salta" come FOR);
' NEXT n parte dal record corrente; REST va dal corrente a EOF; ALL dall'inizio.
' EXPECT: wi= 2|ra= 3|next2= 1|ra2= 3|all0= 0|ra3= 3|rest= 1|ra4= 3|forn= 1|ra5= 3|rec3= 2
IMPORT DBF
IMPORT IO

TYPE TS
  N AS LONG
END TYPE

FUNCTION CountVis() AS LONG
    DIM c AS LONG
    c = 0
    DBF SET DELETED ON
    DBF GO TOP
    DO WHILE NOT DBF.EOF()
        c = c + 1
        DBF SKIP
    LOOP
    DBF SET DELETED OFF
    RETURN c
END FUNCTION

SUB Main()
    DIM p AS STRING
    DIM n AS LONG
    p = "/tmp/gmb_mt_sdel.dbf"
    KILL p
    DBF CREATE p FROM TYPE TS
    DBF USE p ALIAS S EXCLUSIVE NEW
    DBF APPEND RECORD {N: 10}
    DBF APPEND RECORD {N: 50}
    DBF APPEND RECORD {N: 20}

    ' --- WHILE: cancella solo il primo (10<30), si ferma a 50
    DBF GO TOP
    DBF DELETE WHILE N < 30
    n = CountVis()
    PRINT "wi="; n
    DBF RECALL ALL
    n = CountVis()
    PRINT "ra="; n

    ' --- NEXT 2 dal top
    DBF GO TOP
    DBF DELETE NEXT 2
    n = CountVis()
    PRINT "next2="; n
    DBF RECALL ALL
    n = CountVis()
    PRINT "ra2="; n

    ' --- ALL
    DBF DELETE ALL
    n = CountVis()
    PRINT "all0="; n
    DBF RECALL ALL
    n = CountVis()
    PRINT "ra3="; n

    ' --- REST dal secondo record
    DBF GO 2
    DBF DELETE REST
    n = CountVis()
    PRINT "rest="; n
    DBF RECALL ALL
    n = CountVis()
    PRINT "ra4="; n

    ' --- FOR: cancella N<30 (1 e 3), senza fermarsi a 50
    DBF DELETE FOR N < 30
    n = CountVis()
    PRINT "forn="; n
    DBF RECALL ALL
    n = CountVis()
    PRINT "ra5="; n

    ' --- RECORD 3
    DBF DELETE RECORD 3
    n = CountVis()
    PRINT "rec3="; n
    DBF CLOSE
    KILL p
END SUB
