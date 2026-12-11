' MiniTest — errori I/O con testo canonico sulle quattro gambe (IL, PCode, VM/C,
' C99Native): 55 "file già aperto" e 54 "modalità errata", catturabili da TRY/CATCH.
' Prima: PCode lasciava passare la riapertura e lanciava un'eccezione .NET non
' catturabile ("Stream does not support writing") sulla scrittura su un file FOR INPUT;
' IL e C99Native non davano errore; la VM/C sovrascriveva l'handle del file number.
' EXPECT: reopen_num=55|reopen_msg=OPEN: file number 2 già aperto|w_num=54|w_msg=PRINT #: file number 1 aperto in sola lettura|r_num=54|r_msg=INPUT #: file number 2 aperto in sola scrittura
IMPORT IO

SUB Main()
  DIM s AS STRING
  OPEN "gmb_mt_io_mode.txt" FOR OUTPUT AS #1
  CLOSE #1

  ' 55: lo stesso file number riaperto senza CLOSE.
  OPEN "gmb_mt_io_mode.txt" FOR INPUT AS #2
  TRY
    OPEN "gmb_mt_io_mode.txt" FOR INPUT AS #2
    PRINT "reopen_num=0"
    PRINT "reopen_msg="
  CATCH e AS ERR
    PRINT "reopen_num=" + LTRIM$(STR$(e.Number))
    PRINT "reopen_msg=" + e.Description
  END TRY
  CLOSE #2

  ' 54: scrittura su un file aperto FOR INPUT (sola lettura).
  OPEN "gmb_mt_io_mode.txt" FOR INPUT AS #1
  TRY
    PRINT #1, "x"
    PRINT "w_num=0"
    PRINT "w_msg="
  CATCH e AS ERR
    PRINT "w_num=" + LTRIM$(STR$(e.Number))
    PRINT "w_msg=" + e.Description
  END TRY
  CLOSE #1

  ' 54: lettura da un file aperto FOR OUTPUT (sola scrittura).
  OPEN "gmb_mt_io_mode2.txt" FOR OUTPUT AS #2
  TRY
    INPUT #2, s
    PRINT "r_num=0"
    PRINT "r_msg="
  CATCH e AS ERR
    PRINT "r_num=" + LTRIM$(STR$(e.Number))
    PRINT "r_msg=" + e.Description
  END TRY
  CLOSE #2

  KILL "gmb_mt_io_mode.txt"
  KILL "gmb_mt_io_mode2.txt"
END SUB
