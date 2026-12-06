' MiniTest DBF — path indice RELATIVO risolto con DBF SET DEFAULT TO <dir>.
' Prima INDEX ON <nome.ntx> creava il file nella CWD del processo, non nella DEFAULT dir:
' `DBF SET DEFAULT` non aveva effetto sugli indici relativi.
' EXPECT: no_fpt= 0|ntx_in_dir=-1|reopen_order= 1|top= 1|seek= 2 /-1
IMPORT DBF
IMPORT IO

TYPE TRel
    ID AS LONG
    Nome AS STRING * 10
END TYPE

SUB Main()
    DIM d AS STRING
    d = "/tmp/gmb_mt_reldir"
    MKDIR d
    KILL d + "/rel.dbf"
    KILL d + "/rel.ntx"
    KILL d + "/rel.fpt"
    DBF SET DEFAULT TO d
    DBF CREATE "rel.dbf" FROM TYPE TRel
    DBF USE "rel.dbf" ALIAS R EXCLUSIVE NEW
    ' Tabella senza campi memo: nessun .fpt spurio deve nascere all'apertura.
    PRINT "no_fpt="; IO.FILEEXISTS(d + "/rel.fpt")
    DBF APPEND RECORD {ID: 1, Nome: "Alfa"}
    DBF APPEND RECORD {ID: 2, Nome: "Beta"}
    DBF INDEX ON Nome TO "rel.ntx"
    PRINT "ntx_in_dir="; IO.FILEEXISTS(d + "/rel.ntx")
    DBF CLOSE
    DBF USE "rel.dbf" ALIAS R EXCLUSIVE INDEX "rel.ntx"
    DBF SET ORDER TO 1
    PRINT "reopen_order="; DBF.INDEXORD()
    DBF GO TOP
    PRINT "top="; DBF.RECNO()
    DBF SEEK "Beta"
    PRINT "seek="; DBF.RECNO(); "/"; DBF.FOUND()
    DBF CLOSE
    KILL d + "/rel.dbf"
    KILL d + "/rel.ntx"
    KILL d + "/rel.fpt"
END SUB
