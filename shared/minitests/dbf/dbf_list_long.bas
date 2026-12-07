' MiniTest DBF — LIST e REPORT senza tetti fissi: memo lungo e tabelle larghe.
' Prima LIST/REPORT usavano 256 byte per cella e 2048 per riga: un memo di 3000
' caratteri veniva troncato (la coda "ZZEND" spariva). La fixture dbase_83.dbf ha
' ID + DESC (memo, dBase III): COPY STRUCTURE crea una tabella vuota, si aggiunge un
' record con 3005 caratteri e si verificano entrambi i file di output per intero.
' EXPECT: list_exists=-1|list_len_ok=-1|list_tail_ok=-1|list_head_ok=-1|rep_exists=-1|rep_len_ok=-1|rep_tail_ok=-1
IMPORT DBF
IMPORT IO

SUB Main()
    DIM big AS STRING
    DIM chunk AS STRING
    DIM t AS STRING
    chunk = "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
    big = ""
    FOR i = 1 TO 60
        big = big + chunk
    NEXT
    big = big + "ZZEND"
    COPY "../../samples/Fixtures/Dbf/readonly/dbase3-memo/dbase_83.dbf" TO "/tmp/gmb_mt_listlong_src.dbf"
    COPY "../../samples/Fixtures/Dbf/readonly/dbase3-memo/dbase_83.dbt" TO "/tmp/gmb_mt_listlong_src.dbt"
    KILL "/tmp/gmb_mt_listlong.dbf"
    KILL "/tmp/gmb_mt_listlong.dbt"
    KILL "/tmp/gmb_mt_listlong.txt"
    KILL "/tmp/gmb_mt_reportlong.txt"
    DBF USE "/tmp/gmb_mt_listlong_src.dbf" ALIAS S EXCLUSIVE NEW
    DBF COPY STRUCTURE TO "/tmp/gmb_mt_listlong.dbf"
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_listlong.dbf" ALIAS L EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 4242, DESC: big}
    DBF LIST TO FILE "/tmp/gmb_mt_listlong.txt"
    DBF REPORT FORM "/tmp/gmb_mt_listlong.frx" TO FILE "/tmp/gmb_mt_reportlong.txt"
    DBF CLOSE
    PRINT "list_exists="; IO.FILEEXISTS("/tmp/gmb_mt_listlong.txt")
    t = IO.READFILE("/tmp/gmb_mt_listlong.txt")
    PRINT "list_len_ok="; (LEN(t) > 3000)
    PRINT "list_tail_ok="; (INSTR(t, "ZZEND") > 0)
    PRINT "list_head_ok="; (INSTR(t, "4242") > 0)
    PRINT "rep_exists="; IO.FILEEXISTS("/tmp/gmb_mt_reportlong.txt")
    t = IO.READFILE("/tmp/gmb_mt_reportlong.txt")
    PRINT "rep_len_ok="; (LEN(t) > 3000)
    PRINT "rep_tail_ok="; (INSTR(t, "ZZEND") > 0)
    KILL "/tmp/gmb_mt_listlong_src.dbf"
    KILL "/tmp/gmb_mt_listlong_src.dbt"
    KILL "/tmp/gmb_mt_listlong.dbf"
    KILL "/tmp/gmb_mt_listlong.dbt"
    KILL "/tmp/gmb_mt_listlong.txt"
    KILL "/tmp/gmb_mt_reportlong.txt"
END SUB
