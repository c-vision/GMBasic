' MiniTest DBF — DBF Visual FoxPro (version byte 0x30) esterni con companion .fpt.
' Copie in /tmp: l'apertura crea il WAL e non deve sporcare le fixture.
' EXPECT: cust_lastrec= 2|cust_name=ALICE|cust_bal=100.00|rdd_lastrec= 3|rdd_nome=ALICE|rdd_saldo=100|rdd_att=T
IMPORT DBF
IMPORT IO

SUB Main()
    COPY "../../samples/Fixtures/cust.dbf" TO "/tmp/gmb_mt_cust.dbf"
    COPY "../../samples/Fixtures/cust.fpt" TO "/tmp/gmb_mt_cust.fpt"
    COPY "../../samples/Fixtures/rdd_mini.dbf" TO "/tmp/gmb_mt_rddmini.dbf"
    COPY "../../samples/Fixtures/rdd_mini.fpt" TO "/tmp/gmb_mt_rddmini.fpt"
    DBF USE "/tmp/gmb_mt_cust.dbf" ALIAS C
    PRINT "cust_lastrec="; DBF.LASTREC()
    PRINT "cust_name="; DBF.LOOKUP("NAME", "A", "ID", "C")
    PRINT "cust_bal="; DBF.LOOKUP("BALANCE", "A", "ID", "C")
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_rddmini.dbf" ALIAS R
    PRINT "rdd_lastrec="; DBF.LASTREC()
    PRINT "rdd_nome="; DBF.LOOKUP("NOME", "1", "ID", "R")
    PRINT "rdd_saldo="; DBF.LOOKUP("SALDO", "1", "ID", "R")
    PRINT "rdd_att="; DBF.LOOKUP("ATTIVO", "1", "ID", "R")
    DBF CLOSE
    KILL "/tmp/gmb_mt_cust.dbf"
    KILL "/tmp/gmb_mt_cust.fpt"
    KILL "/tmp/gmb_mt_rddmini.dbf"
    KILL "/tmp/gmb_mt_rddmini.fpt"
END SUB
