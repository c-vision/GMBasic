' MiniTest DBF — dBASE IV con MEMO (version byte 0x8B + .dbt).
' EXPECT: read_ok=-1|written=GM-BASIC memo marker|appended=GM-BASIC append memo|persisted=GM-BASIC memo marker|append_persisted=GM-BASIC append memo
IMPORT DBF
IMPORT IO

SUB Main()
    COPY "../../samples/Fixtures/Dbf/readonly/dbase4-memo/dbase_8b.dbf" TO "/tmp/gmb_mt_memo8b.dbf"
    COPY "../../samples/Fixtures/Dbf/readonly/dbase4-memo/dbase_8b.dbt" TO "/tmp/gmb_mt_memo8b.dbt"
    DBF USE "/tmp/gmb_mt_memo8b.dbf" ALIAS M EXCLUSIVE NEW
    PRINT "read_ok="; (LEN(DBF.LOOKUP("MEMO", "One", "CHARACTER", "M")) > 5)
    DBF GO TOP
    DBF REPLACE MEMO WITH "GM-BASIC memo marker"
    PRINT "written="; DBF.LOOKUP("MEMO", "One", "CHARACTER", "M")
    DBF APPEND RECORD {CHARACTER: "GMAPP", MEMO: "GM-BASIC append memo"}
    PRINT "appended="; DBF.LOOKUP("MEMO", "GMAPP", "CHARACTER", "M")
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_memo8b.dbf" ALIAS M
    PRINT "persisted="; DBF.LOOKUP("MEMO", "One", "CHARACTER", "M")
    PRINT "append_persisted="; DBF.LOOKUP("MEMO", "GMAPP", "CHARACTER", "M")
    DBF CLOSE
    KILL "/tmp/gmb_mt_memo8b.dbf"
    KILL "/tmp/gmb_mt_memo8b.dbt"
END SUB
