' CLOSE # / GET # su un file number MAI aperto: errore BASIC 56 in tutte e quattro
' le gambe (IL, PCode, VM/C, C99Native), con lo STESSO messaggio, catturabile da
' ON ERROR GOTO e TRY/CATCH. Prima PCode era silenzioso su CLOSE e dava errore 5
' (testo sbagliato) su GET, IL dava ArgumentException non catturabile su GET e
' C99Native era silenzioso su entrambi.
' EXPECT: close_caught=1|close_num=56|close_msg=CLOSE #: file number 7 non aperto|close_handler=1|close_herr=56|close_hmsg=CLOSE #: file number 7 non aperto|get_caught=1|get_num=56|get_msg=GET #: file number 7 non aperto|get_handler=1|get_herr=56|get_hmsg=GET #: file number 7 non aperto
IMPORT IO

SUB Main()
  DIM B(3) AS BYTE

  ' TRY/CATCH: l'errore è catturabile e porta numero e testo.
  TRY
    CLOSE #7
    PRINT "close_caught=0"
  CATCH e AS ERR
    PRINT "close_caught=1"
    PRINT "close_num=" + LTRIM$(STR$(e.Number))
    PRINT "close_msg=" + e.Description
  END TRY

  ' ON ERROR GOTO: handler esplicito, poi si prosegue.
  ON ERROR GOTO CloseBad
  CLOSE #7
  PRINT "close_handler=0"
  GOTO AfterClose
CloseBad:
  PRINT "close_handler=1"
  PRINT "close_herr=" + LTRIM$(STR$(ERR.Number))
  PRINT "close_hmsg=" + ERR.Description
AfterClose:
  ON ERROR GOTO 0

  TRY
    GET #7, 1, B
    PRINT "get_caught=0"
  CATCH e AS ERR
    PRINT "get_caught=1"
    PRINT "get_num=" + LTRIM$(STR$(e.Number))
    PRINT "get_msg=" + e.Description
  END TRY

  ON ERROR GOTO GetBad
  GET #7, 1, B
  PRINT "get_handler=0"
  GOTO AfterGet
GetBad:
  PRINT "get_handler=1"
  PRINT "get_herr=" + LTRIM$(STR$(ERR.Number))
  PRINT "get_hmsg=" + ERR.Description
AfterGet:
  ON ERROR GOTO 0
END SUB
