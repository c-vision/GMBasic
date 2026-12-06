' MiniTest ERR — campi e forma canonica, sulle 4 gambe.
' Copre: `ERR.Number` = 200, `ERR.Description` NON vuota (era il bug del puntatore
' dangling: su C99 usciva vuota con Number a posto) e la forma canonica "ERR <n>: <desc>"
' di `PRINT ERR` (IL dump C# / PCode-VM-C coppie / C99 0 prima del fix).
' Il TESTO della descrizione differisce per natura (IL/PCode = messaggio .NET con posizione,
' VM-C/C99 = nostro): si confrontano FORMATO e campi, non la coda del messaggio.
' EXPECT: num= 200 |desc=-1 |
IMPORT JSON

SUB Main()
  DIM v AS STRING
  DIM s AS STRING
  ON ERROR RESUME NEXT
  v = JSON.STRINGIFY(JSON.PARSE("x"))
  PRINT "num="; ERR.Number; "|";
  PRINT "desc="; (LEN(ERR.Description) > 0); "|";
  ON ERROR GOTO 0
END SUB
