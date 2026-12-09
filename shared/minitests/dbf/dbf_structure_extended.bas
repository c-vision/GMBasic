' MiniTest DBF — COPY STRUCTURE EXTENDED / CREATE ... FROM <struttura>.
' Il file esteso usa lo schema classico Clipper/dBASE III:
'   FIELD_NAME C:10, FIELD_TYPE C:1, FIELD_LEN N:4, FIELD_DEC N:3
' un record per campo. CREATE FROM ricrea lo schema fisico e apre il file.
' EXPECT: struct= 7|ID:I:-1 :-1|NOME:C: 0 :-1|VAL:B: 0 :-1|D:D: 0 :-1|B:L: 0 :-1|C:Y: 0 :-1|I:I:-1 :-1|recsize= 45 |f1=ID|f2=NOME|f3=VAL|v=-1 |-1 |-1 |-1
IMPORT DBF

TYPE TSE
    ID AS INTEGER
    NOME AS STRING * 12
    VAL AS DOUBLE
    D AS DATE
    B AS BIT
    C AS CURRENCY
    I AS INTEGER
END TYPE

SUB Main()
    DIM p AS STRING
    DIM ext AS STRING
    DIM p2 AS STRING
    p = "/tmp/gmb_mt_se.dbf"
    ext = "/tmp/gmb_mt_se_struct.dbf"
    p2 = "/tmp/gmb_mt_se2.dbf"
    KILL p
    KILL ext
    KILL p2

    DBF CREATE p FROM TYPE TSE
    DBF USE p ALIAS A EXCLUSIVE NEW
    DBF COPY STRUCTURE EXTENDED TO ext

    DBF USE ext ALIAS S NEW
    PRINT "struct="; DBF.LASTREC()
    DBF GO TOP
    DO WHILE NOT DBF.EOF()
        PRINT FIELD_NAME; ":"; FIELD_TYPE; ":"; (VAL(FIELD_LEN) = 4); ":"; (VAL(FIELD_DEC) = 0)
        DBF SKIP
    LOOP
    DBF CLOSE DATABASES

    DBF CREATE p2 FROM ext
    PRINT "recsize="; DBF.RECSIZE(); "|f1="; DBF.FIELDNAME(1); "|f2="; DBF.FIELDNAME(2); "|f3="; DBF.FIELDNAME(3)
    DBF APPEND RECORD {ID: 7, NOME: "x", VAL: 1.5, D: 0, B: TRUE, C: 0, I: 1}
    DBF GO TOP
    PRINT "v="; (ID = 7); "|"; (NOME = "x"); "|"; (VAL = 1.5); "|"; (I = 1)

    DBF CLOSE
    KILL p
    KILL ext
    KILL p2
END SUB
