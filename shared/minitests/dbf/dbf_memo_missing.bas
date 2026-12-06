' MiniTest DBF — DBF 0x83 con il file .dbt MANCANTE: si apre, i memo sono vuoti, niente crash.
' EXPECT: lastrec= 67|memo_len= 0
IMPORT DBF

SUB Main()
    DBF USE "../../samples/Fixtures/Dbf/readonly/dbase3-memo/dbase_83_missing_memo.dbf" ALIAS M
    PRINT "lastrec="; DBF.LASTREC()
    PRINT "memo_len="; LEN(DBF.LOOKUP("DESC", "87", "ID", "M"))
    DBF CLOSE
END SUB
