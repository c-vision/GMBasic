' MiniTest DBF — `USE ... INDEX a, b` apre gli indici ESISTENTI e `SET ORDER TO "<nome>"`
' li seleziona; SEEK su chiave RECNO() e su chiave testuale.
' Path ASSOLUTI (/tmp): la CWD differisce fra i backend. Il MiniTest è il proprio oracolo.
' EXPECT: ord= 2|seek3= 3 /-1|ord_name= 2|seekg= 3 /-1|bottom= 3
IMPORT DBF
IMPORT IO

TYPE TRec
    ID AS INTEGER
    Nome AS STRING * 10
END TYPE

SUB Main()
    DIM p AS STRING
    DIM nr AS STRING
    DIM nn AS STRING
    p = "/tmp/gmb_mt_index_use.dbf"
    nr = "/tmp/gmb_mt_index_use_r.ntx"
    nn = "/tmp/gmb_mt_index_use_n.ndx"
    KILL p
    KILL nr
    KILL nn
    DBF CREATE p FROM TYPE TRec
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 10, Nome: "Alfa"}
    DBF APPEND RECORD {ID: 20, Nome: "Beta"}
    DBF APPEND RECORD {ID: 30, Nome: "Gamma"}
    DBF APPEND RECORD {ID: 40, Nome: "Delta"}
    DBF INDEX ON STR(DBF.RECNO()) TO nr
    DBF INDEX ON Nome TO nn
    DBF CLOSE
    ' Riapertura con gli indici nella clausola INDEX: l'ultimo aperto è controllante.
    DBF USE p ALIAS D EXCLUSIVE INDEX nr, nn
    PRINT "ord="; DBF.INDEXORD()
    DBF SET ORDER TO "gmb_mt_index_use_r"
    DBF SEEK 3
    PRINT "seek3="; DBF.RECNO(); "/"; DBF.FOUND()
    DBF SET ORDER TO "gmb_mt_index_use_n"
    PRINT "ord_name="; DBF.INDEXORD()
    DBF SEEK "Gamma"
    PRINT "seekg="; DBF.RECNO(); "/"; DBF.FOUND()
    DBF GO BOTTOM
    PRINT "bottom="; DBF.RECNO()
    DBF CLOSE DATABASES
    KILL p
    KILL nr
    KILL nn
END SUB
