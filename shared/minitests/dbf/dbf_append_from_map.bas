' MiniTest DBF — APPEND FROM con schemi NON identici: i campi si accoppiano per NOME.
' La destinazione (ID, A, C) e la sorgente (ID, B, A) hanno ordine e campi diversi.
' Il record copiato deve avere A = "AVAL" (il campo A della sorgente, NON B che sta
' nella stessa posizione), ID copiato per nome, C (assente nella sorgente) vuoto e
' B (assente nella destinazione) ignorato.
' EXPECT: recs= 2|r1_id_ok=-1|r1_a=AVAL|r1_c_len= 0|r2_id_ok=-1|r2_a=A2|r2_c_len= 0
IMPORT DBF
IMPORT IO

TYPE TSmall
  ID AS INTEGER
  A AS STRING * 10
  C AS STRING * 6
END TYPE

TYPE TBig
  ID AS INTEGER
  B AS STRING * 10
  A AS STRING * 10
END TYPE

SUB Main()
    DIM pbig AS STRING
    DIM psmall AS STRING
    pbig = "/tmp/gmb_mt_afm_big.dbf"
    psmall = "/tmp/gmb_mt_afm_small.dbf"
    KILL pbig
    KILL psmall
    DBF CREATE pbig FROM TYPE TBig
    DBF USE pbig ALIAS G EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 7, B: "BVAL", A: "AVAL"}
    DBF APPEND RECORD {ID: 8, B: "B2", A: "A2"}
    DBF CLOSE
    DBF CREATE psmall FROM TYPE TSmall
    DBF USE psmall ALIAS S EXCLUSIVE NEW
    DBF APPEND FROM pbig
    PRINT "recs="; DBF.LASTREC()
    DBF GO TOP
    PRINT "r1_id_ok="; (ID = 7)
    PRINT "r1_a="; A
    PRINT "r1_c_len="; LEN(C)
    DBF SKIP 1
    PRINT "r2_id_ok="; (ID = 8)
    PRINT "r2_a="; A
    PRINT "r2_c_len="; LEN(C)
    DBF CLOSE
    KILL pbig
    KILL psmall
END SUB
