' MiniTest: canale JSON (JSON OPEN ... AS #n) + PRINT # / INPUT # — nessun falso errore 56.
' Dopo l'aggiunta del controllo "file number mai aperto" (errore 56) su PRINT # e INPUT #,
' un canale aperto con JSON OPEN deve restare VALIDO: il suo handle non sta nella tabella
' dei file OPEN classici (sulla VM/C vive nel registro JSON separato), ma non è un file
' number mai aperto.
' EXPECT: n= 42
IMPORT JSON
IMPORT IO

SUB Main()
  DIM h AS LONG
  DIM q AS STRING
  q = CHR(34)
  DIM doc AS JSON = JSON.PARSE("{" + q + "n" + q + ": 42}")
  JSON OPEN "jchan_io.json" FOR "WRITE" AS #h
  PRINT #h, doc
  CLOSE #h
  DIM back AS JSON
  JSON OPEN "jchan_io.json" FOR "READ" AS #h
  INPUT #h, back
  PRINT "n="; JSON.EXTRACT(back, "n")
  CLOSE #h
  KILL "jchan_io.json"
END SUB
