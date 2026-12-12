' MiniTest — INPUT # su un target numerico: il campo CSV passa per VAL (parser a
' PREFISSO) dopo la mappatura booleana di WRITE # (TRUE/FALSE → -1/0). Prima IL e
' PCode usavano double.TryParse: "12abc" dava 0, mentre C99Native e VM/C davano 12
' (atof = gmb_string_to_double). INPUT # tiene TRUE = -1, diverso da LINE INPUT #
' (che passa per VAL puro e dà 0: io/line_input_val_prefix.bas).
' EXPECT: n=[ 12 ]|m=[-3.5 ]|b=[-1 ]|c=[ 0 ]
IMPORT IO

SUB Main()
  DIM n AS INTEGER
  DIM m AS DOUBLE
  DIM b AS INTEGER
  DIM c AS INTEGER

  OPEN "/tmp/gmb_mt_inhashp.txt" FOR OUTPUT AS #1
  PRINT #1, "12abc"
  PRINT #1, "-3.5xyz"
  PRINT #1, "TRUE"
  PRINT #1, "FALSE"
  CLOSE #1

  OPEN "/tmp/gmb_mt_inhashp.txt" FOR INPUT AS #1
  INPUT #1, n
  INPUT #1, m
  INPUT #1, b
  INPUT #1, c
  CLOSE #1

  PRINT "n=["; n; "]|m=["; m; "]|b=["; b; "]|c=["; c; "]"
  KILL "/tmp/gmb_mt_inhashp.txt"
END SUB
