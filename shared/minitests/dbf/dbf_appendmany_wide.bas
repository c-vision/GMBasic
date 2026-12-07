' MiniTest DBF — APPENDMANY di un array UDT con campi lunghi e caratteri speciali.
' La tabella ha 18 campi C(250) oltre a ID: il record supera i 4096 byte. Prima il
' percorso array-UDT componeva un CSV in char[4096] con celle char[1024]: la coda dei
' campi spariva e una virgola dentro un valore spostava i campi successivi. Ora i
' valori viaggiano come LISTA (dynamic), quindi virgola e virgolette restano nel
' campo giusto e i 18 campi arrivano interi.
' EXPECT: n= 2|f01_ok=-1|f01_len= 5|tail1=TAIL1|len18= 250|tail2=TAIL2|len18b= 250|id2=-1
IMPORT DBF
IMPORT IO

TYPE TWide
  ID AS INTEGER
  F01 AS STRING * 250
  F02 AS STRING * 250
  F03 AS STRING * 250
  F04 AS STRING * 250
  F05 AS STRING * 250
  F06 AS STRING * 250
  F07 AS STRING * 250
  F08 AS STRING * 250
  F09 AS STRING * 250
  F10 AS STRING * 250
  F11 AS STRING * 250
  F12 AS STRING * 250
  F13 AS STRING * 250
  F14 AS STRING * 250
  F15 AS STRING * 250
  F16 AS STRING * 250
  F17 AS STRING * 250
  F18 AS STRING * 250
END TYPE

SUB Main()
    DIM q AS STRING
    DIM k1 AS STRING
    DIM k2 AS STRING
    q = CHR$(34)
    k1 = REPEAT("x", 245) + "TAIL1"
    k2 = REPEAT("y", 245) + "TAIL2"
    DIM recs(1) AS TWide
    recs(0).ID = 1
    recs(0).F01 = "a,b" + q + "c"
    recs(0).F18 = k1
    recs(1).ID = 2
    recs(1).F01 = "z"
    recs(1).F18 = k2
    KILL "/tmp/gmb_mt_aw.dbf"
    DBF CREATE "/tmp/gmb_mt_aw.dbf" FROM TYPE TWide
    DBF USE "/tmp/gmb_mt_aw.dbf" ALIAS W EXCLUSIVE NEW
    PRINT "n="; DBF.APPENDMANY(recs)
    DBF GO TOP
    PRINT "f01_ok="; (F01 = ("a,b" + q + "c"))
    PRINT "f01_len="; LEN(F01)
    PRINT "tail1="; RIGHT$(F18, 5)
    PRINT "len18="; LEN(F18)
    DBF SKIP 1
    PRINT "tail2="; RIGHT$(F18, 5)
    PRINT "len18b="; LEN(F18)
    PRINT "id2="; (ID = 2)
    DBF CLOSE
    KILL "/tmp/gmb_mt_aw.dbf"
END SUB
