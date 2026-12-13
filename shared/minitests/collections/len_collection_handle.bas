' MiniTest COLLECTIONS — LEN() su collezioni a handle (HASHSET/QUEUE/STACK/LIST).
' EXPECT: hs= 2|q= 2|st= 3|l= 2
'
' Difetti corretti:
'  - IL/PCode: LEN(HASHSET) ritornava la lunghezza del ToString() del tipo (50/51 =
'    "System.Collections.Generic.HashSet`1[...]") perche' HashSet<T> implementa
'    ICollection<T>/IReadOnlyCollection<T> ma NON il non-generico System.Collections.ICollection
'    (IlRuntime.Len cadeva sul fallback ToString). Ora conta gli elementi.
'  - VM/C: LEN(QUEUE/STACK/HASHSET) ritornava 0 perche' OP_NEW crea un gmb_obj_collection_t
'    (GMB_OBJ_COLLECTION), non gestito dal ramo LEN (solo LIST/DICT) — Peek/Count funzionavano.
SUB Main()
  DIM h AS HASHSET OF INTEGER
  h.Add(5) : h.Add(5) : h.Add(6)
  PRINT "hs="; LEN(h)
  DIM q AS QUEUE OF INTEGER
  q.Enqueue(10)
  q.Enqueue(20)
  PRINT "q="; LEN(q)
  DIM st AS STACK OF INTEGER
  st.Push(1)
  st.Push(2)
  st.Push(3)
  PRINT "st="; LEN(st)
  DIM l AS LIST OF INTEGER
  l.Add(7)
  l.Add(8)
  PRINT "l="; LEN(l)
END SUB
