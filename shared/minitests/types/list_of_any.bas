' LIST OF ANY: elementi dinamici (gmb_val_t). Add/Insert boxano secondo il TIPO
' dell'argomento; lettura l(i)/FOR EACH/TYPENAME rendono il valore a runtime;
' `la(i)=v` ri-boxa; `+` dinamico concatena se uno dei due è STRINGA, altrimenti somma
' (canone VM/C OP_ADD). Parità IL/PCode/VM-C/C99Native.
' EXPECT: cnt= 4|n= 10|sum=10hello|concat=midhello|rev=hellomid|s=mid!|elem0= 10 :DOUBLE|v= 10 :DOUBLE|v=mid:STRING|v=hello:STRING|v= 3.5 :DOUBLE|a0= 99 :DOUBLE|a1=changed:STRING|acc=[s 0][0][s 1][10][s 2][20][s 3][30][s 4][40]|tot= 100
SUB Main()
  DIM la AS LIST OF ANY
  la.Add(10)
  la.Add("hello")
  la.Add(3.5)
  la.Insert(1, "mid")
  PRINT "cnt="; la.Count
  DIM n AS DOUBLE
  n = la(0)
  PRINT "n="; n
  PRINT "sum="; la(0) + la(2)
  PRINT "concat="; la(1) + la(2)
  PRINT "rev="; la(2) + la(1)
  DIM s$
  s$ = la(1) + "!"
  PRINT "s="; s$
  PRINT "elem0="; la(0); ":"; TYPENAME(la(0))
  FOR EACH v IN la
    PRINT "v="; v; ":"; TYPENAME(v)
  NEXT
  la(0) = 99
  la(1) = "changed"
  PRINT "a0="; la(0); ":"; TYPENAME(la(0))
  PRINT "a1="; la(1); ":"; TYPENAME(la(1))

  DIM lb AS LIST OF ANY
  DIM i AS INTEGER
  FOR i = 0 TO 4
    lb.Add("s" + STR$(i))
    lb.Add(i * 10)
  NEXT
  DIM acc$
  acc$ = ""
  FOR EACH w IN lb
    acc$ = acc$ + "[" + w + "]"
  NEXT
  PRINT "acc="; acc$
  DIM tot AS DOUBLE
  tot = 0
  FOR i = 0 TO 9
    IF TYPENAME(lb(i)) = "DOUBLE" THEN tot = tot + lb(i)
  NEXT
  PRINT "tot="; tot
END SUB