' EXPECT: print-in-S|gshared= 42|gstr=set-in-S|resumed= 100|after-clear
' ON ERROR RESUME NEXT in una PROCEDURA chiamata da Main.
'
' `ON ERROR RESUME NEXT` è il PRIMO statement della SUB, che viene chiamata da Main
' con una `CALL` (implicita). Quando il programma usa ON ERROR, il CHIAMANTE incornicia
' la chiamata in un guard per-istruzione (setjmp) e lascia il puntatore di ripresa
' (`g_err_resume`) attivo durante la call. Su C99Native il setup emetteva
' `gmb_err_resume_next()`, che fa longjmp se un guard è attivo: saltava al guard del
' CHIAMANTE e SCAVALCAVA tutto il corpo della procedura (né assegnazioni né PRINT).
' Ora il setup attiva solo la modalità (`gmb_err_resume_mode_on()`), senza longjmp.
'
' Copre due casi: una SUB senza errore (deve eseguire tutto) e una SUB con un errore
' reale (divisione per zero) che deve riprendere dall'istruzione successiva.
DIM gshared AS DOUBLE
DIM gstr AS STRING
SUB NoErr()
  ON ERROR RESUME NEXT
  DIM q AS DOUBLE
  q = 5
  gshared = 42
  gstr = "set-in-S"
  PRINT "print-in-S"
END SUB
SUB WithErr()
  DIM z AS DOUBLE
  DIM r AS DOUBLE
  ON ERROR RESUME NEXT
  z = 0
  r = 100
  r = 10 / z
  PRINT "resumed="; r
  ON ERROR GOTO 0
  PRINT "after-clear"
END SUB
SUB Main()
  gshared = 0
  gstr = ""
  NoErr()
  PRINT "gshared="; gshared
  PRINT "gstr="; gstr
  WithErr()
END SUB
