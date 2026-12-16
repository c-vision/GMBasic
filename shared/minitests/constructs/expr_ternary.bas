' EXPECT: t1=t|t2=f|n1= 10|nest=b|nest2=b|s=ok|n= 7|done
SUB Main()
    PRINT "t1="; (1 > 0 ? "t" : "f")
    PRINT "t2="; (1 < 0 ? "t" : "f")
    PRINT "n1="; (2 > 1 ? 10 : 20)
    PRINT "nest="; (0 = 0 ? 1 = 2 ? "a" : "b" : "c")
    PRINT "nest2="; (1 = 0 ? "a" : 2 > 1 ? "b" : "c")
    DIM s AS STRING
    s = (2 > 1 ? "ok" : "no")
    PRINT "s="; s
    DIM n AS INTEGER
    n = (2 > 1 ? 7 : 9)
    PRINT "n="; n
    PRINT "done"
END SUB
