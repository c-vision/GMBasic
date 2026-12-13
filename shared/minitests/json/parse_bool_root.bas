' MiniTest JSON — BOOLEANO come RADICE di JSON.PARSE.
' `JSON.STRINGIFY(JSON.PARSE("true"))` deve rendere "true" e il tipo deve restare BOOL
' (TYPENAME BIT): prima VM/C perdeva il tag (gmb_bf_758 ritornava -1/0 senza
' num_bt=GMB_BT_BOOL) e STRINGIFY rendeva "-1"/"0" invece di "true"/"false".
' bool_parse.bas copre i booleani DENTRO un oggetto; qui il caso scalare-radice.
' EXPECT: t=true|f=false|tn=BIT|nt=42|inline=true
IMPORT JSON
SUB Main()
  DIM t AS JSON
  t = JSON.PARSE("true")
  PRINT "t="; JSON.STRINGIFY(t)
  DIM f AS JSON
  f = JSON.PARSE("false")
  PRINT "f="; JSON.STRINGIFY(f)
  PRINT "tn="; TYPENAME(t)
  DIM n AS JSON
  n = JSON.PARSE("42")
  PRINT "nt="; JSON.STRINGIFY(n)
  PRINT "inline="; JSON.STRINGIFY(JSON.PARSE("true"))
END SUB
