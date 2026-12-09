' MiniTest DBF — condizioni FOR/WHILE con CHIAMATE a funzione (UPPER/LEN/...).
' Scoperto con un probe: il serializzatore C99 perdeva gli ARGOMENTI (`UPPER(K)` diventava
' il testo `UPPER` → campo inesistente → condizione sempre falsa) e quello IL lanciava
' "condizione scope 'BuiltinFunctionCallExpr' non serializzabile". Ora entrambi emettono
' `NOME(argomenti)` e tutte le gambe valutano per record.
' Record: 1:"a", 2:"b", 3:"A", 4:"c".
' EXPECT: vis= 2|n1= 10|n3= 30|loc= 4/-1
IMPORT DBF
IMPORT IO

TYPE TW
    K AS STRING * 3
    N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    DIM c AS LONG
    p = "/tmp/gmb_mt_funcond.dbf"
    KILL p
    DBF CREATE p FROM TYPE TW
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {K: "a", N: 1}
    DBF APPEND RECORD {K: "b", N: 2}
    DBF APPEND RECORD {K: "A", N: 3}
    DBF APPEND RECORD {K: "c", N: 4}

    ' --- DELETE con FOR su funzione: cancella "a" e "A" (2 record)
    DBF DELETE FOR UPPER(K) = "A"
    DBF SET DELETED ON
    DBF GO TOP
    c = 0
    DO WHILE NOT DBF.EOF()
        c = c + 1
        DBF SKIP 1
    LOOP
    PRINT "vis="; STR(c)

    ' --- REPLACE con FOR su funzione: N*10 sui due record "a"/"A" (cancellati inclusi)
    DBF SET DELETED OFF
    DBF REPLACE N WITH N * 10 FOR UPPER(K) = "A"
    DBF GO 1
    PRINT "n1="; STR(N)
    DBF GO 3
    PRINT "n3="; STR(N)

    ' --- LOCATE con funzione (case-insensitive)
    DBF LOCATE FOR UPPER(K) = "C"
    PRINT "loc="; STR(DBF.RECNO()); "/"; DBF.FOUND()

    DBF CLOSE DATABASES
    KILL p
END SUB
