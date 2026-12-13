' MiniTest RDD — driver SDF sul motore C. Fixture read-only (una riga = un record).
' EXPECT: sdf1= first-record-line|sdf2= second-record-line
IMPORT RDD
IMPORT IO
SUB Main()
  RDD USE "../../samples/Fixtures/data.sdf" ALIAS S
  RDD GO TOP
  PRINT "sdf1= "; RDD.GETFIELD(1, 1)
  RDD SKIP 1
  PRINT "sdf2= "; RDD.GETFIELD(1, 1)
  RDD CLOSE 1
END SUB
