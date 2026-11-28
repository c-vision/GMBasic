' numerical.inc — namespace NUMERICAL via FFI (libgmbmath).
'
' FFT/IFFT (convenzione storica MathNet: forward ×1/√n, inverse ×1/√n dopo la
' FFT non normalizzata), FFTFREQ/FFTSHIFT, interpolazione 1-D, trapezoid/
' cumtrapezoid su dati, quadratura G7-K15, Simpson, derivata centrale, ODE.
' I callback sono funzioni BASIC passate all'FFI (closure):
'   INTEGRATE/SIMPSON/DIFFERENTIATE: FUNCTION(x AS DOUBLE) AS DOUBLE
'   SOLVEODE:                        FUNCTION(t AS DOUBLE, y AS DOUBLE) AS DOUBLE
'   SOLVEIVP:                        FUNCTION(t AS DOUBLE, y() AS DOUBLE) AS ARRAY
NAMESPACE NUMERICAL

' Spettro FFT di un segnale reale: re/im hanno n valori (n = lunghezza data).
DECLARE FUNCTION FFT LIB "gmbmath" ALIAS "ofx_num_fft" (data() AS DOUBLE, re() AS DOUBLE, im() AS DOUBLE) AS LONG
' Antitrasformata di un segnale complesso (re/im di n valori).
DECLARE FUNCTION IFFT LIB "gmbmath" ALIAS "ofx_num_ifft" (re() AS DOUBLE, im() AS DOUBLE, out_re() AS DOUBLE, out_im() AS DOUBLE) AS LONG
' FFT di un segnale complesso (re + i·im).
DECLARE FUNCTION FFTCOMPLEX LIB "gmbmath" ALIAS "ofx_num_fftcomplex" (re() AS DOUBLE, im() AS DOUBLE, out_re() AS DOUBLE, out_im() AS DOUBLE) AS LONG
DECLARE FUNCTION IFFTCOMPLEX LIB "gmbmath" ALIAS "ofx_num_ifftcomplex" (re() AS DOUBLE, im() AS DOUBLE, out_re() AS DOUBLE, out_im() AS DOUBLE) AS LONG
' Frequenze dei bin (come scipy.fft.fftfreq): out ha n valori.
DECLARE FUNCTION FFTFREQ LIB "gmbmath" ALIAS "ofx_num_fftfreq" (n AS LONG, d AS DOUBLE, out_() AS DOUBLE) AS LONG
' Shift circolare (scipy.fft.fftshift/ifftshift).
DECLARE FUNCTION FFTSHIFT LIB "gmbmath" ALIAS "ofx_num_fftshift" (data() AS DOUBLE, out_() AS DOUBLE) AS LONG
DECLARE FUNCTION IFFTSHIFT LIB "gmbmath" ALIAS "ofx_num_ifftshift" (data() AS DOUBLE, out_() AS DOUBLE) AS LONG

' Interpolazione 1-D: (x(i), y(i)) -> y(x_new). Linear/spline/polynomial/pchip/step
' estrapolano ai bordi come MathNet; CLAMP limita a [x0, xn] e usa la spline cubica.
DECLARE FUNCTION INTERPOLATELINEAR LIB "gmbmath" ALIAS "ofx_num_interp_linear" (x() AS DOUBLE, y() AS DOUBLE, x_new AS DOUBLE) AS DOUBLE
DECLARE FUNCTION INTERPOLATESPLINE LIB "gmbmath" ALIAS "ofx_num_interp_spline" (x() AS DOUBLE, y() AS DOUBLE, x_new AS DOUBLE) AS DOUBLE
DECLARE FUNCTION INTERPOLATEPOLYNOMIAL LIB "gmbmath" ALIAS "ofx_num_interp_polynomial" (x() AS DOUBLE, y() AS DOUBLE, x_new AS DOUBLE) AS DOUBLE
DECLARE FUNCTION INTERPOLATEPCHIP LIB "gmbmath" ALIAS "ofx_num_interp_pchip" (x() AS DOUBLE, y() AS DOUBLE, x_new AS DOUBLE) AS DOUBLE
DECLARE FUNCTION INTERPOLATESTEP LIB "gmbmath" ALIAS "ofx_num_interp_step" (x() AS DOUBLE, y() AS DOUBLE, x_new AS DOUBLE) AS DOUBLE
DECLARE FUNCTION INTERPOLATECLAMP LIB "gmbmath" ALIAS "ofx_num_interp_clamp" (x() AS DOUBLE, y() AS DOUBLE, x_new AS DOUBLE) AS DOUBLE
DECLARE FUNCTION CUBICSPLINE LIB "gmbmath" ALIAS "ofx_num_cubicspline" (x() AS DOUBLE, y() AS DOUBLE, x_new AS DOUBLE) AS DOUBLE
' Metodo per nome: "linear"/"spline"/"polynomial"/"poly"/"pchip"/"step".
DECLARE FUNCTION INTERPOLATEGENERIC LIB "gmbmath" ALIAS "ofx_num_interp_generic" (method AS STRING, x() AS DOUBLE, y() AS DOUBLE, x_new AS DOUBLE) AS DOUBLE

' Integrazione su dati: y(x) campionato. TRAPEZOID rende il valore; CUMTRAPEZOID
' scrive n-1 valori cumulati in out_ e rende 0/-1.
DECLARE FUNCTION TRAPEZOID LIB "gmbmath" ALIAS "ofx_num_trapezoid" (y() AS DOUBLE, x() AS DOUBLE) AS DOUBLE
DECLARE FUNCTION CUMTRAPEZOID LIB "gmbmath" ALIAS "ofx_num_cumtrapezoid" (y() AS DOUBLE, x() AS DOUBLE, out_() AS DOUBLE) AS LONG

' Quadratura adattiva G7-K15 e Simpson (n pari, arrotondato) su un callback.
DECLARE FUNCTION INTEGRATE LIB "gmbmath" ALIAS "ofx_num_integrate" (cb AS FUNCTION(x AS DOUBLE) AS DOUBLE, a AS DOUBLE, b AS DOUBLE) AS DOUBLE
DECLARE FUNCTION SIMPSON LIB "gmbmath" ALIAS "ofx_num_simpson" (cb AS FUNCTION(x AS DOUBLE) AS DOUBLE, a AS DOUBLE, b AS DOUBLE, n AS LONG) AS DOUBLE
' Derivata centrale (h=1e-6, come il builtin storico).
DECLARE FUNCTION DIFFERENTIATE LIB "gmbmath" ALIAS "ofx_num_differentiate" (cb AS FUNCTION(x AS DOUBLE) AS DOUBLE, x AS DOUBLE) AS DOUBLE

' ODE y' = f(t,y), RK4 a passi fissi: out ha steps+1 valori.
DECLARE FUNCTION SOLVEODE LIB "gmbmath" ALIAS "ofx_num_solveode" (cb AS FUNCTION(t AS DOUBLE, y AS DOUBLE) AS DOUBLE, y0 AS DOUBLE, t0 AS DOUBLE, t1 AS DOUBLE, steps AS LONG, out_() AS DOUBLE) AS LONG
' ODE y' = f(t,y[]) adattiva RK45: out riceve la matrice piatta rows×(n+1)
' (riga = [t, y0..y(n-1)]); meta(0)=rows, meta(1)=n+1. Dimensionare out_
' almeno (n+1)*righe attese (es. 512*(n+1)).
DECLARE FUNCTION SOLVEIVP LIB "gmbmath" ALIAS "ofx_num_solveivp" (cb AS FUNCTION(y() AS DOUBLE, t AS DOUBLE) AS ARRAY, y0() AS DOUBLE, t0 AS DOUBLE, t1 AS DOUBLE, out_() AS DOUBLE, meta() AS LONG) AS LONG
