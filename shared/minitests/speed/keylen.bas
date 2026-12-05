' MiniTest SPEED — chiavi TESTUALI lunghe (> 64 byte): la chiave è l'INTERO UTF-8
' del campo, non un prefisso. Le due PK sono uguali nei primi 64 byte e diverse dopo:
' un troncamento a 64 le farebbe collassare in UN solo record (e il SEEK fallirebbe).
' EXPECT: righe=  3|nome1= uno|nome2= due|nome3= tre|dopo delete=  2|seek rimosso=  7
IMPORT IO
IMPORT SPEED

TYPE Riga
  K AS STRING * 96
  Nome AS STRING * 8
  N AS LONG
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/keylen_db", TRUE
  ON ERROR GOTO 0
  MKDIR W
  SPEED OPEN W + "/keylen_db" ALIAS D
  SPEED USE "T" FROM D OF Riga ALIAS T INDEXED BY K

  ' Due chiavi da 96 byte: stesso prefisso di 64, differenza al byte 80.
  DIM sbase AS STRING = ""
  DIM i AS LONG
  FOR i = 1 TO 96
    sbase = sbase + "A"
  NEXT
  DIM k1 AS STRING
  DIM k2 AS STRING
  DIM k3 AS STRING
  k1 = sbase
  k2 = LEFT$(sbase, 80) + "B" + RIGHT$(sbase, 15)
  k3 = LEFT$(sbase, 70) + "C" + RIGHT$(sbase, 25)

  DIM r AS Riga
  r.K = k1 : r.Nome = "uno" : r.N = 1 : SPEED PUT T, r
  r.K = k2 : r.Nome = "due" : r.N = 2 : SPEED PUT T, r
  ' Stessa chiave lunga anche dal percorso del RECORD LETTERALE ({...}).
  SPEED PUT T, {K: k3, Nome: "tre", N: 3}

  DIM out() AS Riga
  DIM n AS LONG
  SPEED SELECT T.K INTO out() OF Riga FROM T
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "righe= " + CONVERSIONS.CSTR(n)

  r.K = ""
  r.Nome = ""
  r.N = 0
  SPEED SEEK T, k1
  SPEED GET T, r
  PRINT "nome1= " + r.Nome
  r.K = ""
  r.Nome = ""
  r.N = 0
  SPEED SEEK T, k2
  SPEED GET T, r
  PRINT "nome2= " + r.Nome
  r.K = ""
  r.Nome = ""
  r.N = 0
  SPEED SEEK T, k3
  SPEED GET T, r
  PRINT "nome3= " + r.Nome

  ' DELETE per UDT: la chiave è K (INDEXED BY), quindi 96 byte.
  r.K = k2 : r.N = 2 : SPEED DELETE T, r
  SPEED SELECT T.K INTO out() OF Riga FROM T
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "dopo delete= " + CONVERSIONS.CSTR(n)

  ' SEEK della chiave rimossa: la GET non tocca la destinazione (N resta 7).
  r.N = 7
  SPEED SEEK T, k2
  SPEED GET T, r
  PRINT "seek rimosso= " + CONVERSIONS.CSTR(r.N)
  SPEED CLOSE DATABASES
END SUB
