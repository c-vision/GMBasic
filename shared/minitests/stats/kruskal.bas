' EXPECT: h= 3.857143|p= 0.049535|df= 1
IMPORT STATS
SUB Main()
  DIM g(1, 2) AS DOUBLE
  g = {{1, 2, 3}, {4, 5, 6}}
  DIM r AS STATS.TestResult = STATS.Kruskal(g)
  PRINT "h="; MATH.ROUND(r.Statistic, 6)
  PRINT "p="; MATH.ROUND(r.PValue, 6)
  PRINT "df="; r.DegreesOfFreedom
END SUB
