' MiniTest — INSTR con sorgente/needle VUOTI e start ai limiti (4 gambe).
'
' Canone (StringUtils.Instr managed, usato da IL/PCode): con start 0-based
' `start >= chars` restituisce 0; un needle VUOTO in una sorgente NON vuota
' restituisce la posizione di start (1). Prima VM-C/C99Native avevano un
' off-by-one (`start - 1 > units`): `INSTR("", "")` dava 1 invece di 0 e
' `INSTR(chars+1, s, "")` dava 1 invece di 0 (divergenza 2-vs-2).
' EXPECT: needle-empty|both-empty|empty-src|not-found|start-end|at-end|tail|whole
SUB Main()
  IF INSTR("abc", "") = 1 THEN PRINT "needle-empty"
  IF INSTR("", "") = 0 THEN PRINT "both-empty"
  IF INSTR("", "a") = 0 THEN PRINT "empty-src"
  IF INSTR("abc", "z") = 0 THEN PRINT "not-found"
  IF INSTR(4, "abc", "") = 0 THEN PRINT "start-end"
  IF INSTR(3, "abc", "c") = 3 THEN PRINT "at-end"
  IF INSTR(2, "abc", "bc") = 2 THEN PRINT "tail"
  IF INSTR("abc", "abc") = 1 THEN PRINT "whole"
END SUB
