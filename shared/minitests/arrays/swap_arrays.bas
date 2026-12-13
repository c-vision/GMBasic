' MiniTest ARRAYS — SWAP di due ARRAY: scambio del RIFERIMENTO (dati + forma).
' EXPECT: dyn len= 3  e= 1 , 2 , 3  | a len= 0|fix len= 4  e= 99 , 0 , 0  | d len= 2  e= 11 , 22|str len= 4  e=y | t len= 2  e=x
'
' Difetto corretto (C99Native, gmb_c99_emit.c st_swap_arrays):
'   - SWAP di due array FISSI di taglie diverse scambiava puntatore e bound ma NON il
'     contatore `<nome>_count` letto da LEN (restavano le lunghezze vecchie);
'   - SWAP di un array FISSO con uno DINAMICO veniva RIFIUTATO con
'     "array di forma diversa", mentre IL/PCode/VM-C scambiano il riferimento.
'   Ora: puntatore + metadati di forma (lunghezza, upper bound, lower bound) rimappati
'   sulla rappresentazione di CIASCUNA variabile (fissa: _count/__b0/__blo;
'   dinamica: _len/__b0).
SUB Main()
  ' fisso <-> dinamico
  DIM a(2) AS INTEGER
  a(0)=1 : a(1)=2 : a(2)=3
  DIM b() AS INTEGER
  SWAP a, b
  PRINT "dyn len="; LEN(b); " e="; b(0); ","; b(1); ","; b(2); " | a len="; LEN(a)

  ' fisso <-> fisso, taglie diverse
  DIM c(1) AS INTEGER
  DIM d(3) AS INTEGER
  c(0)=11 : c(1)=22
  d(0)=99
  SWAP c, d
  PRINT "fix len="; LEN(c); " e="; c(0); ","; c(1); ","; c(2); " | d len="; LEN(d); " e="; d(0); ","; d(1)

  ' stringhe fisso <-> fisso
  DIM s(1) AS STRING
  DIM t(3) AS STRING
  s(0)="x" : t(0)="y"
  SWAP s, t
  PRINT "str len="; LEN(s); " e="; s(0); " | t len="; LEN(t); " e="; t(0)
END SUB
