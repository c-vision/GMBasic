' MiniTest DBF — JOIN WITH oltre i 64 campi (limite DBF: 255 campi per tabella).
' Fixture generata join-wide: wa.dbf e wb.dbf hanno 40 campi C 4 ciascuna
' (KA + A02..A40 / KA + B02..B40) e 2 record con chiavi K1/K2. Il JOIN su KA = KA
' produce 80 campi VISIBILI (il vecchio tetto di 64 lo rifiutava), con il nome
' duplicato rinominato KA1 e nessun _NullFlags (formati classici, senza bitmap).
' EXPECT: join= 2|f41=KA1|f80=B40|r1_ka=K1|r1_a02=A2|r1_a40=A40|r1_ka1=K1|r1_b02=B2|r1_b40=B40|r2_ka=K2|r2_a40=a40|r2_b40=b40
IMPORT DBF
IMPORT IO

SUB Main()
    COPY "../../samples/Fixtures/Dbf/join-wide/wa.dbf" TO "/tmp/gmb_mt_jw_a.dbf"
    COPY "../../samples/Fixtures/Dbf/join-wide/wb.dbf" TO "/tmp/gmb_mt_jw_b.dbf"
    KILL "/tmp/gmb_mt_jw_out.dbf"
    ' La tabella CORRENTE (A) e' il primo lato del JOIN.
    DBF USE "/tmp/gmb_mt_jw_b.dbf" ALIAS B EXCLUSIVE NEW
    DBF USE "/tmp/gmb_mt_jw_a.dbf" ALIAS A EXCLUSIVE NEW
    DBF JOIN WITH B TO "/tmp/gmb_mt_jw_out.dbf" FOR A.KA = B.KA
    DBF CLOSE DATABASES
    DBF USE "/tmp/gmb_mt_jw_out.dbf" ALIAS J EXCLUSIVE NEW
    PRINT "join="; DBF.LASTREC()
    PRINT "f41="; DBF.FIELDNAME(41)
    PRINT "f80="; DBF.FIELDNAME(80)
    DBF GO TOP
    PRINT "r1_ka="; KA
    PRINT "r1_a02="; A02
    PRINT "r1_a40="; A40
    PRINT "r1_ka1="; KA1
    PRINT "r1_b02="; B02
    PRINT "r1_b40="; B40
    DBF SKIP 1
    PRINT "r2_ka="; KA
    PRINT "r2_a40="; A40
    PRINT "r2_b40="; B40
    DBF CLOSE
    KILL "/tmp/gmb_mt_jw_a.dbf"
    KILL "/tmp/gmb_mt_jw_b.dbf"
    KILL "/tmp/gmb_mt_jw_out.dbf"
END SUB
