' MiniTest DBF — LIST ... WHILE <cond> si FERMA al primo record che non soddisfa.
' Differenza Clipper: FOR salta i record che non soddisfano e continua; WHILE termina.
' Record 10, 50, 20: WHILE N<30 -> solo 10; FOR N<30 -> 10 e 20.
' EXPECT: eqw=1|eqf=1|eq0=1
IMPORT DBF
IMPORT IO

TYPE TL
  N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_lwhile.dbf"
    KILL p
    KILL "/tmp/gmb_mt_lwhile_w.txt"
    KILL "/tmp/gmb_mt_lwhile_f.txt"
    KILL "/tmp/gmb_mt_lwhile_0.txt"
    DBF CREATE p FROM TYPE TL
    DBF USE p EXCLUSIVE NEW
    DBF APPEND RECORD {N: 10}
    DBF APPEND RECORD {N: 50}
    DBF APPEND RECORD {N: 20}
    DBF LIST TO "/tmp/gmb_mt_lwhile_w.txt" FIELDS N WHILE N < 30
    IF IO.READFILE("/tmp/gmb_mt_lwhile_w.txt") = "10" + CHR(10) THEN
        PRINT "eqw=1"
    ELSE
        PRINT "eqw=0"
    END IF
    DBF LIST TO "/tmp/gmb_mt_lwhile_f.txt" FIELDS N FOR N < 30
    IF IO.READFILE("/tmp/gmb_mt_lwhile_f.txt") = "10" + CHR(10) + "20" + CHR(10) THEN
        PRINT "eqf=1"
    ELSE
        PRINT "eqf=0"
    END IF
    DBF LIST TO "/tmp/gmb_mt_lwhile_0.txt" FIELDS N WHILE N > 100
    IF IO.READFILE("/tmp/gmb_mt_lwhile_0.txt") = "" THEN
        PRINT "eq0=1"
    ELSE
        PRINT "eq0=0"
    END IF
    DBF CLOSE
    KILL p
    KILL "/tmp/gmb_mt_lwhile_w.txt"
    KILL "/tmp/gmb_mt_lwhile_f.txt"
    KILL "/tmp/gmb_mt_lwhile_0.txt"
END SUB
