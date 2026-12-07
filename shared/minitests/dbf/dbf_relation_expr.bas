' MiniTest DBF — SET RELATION TO <espressione> (non solo un nome di campo).
' Padre PAR (Nome, Cognome) e figlio CHI con l'indice su Kval. La chiave di relazione
' e' un'ESPRESSIONE: UPPER(Nome) + "-" + UPPER(Cognome). Navigando il padre il figlio
' deve riposizionarsi sul record con la chiave calcolata (MARIO-ROSSI, LUIGI-BIANCHI)
' e FOUND deve essere falso per il padre senza corrispondenza (ANNA-VERDI).
' EXPECT: relkey=[UPPER(Nome) + "-" + UPPER(Cognome)]|found1=-1|c1=MARIO-ROSSI|found2=-1|c2=LUIGI-BIANCHI|found3= 0
IMPORT DBF
IMPORT IO

TYPE TPar
  Nome AS STRING * 10
  Cognome AS STRING * 10
END TYPE

TYPE TChi
  Kval AS STRING * 30
END TYPE

SUB Main()
    DIM p1 AS STRING
    DIM p2 AS STRING
    p1 = "/tmp/gmb_mt_relexpr_p.dbf"
    p2 = "/tmp/gmb_mt_relexpr_c.dbf"
    KILL p1
    KILL p2
    KILL "/tmp/gmb_mt_relexpr_c.ntx"
    DBF CREATE p1 FROM TYPE TPar
    DBF USE p1 ALIAS PAR EXCLUSIVE NEW
    DBF APPEND RECORD {Nome: "mario", Cognome: "rossi"}
    DBF APPEND RECORD {Nome: "luigi", Cognome: "bianchi"}
    DBF APPEND RECORD {Nome: "anna", Cognome: "verdi"}
    DBF CREATE p2 FROM TYPE TChi
    DBF USE p2 ALIAS CHI EXCLUSIVE NEW
    DBF APPEND RECORD {Kval: "MARIO-ROSSI"}
    DBF APPEND RECORD {Kval: "LUIGI-BIANCHI"}
    DBF INDEX ON Kval TO "/tmp/gmb_mt_relexpr_c.ntx"
    DBF SET ORDER TO 1
    DBF SELECT PAR
    DBF SET RELATION TO UPPER(Nome) + "-" + UPPER(Cognome) INTO CHI
    PRINT "relkey=["; DBF.DBRELATION(); "]"
    DBF GO TOP
    DBF SELECT CHI
    PRINT "found1="; DBF.FOUND()
    PRINT "c1="; Kval
    DBF SELECT PAR
    DBF SKIP 1
    DBF SELECT CHI
    PRINT "found2="; DBF.FOUND()
    PRINT "c2="; Kval
    DBF SELECT PAR
    DBF SKIP 1
    DBF SELECT CHI
    PRINT "found3="; DBF.FOUND()
    DBF CLOSE DATABASES
    KILL p1
    KILL p2
    KILL "/tmp/gmb_mt_relexpr_c.ntx"
END SUB
