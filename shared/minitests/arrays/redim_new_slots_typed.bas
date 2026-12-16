' MiniTest: REDIM e' TIPIZZATO sull'elemento (2026-12-16).
' I nuovi slot creati da REDIM (o da REDIM PRESERVE dopo la copia) valgono il DEFAULT
' dell'elemento dichiarato al DIM: "" per un array STRINGA, 0 per uno NUMERICO, istanza
' di default per un UDT. Il tipo si fissa al DIM: il REDIM non lo ridefinisce (vedi
' parser/redim_as_type_rejected.bas). Prima le gambe divergevano:
'   - PCode/VM-C riempivano di 0.0 anche gli array di stringhe (stampa " 0 " invece di "");
'   - VM-C indovinava il tipo dal primo valore NON-NIL, quindi un `DIM a() AS INTEGER`
'     dinamico (tutti NIL) restava "" e un `DIM d() AS STRING` (tutti NIL) pure: il
'     value-scan non distingue i due casi. Ora il tipo viaggia nell'operando udtDescIdx
'     di OP_REDIM (65534 = STRINGA, 65535 = numerico/ignoto, <65535 = UDT).
' EXPECT: dyn_num u= 3  a0=[ 0 ]|dyn_str u= 3  d0=[]|str_allempty u= 6  e0=[]|num_set u= 6  m0= 0  m5= 0|pr u= 4  s0=[a] s1=[b] s3=[]|udt u= 3  p0= 0  p2= 0|suf u= 4  q0=[] q3=[]
TYPE Pt
  x AS INTEGER
  y AS INTEGER
END TYPE
SUB Main()
  DIM a() AS INTEGER
  REDIM a(3)
  PRINT "dyn_num u="; UBOUND(a); " a0=["; a(0); "]"
  DIM d() AS STRING
  REDIM d(3)
  PRINT "dyn_str u="; UBOUND(d); " d0=["; d(0); "]"
  DIM e(4) AS STRING
  REDIM e(6)
  PRINT "str_allempty u="; UBOUND(e); " e0=["; e(0); "]"
  DIM m(4) AS INTEGER
  m(0) = 7
  REDIM m(6)
  PRINT "num_set u="; UBOUND(m); " m0="; m(0); " m5="; m(5)
  DIM s(2) AS STRING
  s(0) = "a"
  s(1) = "b"
  REDIM PRESERVE s(4)
  PRINT "pr u="; UBOUND(s); " s0=["; s(0); "] s1=["; s(1); "] s3=["; s(3); "]"
  DIM p(2) AS Pt
  p(0).x = 5
  REDIM p(3)
  PRINT "udt u="; UBOUND(p); " p0="; p(0).x; " p2="; p(2).x
  ' Nome con suffisso `$`: il contatore C va sanificato ('q$' -> 'q') sia nella
  ' dichiarazione sia nel REDIM, altrimenti C99 emette "q$_count" (C invalido).
  DIM q$(2)
  q$(0) = "z"
  REDIM q$(4)
  PRINT "suf u="; UBOUND(q$); " q0=["; q$(0); "] q3=["; q$(3); "]"
END SUB
