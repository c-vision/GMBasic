' MiniTest conversion: assegnazione di un REALE (variabile DOUBLE) a una variabile
' INTERA — arrotondamento half-to-even, canone dell'emitter C99 (`gmb_round_bankers`:
' 2.5→2, 3.5→4) e di `Convert.To*` allo store. Prima IL troncava verso zero sulle
' VARIABILI (3.5→3) mentre i letterali passano dal CINT implicito del Linker (→4),
' quindi IL divergeva dalle altre 3 gambe. I tipi BYTE/SBYTE e SHORT sono esclusi:
' hanno un canone di assegnazione ancora divergente sulle gambe (vedi nota vault).
' EXPECT: i=2,4,-2,-4|l=2,4|u=2,4|done
SUB Main()
  DIM k1 AS DOUBLE = 2.5
  DIM k2 AS DOUBLE = 3.5
  DIM k3 AS DOUBLE = -2.5
  DIM k4 AS DOUBLE = -3.5
  DIM i1 AS INTEGER
  DIM i2 AS INTEGER
  DIM i3 AS INTEGER
  DIM i4 AS INTEGER
  i1 = k1 : i2 = k2 : i3 = k3 : i4 = k4
  PRINT "i=" + LTRIM(STR(i1)) + "," + LTRIM(STR(i2)) + "," + LTRIM(STR(i3)) + "," + LTRIM(STR(i4))
  DIM l1 AS LONG
  DIM l2 AS LONG
  l1 = k1 : l2 = k2
  PRINT "l=" + LTRIM(STR(l1)) + "," + LTRIM(STR(l2))
  DIM u1 AS UINTEGER
  DIM u2 AS UINTEGER
  u1 = k1 : u2 = k2
  PRINT "u=" + LTRIM(STR(u1)) + "," + LTRIM(STR(u2))
  PRINT "done"
END SUB