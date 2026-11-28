' Lambda param ARRAY inferito dall'USO (`y(0)`) nella forma FN(...) — resta un test
' del solver ODE FFI: dy/dt = -y, y(0)=1, t∈[0,1] → y(1)=e^-1 ≈ 0.367879.
' EXPECT: rows= 6|yend= 0.36788
IMPORT NUMERICAL
SUB Main()
  DIM y0(0) AS DOUBLE = {1}
  DIM traj(1023) AS DOUBLE
  DIM meta(1) AS LONG
  NUMERICAL.SOLVEIVP(FN(y(), t) AS ARRAY OF DOUBLE => {-y(0)}, y0, 0.0, 1.0, traj, meta)
  DIM rows AS LONG
  rows = meta(0)
  PRINT "rows="; rows
  PRINT "yend="; MATH.ROUND(traj((rows - 1) * (meta(1)) + 1), 6)
END SUB
