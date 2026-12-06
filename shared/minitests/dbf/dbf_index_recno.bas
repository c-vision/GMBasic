' MiniTest DBF — INDEX ON STR(DBF.RECNO()): la chiave è il NUMERO del record.
' Il motore gestito lo faceva su PCode tramite un key provider dedicato; sul motore C la
' chiave RECNO() è ora gestita dal produttore canonico (DbfEngine_IsRecnoKeyExpression), quindi
' vale su tutte e 4 le gambe. Path ASSOLUTI (/tmp): la CWD differisce fra i backend.
' EXPECT: ord= 1|seek3= 3 /-1|bottom= 4
IMPORT DBF
IMPORT IO

TYPE TRec
    ID AS INTEGER
    Nome AS STRING * 10
END TYPE

SUB Main()
    DIM p AS STRING
    DIM n AS STRING
    p = "/tmp/gmb_mt_index_recno.dbf"
    n = "/tmp/gmb_mt_index_recno.ntx"
    KILL p
    KILL n
    DBF CREATE p FROM TYPE TRec
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 10, Nome: "A"}
    DBF APPEND RECORD {ID: 20, Nome: "B"}
    DBF APPEND RECORD {ID: 30, Nome: "C"}
    DBF APPEND RECORD {ID: 40, Nome: "D"}
    DBF INDEX ON STR(DBF.RECNO()) TO n
    PRINT "ord="; DBF.INDEXORD()
    DBF SET ORDER TO 1
    DBF SEEK 3
    PRINT "seek3="; DBF.RECNO(); "/"; DBF.FOUND()
    DBF GO BOTTOM
    PRINT "bottom="; DBF.RECNO()
    DBF CLOSE DATABASES
    KILL p
    KILL n
END SUB
