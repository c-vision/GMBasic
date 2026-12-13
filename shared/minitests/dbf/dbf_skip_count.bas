' MiniTest DBF — DBF SKIP: conteggio esplicito e senza argomento.
' `DBF SKIP 0` NON deve avanzare (prima VM/C lo trattava come 1); `DBF SKIP` senza
' argomento vale 1; `DBF SKIP <var>` numerica va convertita a double (prima IL:
' InvalidProgramException). Path ASSOLUTI (/tmp): la CWD differisce fra i backend.
' EXPECT: noarg= 2|zero= 1|var0= 1|two= 3|neg= 2
IMPORT DBF
IMPORT IO

TYPE TSk
    N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_skip_count.dbf"
    KILL p
    DBF CREATE p FROM TYPE TSk
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {N: 10}
    DBF APPEND RECORD {N: 20}
    DBF APPEND RECORD {N: 30}

    DBF GO TOP
    DBF SKIP
    PRINT "noarg="; DBF.RECNO()

    DBF GO TOP
    DBF SKIP 0
    PRINT "zero="; DBF.RECNO()

    DIM k AS INTEGER
    k = 0
    DBF GO TOP
    DBF SKIP k
    PRINT "var0="; DBF.RECNO()

    DBF GO TOP
    DBF SKIP 2
    PRINT "two="; DBF.RECNO()

    DBF GO BOTTOM
    DBF SKIP -1
    PRINT "neg="; DBF.RECNO()

    DBF CLOSE DATABASES
    KILL p
END SUB
