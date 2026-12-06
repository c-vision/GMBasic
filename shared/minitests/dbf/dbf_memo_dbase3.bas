' MiniTest DBF — dBASE III con MEMO (version byte 0x83 + .dbt): lettura, scrittura, persistenza.
' Il file memo va passato al parser: senza, ogni campo M risultava vuoto su tutte le gambe.
' EXPECT: read_ok=-1|written=GM-BASIC memo marker|persisted=GM-BASIC memo marker
IMPORT DBF
IMPORT IO

SUB Main()
    COPY "../../samples/Fixtures/Dbf/readonly/dbase3-memo/dbase_83.dbf" TO "/tmp/gmb_mt_memo83.dbf"
    COPY "../../samples/Fixtures/Dbf/readonly/dbase3-memo/dbase_83.dbt" TO "/tmp/gmb_mt_memo83.dbt"
    DBF USE "/tmp/gmb_mt_memo83.dbf" ALIAS M EXCLUSIVE NEW
    PRINT "read_ok="; (LEN(DBF.LOOKUP("DESC", "87", "ID", "M")) > 400)
    DBF GO TOP
    DBF REPLACE DESC WITH "GM-BASIC memo marker"
    PRINT "written="; DBF.LOOKUP("DESC", "87", "ID", "M")
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_memo83.dbf" ALIAS M
    PRINT "persisted="; DBF.LOOKUP("DESC", "87", "ID", "M")
    DBF CLOSE
    KILL "/tmp/gmb_mt_memo83.dbf"
    KILL "/tmp/gmb_mt_memo83.dbt"
END SUB
