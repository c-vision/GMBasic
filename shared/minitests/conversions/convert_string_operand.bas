' MiniTest: conversioni con operando STRINGA — conversione STRETTA (non prefisso VAL).
' Bug 2026-12-12: CINT/CLNG/CBYTE con stringa davano 0 su VM/C (args[0].num=0, stringa
' ignorata), CINT("42")/CLNG("42") non COMPILAVANO su C99Native (cast numerico su
' gmb_string_t), CCUR(string) lanciava FormatException su PCode. Canone managed (IL):
' CINT("42")=42, CINT("12abc")=0, CINT("2.5")=2 (half-to-even), CBYTE("300")=255,
' CCUR("12abc")=0. Tutte e 4 le gambe devono dare lo stesso output.
' EXPECT: ci: 42|ci_bad: 0|ci_even: 2|ci_neg:-2|cl: 42|cl_bad: 0|cl_even: 4|cb: 42|cb_clamp: 255|cb_bad: 0|cb_frac: 2|cc: 7.5|cc_bad: 0|ci_var: 42|cl_var: 42|cb_var: 42|cd_var: 42
SUB Main()
  PRINT "ci:"; CINT("42")
  PRINT "ci_bad:"; CINT("12abc")
  PRINT "ci_even:"; CINT("2.5")
  PRINT "ci_neg:"; CINT("-2.5")
  PRINT "cl:"; CLNG("42")
  PRINT "cl_bad:"; CLNG("12abc")
  PRINT "cl_even:"; CLNG("3.5")
  PRINT "cb:"; CBYTE("42")
  PRINT "cb_clamp:"; CBYTE("300")
  PRINT "cb_bad:"; CBYTE("12abc")
  PRINT "cb_frac:"; CBYTE("2.7")
  PRINT "cc:"; CCUR("7.5")
  PRINT "cc_bad:"; CCUR("12abc")
  DIM s AS STRING
  s = "42"
  PRINT "ci_var:"; CINT(s)
  PRINT "cl_var:"; CLNG(s)
  PRINT "cb_var:"; CBYTE(s)
  PRINT "cd_var:"; CDBL(s)
END SUB