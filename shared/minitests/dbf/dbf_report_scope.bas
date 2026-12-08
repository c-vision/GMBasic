' MiniTest DBF — REPORT FORM ... FOR/WHILE filtra i record.
' L'output del report (tutti i campi per record) coincide con LIST senza FIELDS: con FOR
' salta i record che non soddisfano, con WHILE si ferma al primo che non soddisfa.
' EXPECT: eqf=1|eqw=1
IMPORT DBF
IMPORT IO

TYPE TR
  N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_repsc.dbf"
    KILL p
    KILL "/tmp/gmb_mt_repsc_f.txt"
    KILL "/tmp/gmb_mt_repsc_w.txt"
    DBF CREATE p FROM TYPE TR
    DBF USE p EXCLUSIVE NEW
    DBF APPEND RECORD {N: 10}
    DBF APPEND RECORD {N: 50}
    DBF APPEND RECORD {N: 20}
    DBF REPORT FORM "/tmp/gmb_mt_repsc.frx" TO FILE "/tmp/gmb_mt_repsc_f.txt" FOR N < 30
    IF IO.READFILE("/tmp/gmb_mt_repsc_f.txt") = "10" + CHR(10) + "20" + CHR(10) THEN
        PRINT "eqf=1"
    ELSE
        PRINT "eqf=0"
    END IF
    DBF REPORT FORM "/tmp/gmb_mt_repsc.frx" TO FILE "/tmp/gmb_mt_repsc_w.txt" WHILE N < 30
    IF IO.READFILE("/tmp/gmb_mt_repsc_w.txt") = "10" + CHR(10) THEN
        PRINT "eqw=1"
    ELSE
        PRINT "eqw=0"
    END IF
    DBF CLOSE
    KILL p
    KILL "/tmp/gmb_mt_repsc_f.txt"
    KILL "/tmp/gmb_mt_repsc_w.txt"
END SUB
