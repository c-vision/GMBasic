' EXPECT: n0=1,235|n1=1,234.5|n2=1,234.50|n3=1,234.500|c0=$1234|c2=$1234.50|e2=1.23E+03|g4=1234|g=1234.5|p0=75%|p2=75.00%|f0=1234|f3=1.500|d6=000255|x4=00FF|neg_n=-1,234.50|neg_c=$-1234.50|zero_n=0.00|half=4|sci=1.00E-05|done
'
' FORMAT con SPECIFICATORI STANDARD (N/C/E/G/P/F/D/X) — canone unico = runtime C
' (gmb_fmt_standard): arrotondamento half-away per N, "$" senza raggruppamento per C,
' esponente a 2 cifre, "%" senza spazio. Vedi Bugs/(open) - FORMAT-Specificatori-Standard.
' Prima: IL/PCode stampavano il formato LETTERALE ("N1235"), VM-C/C99 con precisione 0
' cadevano nel ramo custom ("N1235") e P stampava "75" (senza '%').
SUB Main()
  PRINT "n0="; FORMAT(1234.5, "N0")
  PRINT "n1="; FORMAT(1234.5, "N1")
  PRINT "n2="; FORMAT(1234.5, "N2")
  PRINT "n3="; FORMAT(1234.5, "N3")
  PRINT "c0="; FORMAT(1234.5, "C0")
  PRINT "c2="; FORMAT(1234.5, "C2")
  PRINT "e2="; FORMAT(1234.5, "E2")
  PRINT "g4="; FORMAT(1234.5, "G4")
  PRINT "g=";  FORMAT(1234.5, "G")
  PRINT "p0="; FORMAT(0.75, "P0")
  PRINT "p2="; FORMAT(0.75, "P2")
  PRINT "f0="; FORMAT(1234.5, "F0")
  PRINT "f3="; FORMAT(1.5, "F3")
  PRINT "d6="; FORMAT(255, "D6")
  PRINT "x4="; FORMAT(255, "X4")
  PRINT "neg_n="; FORMAT(-1234.5, "N2")
  PRINT "neg_c="; FORMAT(-1234.5, "C2")
  PRINT "zero_n="; FORMAT(0, "N2")
  PRINT "half="; FORMAT(3.5, "N0")
  PRINT "sci="; FORMAT(0.00001, "E2")
  PRINT "done"
END SUB
