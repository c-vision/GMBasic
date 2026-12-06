' MiniTest DBF — DBF 0x83 con il file .dbt MANCANTE: si apre, i memo sono vuoti, niente crash.
' Copia in /tmp (aprire la fixture readonly creerebbe il WAL accanto al file versionato).
' EXPECT: lastrec= 67|memo_len= 0
IMPORT DBF
IMPORT IO

SUB Main()
    COPY "../../samples/Fixtures/Dbf/readonly/dbase3-memo/dbase_83_missing_memo.dbf" TO "/tmp/gmb_mt_missing83.dbf"
    DBF USE "/tmp/gmb_mt_missing83.dbf" ALIAS M
    PRINT "lastrec="; DBF.LASTREC()
    PRINT "memo_len="; LEN(DBF.LOOKUP("DESC", "87", "ID", "M"))
    DBF CLOSE
    KILL "/tmp/gmb_mt_missing83.dbf"
END SUB
