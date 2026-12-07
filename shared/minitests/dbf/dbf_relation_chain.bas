' MiniTest DBF — SET RELATION a CATENA: padre -> figlio -> nipote.
' Muovere il padre (GO TOP / SKIP / SEEK) deve riposizionare il figlio E, a cascata, il
' nipote (figlio del figlio). Prima la sincronizzazione si fermava al primo livello e il
' SEEK del padre non riposizionava nemmeno i figli.
' EXPECT: c1_k=A|c1_kid=1|g1=g-one|c2_k=B|g2=g-two|s_k=A|s_g=g-one|s2_k=B|s2_g=g-two
IMPORT DBF
IMPORT IO

TYPE TPAR
  K AS STRING * 5
  Nome AS STRING * 10
END TYPE

TYPE TCHI
  K AS STRING * 5
  KID AS STRING * 5
  CDesc AS STRING * 10
END TYPE

TYPE TGRAN
  KID AS STRING * 5
  GDesc AS STRING * 10
END TYPE

SUB Main()
    DIM pp AS STRING
    DIM pc AS STRING
    DIM pg AS STRING
    DIM ic AS STRING
    DIM ig AS STRING
    DIM ip AS STRING
    pp = "/tmp/gmb_mt_rch_p.dbf"
    pc = "/tmp/gmb_mt_rch_c.dbf"
    pg = "/tmp/gmb_mt_rch_g.dbf"
    ic = "/tmp/gmb_mt_rch_c.ntx"
    ig = "/tmp/gmb_mt_rch_g.ntx"
    ip = "/tmp/gmb_mt_rch_p.ntx"
    KILL pp
    KILL pc
    KILL pg
    KILL ic
    KILL ig
    KILL ip
    DBF CREATE pc FROM TYPE TCHI
    DBF USE pc ALIAS CHI EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A", KID: "1", CDesc: "one"}
    DBF APPEND RECORD {K: "B", KID: "2", CDesc: "two"}
    DBF INDEX ON K TO ic
    DBF SET ORDER TO 1
    DBF CREATE pg FROM TYPE TGRAN
    DBF USE pg ALIAS GRA EXCLUSIVE NEW
    DBF APPEND RECORD {KID: "1", GDesc: "g-one"}
    DBF APPEND RECORD {KID: "2", GDesc: "g-two"}
    DBF INDEX ON KID TO ig
    DBF SET ORDER TO 1
    DBF CREATE pp FROM TYPE TPAR
    DBF USE pp ALIAS PAR EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A", Nome: "alfa"}
    DBF APPEND RECORD {K: "B", Nome: "beta"}
    DBF INDEX ON K TO ip
    DBF SET ORDER TO 1
    ' Relazioni: CHI -> GRA (nipote) e PAR -> CHI (figlio).
    DBF SELECT CHI
    DBF SET RELATION TO KID INTO GRA
    DBF SELECT PAR
    DBF SET RELATION TO K INTO CHI
    DBF GO TOP
    DBF SELECT CHI
    PRINT "c1_k="; K
    PRINT "c1_kid="; KID
    DBF SELECT GRA
    PRINT "g1="; GDesc
    DBF SELECT PAR
    DBF SKIP 1
    DBF SELECT CHI
    PRINT "c2_k="; K
    DBF SELECT GRA
    PRINT "g2="; GDesc
    ' SEEK sul padre: deve propagare la catena.
    DBF SELECT PAR
    DBF SEEK "A"
    DBF SELECT CHI
    PRINT "s_k="; K
    DBF SELECT GRA
    PRINT "s_g="; GDesc
    DBF SELECT PAR
    DBF SEEK "B"
    DBF SELECT CHI
    PRINT "s2_k="; K
    DBF SELECT GRA
    PRINT "s2_g="; GDesc
    DBF CLOSE DATABASES
    KILL pp
    KILL pc
    KILL pg
    KILL ic
    KILL ig
    KILL ip
END SUB
