' ARIMA/HoltWinters via TIMESERIES (FFI). ARIMA ha out piatto:
'   out(0)=AIC, out(1..p)=AR, out(1+p..p+q)=MA, out(1+p+q..)=Fitted(nd).
' La seconda HoltWinters è la STESSA dell'inizio: una seconda chiamata deve dare lo stesso
' risultato (la prima versione in C leggeva `level[1..period-1]`/`trend[1..period-1]` mai
' assegnati: sul nativo il malloc di macOS li dava a zero per caso, su wasm no).
' EXPECT: -4.220358|0.792388|0.024221|-0.792388|9.16044|11.023513|9.16044|11.023513
IMPORT TIMESERIES
SUB Main()
  DIM s(14) AS DOUBLE = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 9, 8, 7, 6, 5}
  DIM o(16) AS DOUBLE
  CALL TIMESERIES.ARIMA(s, 1, 1, 1, o)
  PRINT ROUND(o(0), 6)
  PRINT ROUND(o(1), 6)
  PRINT ROUND(o(2), 6)
  PRINT ROUND(o(3 + 13), 6)
  DIM fc(14) AS DOUBLE
  DIM mse AS DOUBLE = TIMESERIES.HOLTWINTERS(s, 0.2, 0.1, 0.1, 4, fc)
  PRINT ROUND(fc(14), 6)
  PRINT ROUND(mse, 6)
  DIM fc2(14) AS DOUBLE
  DIM mse2 AS DOUBLE = TIMESERIES.HOLTWINTERS(s, 0.2, 0.1, 0.1, 4, fc2)
  PRINT ROUND(fc2(14), 6)
  PRINT ROUND(mse2, 6)
END SUB
