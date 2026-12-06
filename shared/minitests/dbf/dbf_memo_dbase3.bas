' MiniTest DBF — dBASE III con MEMO (version byte 0x83 + .dbt): lettura, scrittura, persistenza.
' Il file memo va passato al parser: senza, ogni campo M risultava vuoto su tutte le gambe.
' EXPECT: read_ok=-1|written=GM-BASIC memo marker|appended=GM-BASIC append memo|persisted=GM-BASIC memo marker|append_persisted=GM-BASIC append memo|copy_len= 20|struct_lastrec= 0|struct_memo=struct memo|af_last= 69|af_memo=GM-BASIC append memo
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
    ' APPEND RECORD scrive il memo tramite dbf_build_record (percorso diverso da REPLACE).
    DBF APPEND RECORD {ID: 999, DESC: "GM-BASIC append memo"}
    PRINT "appended="; DBF.LOOKUP("DESC", "999", "ID", "M")
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_memo83.dbf" ALIAS M
    PRINT "persisted="; DBF.LOOKUP("DESC", "87", "ID", "M")
    PRINT "append_persisted="; DBF.LOOKUP("DESC", "999", "ID", "M")
    ' COPY TO: il .dbt viaggia con la struttura, il memo resta leggibile.
    DBF COPY TO "/tmp/gmb_mt_memo83_copy.dbf"
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_memo83_copy.dbf" ALIAS M
    PRINT "copy_len="; LEN(DBF.LOOKUP("DESC", "999", "ID", "M"))
    ' COPY STRUCTURE: sola struttura, NON deve copiare il contenuto del .dbt.
    KILL "/tmp/gmb_mt_memo83_struct.dbf"
    KILL "/tmp/gmb_mt_memo83_struct.dbt"
    DBF COPY STRUCTURE TO "/tmp/gmb_mt_memo83_struct.dbf"
    DBF CLOSE
    ' La struttura e' vuota (nessun record copiato) e il memo scrive su un sidecar NUOVO.
    DBF USE "/tmp/gmb_mt_memo83_struct.dbf" ALIAS S EXCLUSIVE NEW
    PRINT "struct_lastrec="; DBF.LASTREC()
    DBF APPEND RECORD {ID: 1, DESC: "struct memo"}
    PRINT "struct_memo="; DBF.LOOKUP("DESC", "1", "ID", "S")
    ' APPEND FROM con memo: il contenuto si ricopia nel .dbt di destinazione (non i puntatori).
    DBF APPEND FROM "/tmp/gmb_mt_memo83.dbf"
    PRINT "af_last="; DBF.LASTREC()
    PRINT "af_memo="; DBF.LOOKUP("DESC", "999", "ID", "S")
    DBF CLOSE
    KILL "/tmp/gmb_mt_memo83.dbf"
    KILL "/tmp/gmb_mt_memo83.dbt"
    KILL "/tmp/gmb_mt_memo83_copy.dbf"
    KILL "/tmp/gmb_mt_memo83_copy.dbt"
    KILL "/tmp/gmb_mt_memo83_struct.dbf"
    KILL "/tmp/gmb_mt_memo83_struct.dbt"
END SUB
