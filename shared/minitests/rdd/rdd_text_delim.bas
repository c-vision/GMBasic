' MiniTest RDD — driver DELIM sul motore C. Fixture read-only.
' EXPECT: delim1= foo|delim2= bar
IMPORT RDD
IMPORT IO
SUB Main()
  RDD USE "../../samples/Fixtures/data.delim" ALIAS D
  RDD GO TOP
  PRINT "delim1= "; RDD.GETFIELD(1, 2)
  RDD SKIP 1
  PRINT "delim2= "; RDD.GETFIELD(1, 2)
  RDD CLOSE 1
END SUB
