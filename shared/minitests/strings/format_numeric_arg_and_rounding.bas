' EXPECT: s=x=%d|r1=7.3|r2=2.3|r3=1,234.55|neg=-7.3|n=3.14
' FORMAT(value, format). Due difetti su IL/PCode, entrambi corretti qui:
'
' 1) Il secondo argomento (la maschera) e' un parametro `string` della runtime ma in
'    BASIC puo' arrivare NUMERICO (es. `FORMAT("x=%d", 5)`): l'emitter IL lo emetteva
'    crudo (un double sullo stack dove serve una stringa) →
'    `InvalidProgramException: Common Language Runtime detected an invalid program.`
'    Fix: conversione canonica valore→stringa (EmitConvertToString) come le altre gambe.
'
' 2) La maschera custom numerica arrotondava half-to-EVEN (`Math.Round`): su IL/PCode
'    `FORMAT(7.25,"0.0")` dava 7.2. Il canone e' half-AWAY-from-zero: .NET
'    `(7.25).ToString("0.0")` → "7.3" e gmb_format.c (`gmb_fmt_round` = floor(v*p+0.5)/p)
'    → 7.3. Fix: MidpointRounding.AwayFromZero.
SUB Main()
  PRINT "s="; FORMAT("x=%d", 5)
  DIM a AS DOUBLE
  a = 7.25 : PRINT "r1="; FORMAT(a, "0.0")
  a = 2.25 : PRINT "r2="; FORMAT(a, "0.0")
  a = 1234.545 : PRINT "r3="; FORMAT(a, "#,##0.00")
  a = -7.25 : PRINT "neg="; FORMAT(a, "0.0")
  PRINT "n="; FORMAT(3.14159, "0.00")
END SUB
