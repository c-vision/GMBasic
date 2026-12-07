' MiniTest DBF — JOIN WITH ... FIELDS: proiezione dell'output (ordine compreso).
' Prima la clausola FIELDS veniva IGNORATA: la tabella prodotta aveva tutti i campi
' delle due sorgenti (schema sbagliato). Ora l'output contiene solo i campi elencati,
' nell'ordine dato: A.ID, A.NOME, B.DESCR (3 campi, niente EXTRA/ALTRO).
' EXPECT: join= 2|f1=ID|f2=NOME|f3=DESCR|f4=[]|r1_id=-1|r1_nome=alfa|r1_descr=uno|r2_id=-1|r2_nome=beta|r2_descr=due
IMPORT DBF
IMPORT IO

TYPE TA
  ID AS INTEGER
  Nome AS STRING * 10
  Extra AS STRING * 10
END TYPE

TYPE TB
  ID AS INTEGER
  Descr AS STRING * 12
  Altro AS STRING * 10
END TYPE

SUB Main()
    DIM p1 AS STRING
    DIM p2 AS STRING
    DIM p3 AS STRING
    p1 = "/tmp/gmb_mt_jf_a.dbf"
    p2 = "/tmp/gmb_mt_jf_b.dbf"
    p3 = "/tmp/gmb_mt_jf_out.dbf"
    KILL p1
    KILL p2
    KILL p3
    DBF CREATE p2 FROM TYPE TB
    DBF USE p2 ALIAS BB EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 1, Descr: "uno", Altro: "y1"}
    DBF APPEND RECORD {ID: 2, Descr: "due", Altro: "y2"}
    DBF CREATE p1 FROM TYPE TA
    DBF USE p1 ALIAS AA EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 1, Nome: "alfa", Extra: "x1"}
    DBF APPEND RECORD {ID: 2, Nome: "beta", Extra: "x2"}
    DBF JOIN WITH BB TO p3 FOR AA.ID = BB.ID FIELDS AA.ID, AA.Nome, BB.Descr
    DBF CLOSE DATABASES
    DBF USE p3 ALIAS J EXCLUSIVE NEW
    PRINT "join="; DBF.LASTREC()
    PRINT "f1="; DBF.FIELDNAME(1)
    PRINT "f2="; DBF.FIELDNAME(2)
    PRINT "f3="; DBF.FIELDNAME(3)
    PRINT "f4=["; DBF.FIELDNAME(4); "]"
    DBF GO TOP
    PRINT "r1_id="; (ID = 1)
    PRINT "r1_nome="; Nome
    PRINT "r1_descr="; Descr
    DBF SKIP 1
    PRINT "r2_id="; (ID = 2)
    PRINT "r2_nome="; Nome
    PRINT "r2_descr="; Descr
    DBF CLOSE
    KILL p1
    KILL p2
    KILL p3
END SUB
