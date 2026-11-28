' EXPECT: 0.5  3  9.5|0  0.166666666666667  0.333333333333333 -0.5 -0.333333333333333 -0.166666666666667|2  3  0  1|2  3  0  1|4  1|0.25 -0.3
IMPORT NUMERICAL
IMPORT TIMESERIES
SUB Main()
  DIM y(3) AS DOUBLE = {0, 1, 4, 9}
  DIM x(3) AS DOUBLE = {0, 1, 2, 3}
  DIM ct(2) AS DOUBLE
  NUMERICAL.CUMTRAPEZOID(y, x, ct)
  PRINT ct(0); ct(1); ct(2)
  DIM f6(5) AS DOUBLE
  NUMERICAL.FFTFREQ(6, 1, f6)
  PRINT f6(0); f6(1); f6(2); f6(3); f6(4); f6(5)
  DIM fs(3) AS DOUBLE
  NUMERICAL.FFTSHIFT(x, fs)
  PRINT fs(0); fs(1); fs(2); fs(3)
  DIM ifs(3) AS DOUBLE
  NUMERICAL.IFFTSHIFT(x, ifs)
  PRINT ifs(0); ifs(1); ifs(2); ifs(3)
  DIM yw() = TIMESERIES.YuleWalker(y, 2)
  PRINT yw(0); yw(1)
  DIM mc() = TIMESERIES.MaCoefficients(x, 2)
  PRINT mc(0); mc(1)
END SUB
