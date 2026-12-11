' PRINT # / PUT # / INPUT # / SEEK / LINE INPUT # su un file number MAI aperto: errore
' BASIC 56 in tutte e quattro le gambe (IL, PCode, VM/C, C99Native), con lo STESSO
' messaggio della VM/C (gmb_syscall_fileio.c fo_bad_handle), catturabile da TRY/CATCH.
' Prima erano no-op silenziosi: PRINT # non scriveva niente, PUT # e SEEK lavoravano su un
' handle inesistente, INPUT # dava stringa vuota (IL/C99Native) o errore con un altro testo,
' LINE INPUT # dava una riga vuota su IL/PCode/C99Native.
' EXPECT: print_caught=1|print_num=56|print_msg=PRINT #: file number 7 non aperto|put_caught=1|put_num=56|put_msg=PUT #: file number 7 non aperto|input_caught=1|input_num=56|input_msg=INPUT #: file number 7 non aperto|seek_caught=1|seek_num=56|seek_msg=SEEK: file number 7 non aperto|line_caught=1|line_num=56|line_msg=LINE INPUT #: file number 7 non aperto
IMPORT IO

SUB Main()
  DIM B(3) AS BYTE
  DIM S AS STRING

  TRY
    PRINT #7, "x"
    PRINT "print_caught=0"
  CATCH e AS ERR
    PRINT "print_caught=1"
    PRINT "print_num=" + LTRIM$(STR$(e.Number))
    PRINT "print_msg=" + e.Description
  END TRY

  TRY
    PUT #7, , B
    PRINT "put_caught=0"
  CATCH e AS ERR
    PRINT "put_caught=1"
    PRINT "put_num=" + LTRIM$(STR$(e.Number))
    PRINT "put_msg=" + e.Description
  END TRY

  TRY
    INPUT #7, S
    PRINT "input_caught=0"
  CATCH e AS ERR
    PRINT "input_caught=1"
    PRINT "input_num=" + LTRIM$(STR$(e.Number))
    PRINT "input_msg=" + e.Description
  END TRY

  TRY
    SEEK 7, 1
    PRINT "seek_caught=0"
  CATCH e AS ERR
    PRINT "seek_caught=1"
    PRINT "seek_num=" + LTRIM$(STR$(e.Number))
    PRINT "seek_msg=" + e.Description
  END TRY

  TRY
    LINE INPUT #7, S
    PRINT "line_caught=0"
  CATCH e AS ERR
    PRINT "line_caught=1"
    PRINT "line_num=" + LTRIM$(STR$(e.Number))
    PRINT "line_msg=" + e.Description
  END TRY
END SUB
