' MiniTest — OPEN su un file INESISTENTE: errore BASIC 53 "impossibile aprire il file"
' in tutte e quattro le gambe (IL, PCode, VM/C, C99Native), catturabile da TRY/CATCH e
' ON ERROR. Prima PCode e C99Native ingoiavano il fallimento e il programma continuava
' (usciva 0), mentre la VM/C dava 53. Percorso RELATIVO: il messaggio è identico su ogni
' gamba e non dipende da una cartella temporanea.
' EXPECT: open_caught=1|open_num=53|open_msg=OPEN "gmb_mt_open_missing.txt" FOR INPUT: impossibile aprire il file|open_handler=1|open_herr=53|open_hmsg=OPEN "gmb_mt_open_missing.txt" FOR INPUT: impossibile aprire il file
IMPORT IO

SUB Main()
  ' TRY/CATCH: l'errore è catturabile e porta numero e testo canonici.
  TRY
    OPEN "gmb_mt_open_missing.txt" FOR INPUT AS #1
    PRINT "open_caught=0"
  CATCH e AS ERR
    PRINT "open_caught=1"
    PRINT "open_num=" + LTRIM$(STR$(e.Number))
    PRINT "open_msg=" + e.Description
  END TRY

  ' ON ERROR GOTO: handler esplicito, poi si prosegue.
  ON ERROR GOTO OpenBad
  OPEN "gmb_mt_open_missing.txt" FOR INPUT AS #1
  PRINT "open_handler=0"
  GOTO AfterOpen
OpenBad:
  PRINT "open_handler=1"
  PRINT "open_herr=" + LTRIM$(STR$(ERR.Number))
  PRINT "open_hmsg=" + ERR.Description
AfterOpen:
  ON ERROR GOTO 0
END SUB
