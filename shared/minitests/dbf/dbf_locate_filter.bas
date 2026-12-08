' MiniTest DBF — LOCATE/CONTINUE rispettano SET FILTER (e SET DELETED).
' Clipper: LOCATE scansiona solo i record VISIBILI; il filtro utente va combinato con la
' condizione di ricerca (non sostituito). CONTINUE prosegue con la stessa combinazione.
' EXPECT: f0= 0|e0=-1|f1=-1|r1= 2|c1=-1|r2= 4|done= 0
IMPORT DBF
IMPORT IO

TYPE TL
  K AS STRING * 5
  N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_locf.dbf"
    KILL p
    DBF CREATE p FROM TYPE TL
    DBF USE p ALIAS L EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A", N: 10}
    DBF APPEND RECORD {K: "A", N: 20}
    DBF APPEND RECORD {K: "B", N: 30}
    DBF APPEND RECORD {K: "A", N: 40}

    ' --- filtro che nasconde TUTTI: LOCATE non deve trovare nulla
    DBF SET FILTER TO N > 100
    DBF LOCATE FOR K = "A"
    PRINT "f0="; DBF.FOUND()
    PRINT "e0="; DBF.EOF()

    ' --- filtro N >= 20: i soli record A visibili sono 2 (N=20) e 4 (N=40)
    DBF SET FILTER TO N >= 20
    DBF LOCATE FOR K = "A"
    PRINT "f1="; DBF.FOUND()
    PRINT "r1="; DBF.RECNO()
    DBF CONTINUE
    PRINT "c1="; DBF.FOUND()
    PRINT "r2="; DBF.RECNO()
    DBF CONTINUE
    PRINT "done="; DBF.FOUND()
    DBF SET FILTER TO ""
    DBF CLOSE
    KILL p
END SUB
