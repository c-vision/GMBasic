' MiniTest RDD — driver CSV sul motore C. Fixture read-only.
' EXPECT: csv1= Alice|csv2= Bob
IMPORT RDD
IMPORT IO
SUB Main()
  RDD USE "../../samples/Fixtures/people.csv" ALIAS P
  RDD GO TOP
  PRINT "csv1= "; RDD.GETFIELD(1, 2)
  RDD SKIP 1
  PRINT "csv2= "; RDD.GETFIELD(1, 2)
  RDD CLOSE 1
END SUB
