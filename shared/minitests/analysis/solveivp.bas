' EXPECT: rows= 2|cols= 2|yend= 0
' SolveIvp FFI: traiettoria piatta rows×(n+1) in out_, meta=[rows,cols].
' dy/dt = -1, y(0)=1, t∈[0,1] → (t, y); y_finale ≈ 0.
IMPORT NUMERICAL
SUB Main()
  DIM y0(0) AS DOUBLE = {1}
  DIM traj(1023) AS DOUBLE
  DIM meta(1) AS LONG
  NUMERICAL.SOLVEIVP(FN(y(), t) AS ARRAY OF DOUBLE => {-1}, y0, 0.0, 1.0, traj, meta)
  DIM rows AS LONG
  DIM cols AS LONG
  rows = meta(0)
  cols = meta(1)
  PRINT "rows="; rows
  PRINT "cols="; cols
  PRINT "yend="; MATH.ROUND(traj((rows - 1) * cols + 1), 6)
END SUB
