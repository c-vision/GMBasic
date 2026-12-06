' MiniTest DBF — SEEK su un indice NUMERICO (ID AS INTEGER).
' Copre i due formati che le gambe usano per INTEGER: IL 'I' (4 byte binari, chiave dell'indice
' binaria) e C99/VM-C 'N' (testo allineato a destra). FOUND() deve essere vero in entrambi.
' EXPECT: seek2= 2 /-1|top= 1|bottom= 3|seek9= 4 / 0
IMPORT DBF
IMPORT IO

TYPE TRec
    ID AS INTEGER
    Nome AS STRING * 10
END TYPE

SUB Main()
    DIM p AS STRING
    DIM n AS STRING
    p = "/tmp/gmb_mt_int_seek.dbf"
    n = "/tmp/gmb_mt_int_seek.ntx"
    KILL p
    KILL n
    DBF CREATE p FROM TYPE TRec
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 1, Nome: "B"}
    DBF APPEND RECORD {ID: 2, Nome: "C"}
    DBF APPEND RECORD {ID: 3, Nome: "A"}
    DBF INDEX ON ID TO n
    DBF SET ORDER TO 1
    DBF SEEK 2
    PRINT "seek2="; DBF.RECNO(); "/"; DBF.FOUND()
    DBF GO TOP
    PRINT "top="; DBF.RECNO()
    DBF GO BOTTOM
    PRINT "bottom="; DBF.RECNO()
    DBF SEEK 9
    PRINT "seek9="; DBF.RECNO(); "/"; DBF.FOUND()
    DBF CLOSE DATABASES
    KILL p
    KILL n
END SUB
