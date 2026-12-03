' MiniTest SPEED — SET RELATION padre→figlio.
' Semantica PORTABILE sulle 4 gambe: `ON <padre> TO <chiave del padre> INTO <figlio>`
' riposiziona il figlio sulla propria CHIAVE PRIMARIA uguale al valore della chiave del
' padre (l'esempio del parser è `ON Clienti TO ID INTO Ordini`). Le gambe C usano la
' chiave di TABELLA del padre; IL/PCode valutano l'espressione.
' EXPECT: rel1=  1|rel2=  2|senza=  2
IMPORT IO
IMPORT SPEED

TYPE Cliente
  ID AS LONG
  Nome AS STRING * 16
END TYPE

TYPE Ordine
  ID_Ordine AS LONG
  Importo AS LONG
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/rel_db", TRUE
  ON ERROR GOTO 0
  MKDIR W
  SPEED OPEN W + "/rel_db" ALIAS D
  SPEED USE "Clienti" FROM D OF Cliente ALIAS C INDEXED BY ID
  SPEED USE "Ordini" FROM D OF Ordine ALIAS O INDEXED BY ID_Ordine

  DIM c AS Cliente
  c.ID = 1 : c.Nome = "Uno" : SPEED PUT C, c
  c.ID = 2 : c.Nome = "Due" : SPEED PUT C, c
  DIM o AS Ordine
  o.ID_Ordine = 1 : o.Importo = 10 : SPEED PUT O, o
  o.ID_Ordine = 2 : o.Importo = 20 : SPEED PUT O, o

  SPEED SET RELATION ON C TO C.ID INTO O
  SPEED GO C, TOP
  SPEED GET C, c
  o.ID_Ordine = 0
  SPEED GET O, o
  PRINT "rel1= " + CONVERSIONS.CSTR(o.ID_Ordine)
  SPEED SKIP C, 1
  SPEED GET C, c
  o.ID_Ordine = 0
  SPEED GET O, o
  PRINT "rel2= " + CONVERSIONS.CSTR(o.ID_Ordine)

  ' Rimozione della relazione (senza TO/INTO): il figlio NON viene più riposizionato.
  SPEED SET RELATION ON C
  SPEED SKIP C, -1
  SPEED GET C, c
  SPEED GET O, o
  PRINT "senza= " + CONVERSIONS.CSTR(o.ID_Ordine)

  SPEED CLOSE DATABASES
END SUB
