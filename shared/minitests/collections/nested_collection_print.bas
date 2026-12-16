' MiniTest: stampa di contenitori ANNIDATI (valore di un dict/lista che è a sua volta
' lista/dict) e box di un contenitore dentro un contenitore ANY.
' Canone (4/4): dict → [[k, v], ...]; lista → [e1, e2, ...]; gli elementi annidati
' ricorrono con lo stesso formato; gli scalari seguono il formato compatto (G15, bool -1/0).
' Prima: IL esponeva il nome del tipo .NET ("System.Collections.Generic.List`1[System.Object]"),
' VM/C perdeva il valore nel dict (""), PCode perdeva il dict-in-dict, C99Native stampava "0"
' per i dict dentro una lista e non compilava il box di una LISTA in un DICT/LIST ANY.
' EXPECT: a=[x, 1, 2.5, -1, y]|nest=[[k, [[m, [10, 20]]]]]|objs=[[[n, 1]], [[n, 2]]]|d=[[inner, [1, z]], [plain, p]]|l2=[[1, z], tail]|done
IMPORT JSON
SUB Main()
  DIM q AS STRING
  q = CHR(34)
  DIM src AS STRING
  src = "{" + q + "a" + q + ":[" + q + "x" + q + ", 1, 2.5, true, " + q + "y" + q + "],"
  src = src + q + "nest" + q + ":{" + q + "k" + q + ":{" + q + "m" + q + ":[10, 20]}},"
  src = src + q + "objs" + q + ":[{" + q + "n" + q + ":1},{" + q + "n" + q + ":2}]}"
  DIM o = JSON.PARSE(src)
  PRINT "a="; JSON.EXTRACT(o, "a")
  PRINT "nest="; JSON.EXTRACT(o, "nest")
  PRINT "objs="; JSON.EXTRACT(o, "objs")

  DIM d AS DICT
  DIM l AS LIST
  l.Add(1)
  l.Add("z")
  d("inner") = l
  d("plain") = "p"
  PRINT "d="; d

  DIM l2 AS LIST
  l2.Add(l)
  l2.Add("tail")
  PRINT "l2="; l2

  PRINT "done"
END SUB
