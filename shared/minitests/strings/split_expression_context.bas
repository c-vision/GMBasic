' EXPECT: bare=[a, b, c]|idx=a|idx2=c|q=[a, b, c]|qi=b|mid=b|s=b|n= 2|a0=a|a2=c
' SPLIT(testo, sep) in CONTESTO-ESPRESSIONE (non solo assegnato a DIM x() AS STRING).
'
' Su C99Native la call in espressione cadeva su tre difetti, tutti corretti qui:
'  1) la tabella di dispatch composita non aveva GMB_TOK_Split → "simbolo non trovato:
'     'SPLIT' e' una funzione di libreria (namespace STRINGS)";
'  2) sx_split emetteva `gmb_split(<un argomento>)` — simbolo inesistente nel runtime e
'     con il separatore PERSO; ora produce una lista (gmb_val_t) di stringhe;
'  3) `NS.FUNC(args)(idx)` qualificato dava parse error (mancava il loop di indicizzazione
'     dopo la call qualificata) e l'elemento indicizzato era tipato TY_NUM invece che
'     dinamico (TY_VAL) → assegnazione a STRING con gmb_double_to_string(gmb_val_t).
'
' Forme coperte: bare, indicizzata, qualificata, catena MID(SPLIT(...)(i)), assegnazione
' a STRING e a DIM x() AS STRING (forma storica).
SUB Main()
  PRINT "bare="; SPLIT("a,b,c", ",")
  PRINT "idx="; SPLIT("a,b,c", ",")(0)
  PRINT "idx2="; SPLIT("a,b,c", ",")(2)
  PRINT "q="; STRINGS.SPLIT("a,b,c", ",")
  PRINT "qi="; STRINGS.SPLIT("a,b,c", ",")(1)
  PRINT "mid="; MID(SPLIT("a,b,c", ",")(1), 1, 1)
  DIM s AS STRING
  s = SPLIT("a,b,c", ",")(1)
  PRINT "s="; s
  DIM a AS ARRAY OF STRING
  a = SPLIT("a,b,c", ",")
  PRINT "n="; UBOUND(a)
  PRINT "a0="; a(0)
  PRINT "a2="; a(2)
END SUB
