' MiniTest NAMESPACE ANALYSIS — tutte le 44 funzioni della superficie.
'
' Copre: descrittive, regressione/PCA/KMeans, serie temporali (ARIMA/Holt-Winters/
' ADF/Yule-Walker/MA), interpolazioni, integrazione/derivata, ODE (SolveOde/SolveIvp/
' Integrate/Simpson), FFT/IFFT (reali/complesse/rfft/irfft), spline (Splrep/Splev).
' Derivato dai MiniTest per-funzione (stessi input e oracoli).
' Scopo: verificare la STESSA versione del namespace sui 4 backend, non un'applicazione.
' EXPECT: interp:  3 , 3 , 2|interp2:  3 , 3 , 5|euclid:  30|yw:  1.33333333333333 , 0.333333333333333|ma:  0.5 , 0.057143|4.8|5|3.3466401061363|11.2|0.05905996194|-1.493861607143|3|-0.058600903867|9.5|2.25|6.5|4|6.25|6.21875|9|6.5|40|0.5  3  9.5|0  0.166666666666667  0.333333333333333 -0.5 -0.333333333333333 -0.166666666666667|2  3  0  1|2  3  0  1|4  1|0.25 -0.3|1.96|0.2|0.999375650364|1|10.5|-4.220358|0.792388|0.024221|-0.792388|9.16044|11.023513|F= 4.8|adf_stat= 0  adf_p= 0.75|pca= ok|0.333333333333332|0.333333333333333|0.367879774412498|rows= 2|cols= 2|yend= 0|splev= 12.25|splrep_ok= 1|f00= 3|y00= 0|0  0  1  0|0  1  0  1|rfft_ok= 1|irfft0= 0.25|d= 6
IMPORT STATS
IMPORT STATS
IMPORT MULTIVARIATE


IMPORT MULTIVARIATE
IMPORT TIMESERIES
IMPORT SIGNAL
IMPORT INTERP
IMPORT NUMERICAL
IMPORT VECTOR
SUB A_analysis_interp_real()
    DIM x() = {0, 1, 2, 3, 4}
    DIM y() = {0, 2, 4, 6, 8}
    PRINT "interp: "; NUMERICAL.InterpolateLinear(x, y, 1.5); ","; NUMERICAL.CubicSpline(x, y, 1.5); ","; NUMERICAL.InterpolateStep(x, y, 1.5)
    PRINT "interp2: "; NUMERICAL.InterpolatePchip(x, y, 1.5); ","; NUMERICAL.InterpolatePolynomial(x, y, 1.5); ","; NUMERICAL.InterpolateSpline(x, y, 2.5)
    PRINT "euclid: "; VECTOR.EuclideanDistanceSquared(x, y)
    DIM d() = {1, 2, 3, 4, 5, 6}
    DIM yw() = TIMESERIES.YuleWalker(d, 2)
    PRINT "yw: "; yw(0); ","; yw(1)
    DIM ma() = TIMESERIES.MaCoefficients(d, 2)
    PRINT "ma: "; ma(0); ","; MATH.ROUND(ma(1), 6)
END SUB


SUB A_desc()
  DIM d(4) AS DOUBLE = {5, 2, 9, 1, 7}
  PRINT STATS.MEAN(d)
  PRINT STATS.MEDIAN(d)
  PRINT STATS.STDDEV(d, 1)
  PRINT STATS.VARIANCE(d, 1)
  PRINT ROUND(STATS.SKEWNESS(d), 12)
  PRINT ROUND(STATS.KURTOSIS(d), 12)
  PRINT ROUND(STATS.MAD(d), 12)
  DIM e(4) AS DOUBLE = {9, 4, 3, 6, 8}
  PRINT ROUND(STATS.CORRELATION(d, e), 12)
END SUB


SUB A_num()
  DIM x(3) AS DOUBLE = {0, 1, 2, 3}
  DIM y(3) AS DOUBLE = {0, 1, 4, 9}
  PRINT NUMERICAL.Trapezoid(y, x)
  PRINT NUMERICAL.CubicSpline(x, y, 1.5)
  PRINT NUMERICAL.InterpolateLinear(x, y, 2.5)
  PRINT NUMERICAL.InterpolateStep(x, y, 2.5)
  PRINT NUMERICAL.InterpolatePolynomial(x, y, 2.5)
  PRINT NUMERICAL.InterpolatePchip(x, y, 2.5)
  PRINT NUMERICAL.InterpolateClamp(x, y, 5)
  PRINT NUMERICAL.InterpolateGeneric("linear", x, y, 2.5)
  PRINT VECTOR.EuclideanDistanceSquared(x, y)
END SUB


SUB A_arr()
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


SUB A_udt()
  DIM x(3) AS DOUBLE = {1, 2, 3, 4}
  DIM y(3) AS DOUBLE = {2.1, 4.2, 6.1, 8.0}
  DIM r AS STATS.TestResult
  r = STATS.Regress(x, y)
  PRINT ROUND(r.Slope, 12)
  PRINT ROUND(r.Intercept, 12)
  PRINT ROUND(r.R2, 12)
  DIM d(4) AS DOUBLE = {1, 2, 10, 11}
  ' out() = centri(k) + assegnazioni(n): k=2, n=5 → servono 7 slot (0..6).
  DIM ko(6) AS DOUBLE
  CALL MULTIVARIATE.KMEANS(d, 2, ko)
  PRINT ko(0)
  PRINT ko(1)
END SUB


SUB A_arima_hw()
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
END SUB


SUB A_anova()
  DIM g(1, 3) AS DOUBLE
  g = {{2.0, 3.0, 4.0, 5.0}, {4.0, 5.0, 6.0, 7.0}}
  DIM aov AS STATS.TestResult
  aov = STATS.Anova(g)
  PRINT "F="; MATH.ROUND(aov.FValue, 4)
END SUB


SUB A_adftest()
  DIM d(49) AS DOUBLE
  FOR i = 0 TO 49: d(i) = i: NEXT
  DIM r() AS DOUBLE = TIMESERIES.ADFTEST(d)
  PRINT "adf_stat="; ROUND(r(0), 6); " adf_p="; ROUND(r(1), 6)
END SUB


SUB A_pca()
  DIM data(3, 1) AS DOUBLE
  data(0,0) = 1 : data(0,1) = 2
  data(1,0) = 2 : data(1,1) = 3
  data(2,0) = 3 : data(2,1) = 4
  data(3,0) = 4 : data(3,1) = 5
  DIM po(5) AS DOUBLE
  CALL MULTIVARIATE.PCA(data, po)
  PRINT "pca= ok"
END SUB


SUB A_ode()
  PRINT NUMERICAL.Integrate(FN(x) => x * x, 0, 1)
  PRINT NUMERICAL.Simpson(FN(x) => x * x, 0, 1, 256)
  DIM ys(10) AS DOUBLE
  NUMERICAL.SolveOde({ |t, y| RETURN -y }, 1.0, 0.0, 1.0, 10, ys)
  PRINT ys(10)
END SUB


SUB A_solveivp()
  DIM y0(0) AS DOUBLE = {1}
  DIM traj(1023) AS DOUBLE
  DIM meta(1) AS LONG
  NUMERICAL.SolveIvp(FN(y(), t AS DOUBLE) AS ARRAY OF DOUBLE => {-1}, y0, 0.0, 1.0, traj, meta)
  DIM rows = meta(0)
  DIM cols = meta(1)
  PRINT "rows="; rows
  PRINT "cols="; cols
  PRINT "yend="; MATH.ROUND(traj((rows - 1) * cols + 1), 6)
END SUB


SUB A_splev()
  DIM xs(4) AS DOUBLE = {0, 1, 2, 3, 4}
  DIM ys(4) AS DOUBLE = {1, 4, 9, 16, 25}
  DIM sp() = INTERP.SPLREP(xs, ys)
  DIM xq(0) AS DOUBLE = {2.5}
  DIM sv() = INTERP.SPLEV(sp, xq)
  PRINT "splev="; ROUND(sv(0), 6)
END SUB


SUB A_splrep()
  DIM xs(4) AS DOUBLE = {0, 1, 2, 3, 4}
  DIM ys(4) AS DOUBLE = {1, 4, 9, 16, 25}
  DIM sp() = INTERP.SPLREP(xs, ys)
  PRINT "splrep_ok="; IIF(LEN(sp) > 0, 1, 0)
END SUB


SUB A_fft_ifft()
  DIM x(3) AS DOUBLE = {0, 1, 2, 3}
  DIM re(3) AS DOUBLE, im(3) AS DOUBLE
  NUMERICAL.Fft(x, re, im)
  PRINT "f00="; MATH.ROUND(re(0), 4)
  DIM yr(3) AS DOUBLE, yi(3) AS DOUBLE
  NUMERICAL.Ifft(re, im, yr, yi)
  PRINT "y00="; MATH.ROUND(yr(0), 4)
END SUB


SUB A_fftc()
  DIM x(3) AS DOUBLE = {1, 0, -1, 0}
  DIM imz(3) AS DOUBLE = {0, 0, 0, 0}
  DIM fr(3) AS DOUBLE, fi(3) AS DOUBLE
  NUMERICAL.FftComplex(x, imz, fr, fi)
  PRINT fr(0); fi(0); fr(1); fi(1)
  DIM rr(3) AS DOUBLE, ri(3) AS DOUBLE
  NUMERICAL.IfftComplex(x, imz, rr, ri)
  PRINT rr(0); rr(1); rr(2); rr(3)
END SUB


SUB A_rfft()
  DIM x(7) AS DOUBLE
  FOR i = 0 TO 7: x(i) = COS(2 * 3.141592653589793 * i / 8): NEXT
  DIM rf() = SIGNAL.RFFT(x)
  PRINT "rfft_ok="; IIF(LEN(rf) > 0, 1, 0)
END SUB


SUB A_irfft()
  DIM re(4) AS DOUBLE = {1, 0.5, 0, 0, 0}
  DIM im(4) AS DOUBLE = {0, 0, 0, 0, 0}
  DIM ir() = SIGNAL.IRFFT(re, im)
  PRINT "irfft0="; ROUND(ir(0), 6)
END SUB


SUB A_differentiate()
  DIM d = NUMERICAL.Differentiate(FN(x AS DOUBLE) AS DOUBLE => x * x, 3.0)
  PRINT "d="; MATH.ROUND(d, 6)
END SUB


SUB Main()
  A_analysis_interp_real()
  A_desc()
  A_num()
  A_arr()
  A_udt()
  A_arima_hw()
  A_anova()
  A_adftest()
  A_pca()
  A_ode()
  A_solveivp()
  A_splev()
  A_splrep()
  A_fft_ifft()
  A_fftc()
  A_rfft()
  A_irfft()
  A_differentiate()
END SUB
