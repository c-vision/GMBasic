' MiniTest DBF — `DBF GET <var>` con la variabile dichiarata in un BLOCCO annidato
' (IF / DO WHILE), non al top del SUB. Il target va risolto dallo scope d'uso del blocco:
' cercandolo dal cursore del SymbolTable (scope della procedura) si creava un `r` duplicato
' AnyType, il GET scriveva lì e le letture `r.Campo` (simbolo del DIM) restavano vuote su IL
' (divergenza da PCode/VM-C/C99Native). Path ASSOLUTI (/tmp): la CWD differisce fra i backend.
' EXPECT: if=Mario| 7|loop= 15
IMPORT DBF
IMPORT IO

TYPE TBlk
    ID AS INTEGER
    Nome AS STRING * 10
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_get_block.dbf"
    KILL p
    DBF CREATE p FROM TYPE TBlk
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 7, Nome: "Mario"}
    DBF APPEND RECORD {ID: 8, Nome: "Luigi"}

    DBF GO TOP
    IF DBF.RECNO() = 1 THEN
        DIM r AS TBlk
        DBF GET r
        PRINT "if="; r.Nome; "|"; STR(r.ID)
    END IF

    DIM tot AS INTEGER
    tot = 0
    DBF GO TOP
    DO WHILE NOT DBF.EOF()
        IF DBF.RECNO() > 0 THEN
            DIM q AS TBlk
            DBF GET q
            tot = tot + q.ID
        END IF
        DBF SKIP 1
    LOOP
    PRINT "loop="; STR(tot)

    DBF CLOSE DATABASES
    KILL p
END SUB
