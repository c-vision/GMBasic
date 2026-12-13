' EXPECT: n= 3|x= 2|x0=x|ub= 1|m= 3|m2=r|k= 2
' SPLIT in contesto-espressione + target NON-ARRAY-SU-STRING (C99Native).
'
' Difetti corretti (tutti con IL/PCode/VM-C come riferimento):
'  1) `LEN(SPLIT(s, sep))` finiva sul ramo STRINGA (la tabella del registro classifica
'     SPLIT is_str=1): `gmb_str_t_len(gmb_val_t)` → C non compilabile (IL/PCode: 3);
'  2) `DIM a AS ARRAY : a = SPLIT(...)` dava "assigning to 'gmb_double_t' from 'gmb_list_t'"
'     (ARRAY nudo trattato scalare); ora è una LISTA di stringhe (LEN=2, a(0)="x");
'  3) `DIM b = SPLIT(...)` emetteva `b = <gmb_val_t>` su un gmb_list_t (C non compilabile)
'     e la variabile restava double (LEN 0); ora LISTA (LEN=3, b(2)="r");
'  4) `DIM k AS LIST OF STRING : k = SPLIT(...)` produceva un errore di emissione
'     ("SPLIT richiede un target DIM ...() AS STRING") invece della lista (LEN=2).
SUB Main()
  PRINT "n="; LEN(SPLIT("a,b,c", ","))
  DIM a AS ARRAY
  a = SPLIT("x,y", ",")
  PRINT "x="; LEN(a)
  PRINT "x0="; a(0)
  PRINT "ub="; UBOUND(a)
  DIM b = SPLIT("p,q,r", ",")
  PRINT "m="; LEN(b)
  PRINT "m2="; b(2)
  DIM k AS LIST OF STRING
  k = SPLIT("u,v", ",")
  PRINT "k="; LEN(k)
END SUB
