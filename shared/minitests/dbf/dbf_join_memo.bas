' MiniTest DBF — JOIN WITH preserva il contenuto MEMO (dBase III 0x83, sidecar .dbt).
' Fixture join-memo (generata): ja.dbf/jb.dbf con ID C 10 + campo memo M 10 e 500
' caratteri per record. JOIN su ID = ID: 1 sola coppia (A/A); il risultato deve
' contenere i campi VISIBILI (senza _NullFlags), i nomi duplicati rinominati (ID1)
' e i memo COPIATI per contenuto (non il puntatore della sorgente).
' EXPECT: join= 1|f0=ID|f1=TXT|f2=ID1|f3=NOTE|id=A|txt_len= 500|txt_first=AB|id1=A|note_len= 500|note_first=BC|txt_last=EF|note_last=TU|memofile=-1
IMPORT DBF
IMPORT IO

SUB Main()
    COPY "../../samples/Fixtures/Dbf/join-memo/ja.dbf" TO "/tmp/gmb_mt_join_ja.dbf"
    COPY "../../samples/Fixtures/Dbf/join-memo/ja.dbt" TO "/tmp/gmb_mt_join_ja.dbt"
    COPY "../../samples/Fixtures/Dbf/join-memo/jb.dbf" TO "/tmp/gmb_mt_join_jb.dbf"
    COPY "../../samples/Fixtures/Dbf/join-memo/jb.dbt" TO "/tmp/gmb_mt_join_jb.dbt"
    KILL "/tmp/gmb_mt_join_out.dbf"
    KILL "/tmp/gmb_mt_join_out.dbt"
    KILL "/tmp/gmb_mt_join_out.fpt"
    ' B aperto per primo, A per ultimo: la tabella CORRENTE (primo lato del JOIN) e' A.
    DBF USE "/tmp/gmb_mt_join_jb.dbf" ALIAS B EXCLUSIVE NEW
    DBF USE "/tmp/gmb_mt_join_ja.dbf" ALIAS A EXCLUSIVE NEW
    DBF JOIN WITH B TO "/tmp/gmb_mt_join_out.dbf" FOR A.ID = B.ID
    DBF CLOSE DATABASES
    DBF USE "/tmp/gmb_mt_join_out.dbf" ALIAS J EXCLUSIVE NEW
    PRINT "join="; DBF.LASTREC()
    PRINT "f0="; DBF.FIELDNAME(1)
    PRINT "f1="; DBF.FIELDNAME(2)
    PRINT "f2="; DBF.FIELDNAME(3)
    PRINT "f3="; DBF.FIELDNAME(4)
    DBF GO TOP
    PRINT "id="; ID
    PRINT "txt_len="; LEN(TXT)
    PRINT "txt_first="; LEFT(TXT, 2)
    PRINT "id1="; ID1
    PRINT "note_len="; LEN(NOTE)
    PRINT "note_first="; LEFT(NOTE, 2)
    PRINT "txt_last="; RIGHT(TXT, 2)
    PRINT "note_last="; RIGHT(NOTE, 2)
    ' Il file di output ha un memo (.dbt) perche' la sorgente e' dBase III memo.
    PRINT "memofile="; IO.FILEEXISTS("/tmp/gmb_mt_join_out.dbt")
    DBF CLOSE
    KILL "/tmp/gmb_mt_join_ja.dbf"
    KILL "/tmp/gmb_mt_join_ja.dbt"
    KILL "/tmp/gmb_mt_join_jb.dbf"
    KILL "/tmp/gmb_mt_join_jb.dbt"
    KILL "/tmp/gmb_mt_join_out.dbf"
    KILL "/tmp/gmb_mt_join_out.dbt"
    KILL "/tmp/gmb_mt_join_out.fpt"
    KILL "/tmp/gmb_mt_join_ja.fpt"
    KILL "/tmp/gmb_mt_join_jb.fpt"
END SUB
