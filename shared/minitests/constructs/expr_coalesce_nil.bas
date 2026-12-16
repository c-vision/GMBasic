' EXPECT: c1=fb|c2= 5|c3=-1
SUB Main()
    PRINT "c1="; (NIL ?? "fb")
    PRINT "c2="; (NIL ?? 5)
    PRINT "c3="; (NIL ?? 5) > 3
END SUB
