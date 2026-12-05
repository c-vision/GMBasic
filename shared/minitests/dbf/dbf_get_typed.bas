' MiniTest DBF — DBF GET su una variabile UDT TIPIZZATA (`DIM g AS Row`).
' La forma late-binding (variabile non dichiarata) è coperta da dbf_get_var.bas; qui la
' variabile è un TYPE, quindi i campi sono MEMBRI veri della struct: senza riempimento esplicito
' `g.Nome` restava vuoto su VM/C e C99Native (OP_LOAD_MEMBER legge "__m<sid>"; l'emitter C99 non
' emetteva nulla), mentre IL/PCode li riempivano.
' Path ASSOLUTI (/tmp): la CWD differisce fra i backend. Il MiniTest è il proprio oracolo.
' EXPECT: id1= 7 nome1=Mario|id2= 8 nome2=Luigi|rec= 2
IMPORT DBF
IMPORT IO

TYPE TRiga
    ID AS INTEGER
    Nome AS STRING * 20
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_get_typed.dbf"
    KILL p
    DBF CREATE p FROM TYPE TRiga
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 7, Nome: "Mario"}
    DBF APPEND RECORD {ID: 8, Nome: "Luigi"}
    DBF GO TOP
    DIM g AS TRiga
    DBF GET g
    PRINT "id1="; STR(g.ID); " nome1="; g.Nome; "|";
    DBF SKIP 1
    DBF GET g
    PRINT "id2="; STR(g.ID); " nome2="; g.Nome; "|";
    PRINT "rec="; DBF.LASTREC()
    DBF CLOSE DATABASES
END SUB
