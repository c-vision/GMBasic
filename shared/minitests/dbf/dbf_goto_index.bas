' MiniTest DBF — GO <n> e' il record FISICO n anche con un indice attivo.
' Clipper: GOTO n posiziona sul record n (non sull'n-esimo in ordine di indice); dopo il
' GOTO, SKIP si muove nell'ORDINE CONTROLLANTE a partire da quel record. Prima del fix
' le gambe divergevano: IL/C99/VM davano go1skip=1 (indice ripartiva dalla testa),
' PCode interpretava GO n come "n-esimo in indice" (go1=3).
' Record: 1=B, 2=C, 3=A → indice Nome: A(3), B(1), C(2).
' EXPECT: top= 3|skip1= 1|go1= 1|go1skip= 2|go2= 2|go2back= 1
IMPORT DBF
IMPORT IO

TYPE TR
    ID AS INTEGER
    Nome AS STRING * 10
END TYPE

SUB Main()
    DIM p AS STRING
    DIM idx AS STRING
    p = "/tmp/gmb_mt_goto.dbf"
    idx = "/tmp/gmb_mt_goto.ntx"
    KILL p
    KILL idx
    DBF CREATE p FROM TYPE TR
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 1, Nome: "B"}
    DBF APPEND RECORD {ID: 2, Nome: "C"}
    DBF APPEND RECORD {ID: 3, Nome: "A"}
    DBF INDEX ON Nome TO idx
    DBF SET ORDER TO 1

    DBF GO TOP
    PRINT "top="; DBF.RECNO()
    DBF SKIP 1
    PRINT "skip1="; DBF.RECNO()

    ' GO 1 = record fisico B; il SKIP successivo va a C (successore in indice)
    DBF GO 1
    PRINT "go1="; DBF.RECNO()
    DBF SKIP 1
    PRINT "go1skip="; DBF.RECNO()

    ' GO 2 = record fisico C; SKIP -1 torna a B
    DBF GO 2
    PRINT "go2="; DBF.RECNO()
    DBF SKIP -1
    PRINT "go2back="; DBF.RECNO()

    DBF CLOSE DATABASES
    KILL p
    KILL idx
END SUB
