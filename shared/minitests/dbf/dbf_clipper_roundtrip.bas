' MiniTest DBF — stile Clipper: DBF 0x03 + indice NTX, chiusura/riapertura, SEEK e tipi.
' Copre NUMERIC, CURRENCY (scala), DATE e LOGICAL letti come li rende il motore C.
' EXPECT: seek= 2 /-1|saldo=20.5|dt=20260116|att=F|nome=Beta
IMPORT DBF
IMPORT IO

TYPE TClipper
    ID AS LONG
    Nome AS STRING * 10
    Saldo AS CURRENCY
    Dt AS DATE
    Att AS BIT
END TYPE

SUB Main()
    DIM p AS STRING
    DIM n AS STRING
    p = "/tmp/gmb_mt_clipper.dbf"
    n = "/tmp/gmb_mt_clipper.ntx"
    KILL p
    KILL n
    DBF CREATE p FROM TYPE TClipper
    DBF USE p ALIAS C EXCLUSIVE NEW
    DBF APPEND BLANK
    DBF REPLACE ID WITH 1, Nome WITH "Alfa", Saldo WITH 10.5, Dt WITH CTOD("15/01/2026"), Att WITH TRUE
    DBF APPEND BLANK
    DBF REPLACE ID WITH 2, Nome WITH "Beta", Saldo WITH 20.5, Dt WITH CTOD("16/01/2026"), Att WITH FALSE
    DBF APPEND BLANK
    DBF REPLACE ID WITH 3, Nome WITH "Gamma", Saldo WITH 30.5, Dt WITH CTOD("17/01/2026"), Att WITH TRUE
    DBF INDEX ON Nome TO n
    DBF CLOSE
    DBF USE p ALIAS C EXCLUSIVE INDEX n
    DBF SET ORDER TO 1
    DBF SEEK "Beta"
    PRINT "seek="; DBF.RECNO(); "/"; DBF.FOUND()
    PRINT "saldo="; DBF.LOOKUP("Saldo", "Beta", "Nome", "C")
    PRINT "dt="; DBF.LOOKUP("Dt", "Beta", "Nome", "C")
    PRINT "att="; DBF.LOOKUP("Att", "Beta", "Nome", "C")
    PRINT "nome="; DBF.LOOKUP("Nome", "2", "ID", "C")
    DBF CLOSE
    KILL p
    KILL n
END SUB
