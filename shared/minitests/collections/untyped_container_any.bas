' Contenitori GENERICI senza type-arg (`DIM d AS DICT`, `DIM l AS LIST`, `DIM t AS TREE`,
' `DIM q AS QUEUE`, `DIM s AS STACK`, `DIM h AS HASHSET`): il canon C# li rende `<ANY>` /
' `<ANY, ANY>` (Parser.Expressions.Literals ParseSingleTypeCollection/ParseKeyValueCollection).
' Quindi accettano qualunque tipo di valore (stringa, numero, booleano) e TYPENAME segue il
' TIPO del valore boxato. Prima C99Native li tipizzava NUMERICI e `d("k") = "s"` / `l.Add("s")`
' fallivano con "type mismatch (numero atteso)" mentre IL/PCode/VM-C accettavano tutto.
' EXPECT: l.s=hi:STRING|l.n= 3 :DOUBLE|d.s=hi:STRING|d.n= 4 :DOUBLE|t.s=hi:STRING|q=hi:STRING|st= 7 :DOUBLE|set.n= 2|done
SUB Main()
  DIM l AS LIST
  l.Add("hi")
  l.Add(3)
  PRINT "l.s="; l(0); ":"; TYPENAME(l(0))
  PRINT "l.n="; l(1); ":"; TYPENAME(l(1))

  DIM d AS DICT
  d("s") = "hi"
  d("n") = 4
  PRINT "d.s="; d("s"); ":"; TYPENAME(d("s"))
  PRINT "d.n="; d("n"); ":"; TYPENAME(d("n"))

  DIM t AS TREE
  t("s") = "hi"
  PRINT "t.s="; t("s"); ":"; TYPENAME(t("s"))

  DIM q AS QUEUE
  q.Enqueue("hi")
  PRINT "q="; q.Peek(); ":"; TYPENAME(q.Peek())

  DIM s AS STACK
  s.Push(7)
  PRINT "st="; s.Peek(); ":"; TYPENAME(s.Peek())

  DIM h AS HASHSET
  h.Add("a")
  h.Add("b")
  PRINT "set.n="; h.Count()

  PRINT "done"
END SUB
