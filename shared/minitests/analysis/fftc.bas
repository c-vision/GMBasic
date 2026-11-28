' EXPECT: 0  0  1  0|0  1  0  1
IMPORT NUMERICAL
SUB Main()
  DIM x(3) AS DOUBLE = {1, 0, -1, 0}
  DIM imz(3) AS DOUBLE = {0, 0, 0, 0}
  DIM fr(3) AS DOUBLE, fi(3) AS DOUBLE
  NUMERICAL.FFTCOMPLEX(x, imz, fr, fi)
  PRINT fr(0); fi(0); fr(1); fi(1)
  DIM rr(3) AS DOUBLE, ri(3) AS DOUBLE
  NUMERICAL.IFFTCOMPLEX(x, imz, rr, ri)
  PRINT rr(0); rr(1); rr(2); rr(3)
END SUB
