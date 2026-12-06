' MiniTest DBF — DBF Visual FoxPro (version byte 0x30) esterni con companion .fpt.
' EXPECT: cust_lastrec= 2|cust_name=ALICE|cust_bal=100.00|rdd_lastrec= 3|rdd_nome=ALICE|rdd_saldo=100|rdd_att=T
IMPORT DBF

SUB Main()
    DBF USE "../../samples/Fixtures/cust.dbf" ALIAS C
    PRINT "cust_lastrec="; DBF.LASTREC()
    PRINT "cust_name="; DBF.LOOKUP("NAME", "A", "ID", "C")
    PRINT "cust_bal="; DBF.LOOKUP("BALANCE", "A", "ID", "C")
    DBF CLOSE
    DBF USE "../../samples/Fixtures/rdd_mini.dbf" ALIAS R
    PRINT "rdd_lastrec="; DBF.LASTREC()
    PRINT "rdd_nome="; DBF.LOOKUP("NOME", "1", "ID", "R")
    PRINT "rdd_saldo="; DBF.LOOKUP("SALDO", "1", "ID", "R")
    PRINT "rdd_att="; DBF.LOOKUP("ATTIVO", "1", "ID", "R")
    DBF CLOSE
END SUB
