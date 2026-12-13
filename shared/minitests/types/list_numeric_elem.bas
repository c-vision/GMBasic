' MiniTest TYPES — liste tipate con ELEMENTO numerico non-STRING (SHORT, ULONG,
' UINTEGER, CURRENCY, BIT): FOR EACH deve emettere il ramo numerico, non quello BOXED.
' Difetto corretto (parser C, gm_parser_prim_len): BIT/CURRENCY/SHORT/UINTEGER/ULONG… non
' erano classificati come PRIMITIVI, quindi `DIM l AS LIST OF <tipo>` diventava
' dim_elem_class=<tipo> (trattato come CLASSE UDT): il C99Native emetteva per FOR EACH il
' ramo boxed `gmb_val_t` e `PRINT v` produceva `gmb_print_double(gmb_val_t)` → C NON
' compilabile. Ora questi tipi sono primitivi (elemento double) → FOR EACH numerico.
' EXPECT: short= 12|short=-3|ulong= 4000000000|ulong= 7|uint= 42|uint= 1|cur= 12.3456|bittn=BIT
SUB Main()
  DIM ls AS LIST OF SHORT
  ls.Add(12) : ls.Add(-3)
  FOR EACH v IN ls
    PRINT "short="; v
  NEXT

  DIM lq AS LIST OF ULONG
  lq.Add(4000000000) : lq.Add(7)
  FOR EACH v IN lq
    PRINT "ulong="; v
  NEXT

  DIM lu AS LIST OF UINTEGER
  lu.Add(42) : lu.Add(1)
  FOR EACH v IN lu
    PRINT "uint="; v
  NEXT

  DIM lcur AS LIST OF CURRENCY
  lcur.Add(12.3456)
  FOR EACH v IN lcur
    PRINT "cur="; v
  NEXT

  ' TYPENAME dell'elemento: BIT su tutte e 4 le gambe (il VALORE -1/0 su IL diverge:
  ' List<bool> CLR rende 1/0 — divergenza IL documentata, non asserita qui).
  DIM lb AS LIST OF BIT
  lb.Add(TRUE)
  FOR EACH v IN lb
    PRINT "bittn="; TYPENAME(v)
  NEXT
END SUB
