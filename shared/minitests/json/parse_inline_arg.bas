' EXPECT: ex= 42|keys=["a","b"]|obj={"k":1}|arr=["x"]|deep= 7|fnobj={"k":1}|fnex= 5
' JSON.PARSE come ARGOMENTO ANNIDATO di un'altra funzione JSON (EXTRACT/KEYS/STRINGIFY) e
' ritorno di una FUNCTION dichiarata AS JSON.
' Prima sulla gamba C99Native il val boxed finiva in `(<val>).data` / `(gmb_double_t)(...)`
' = C invalido (il programma NON compilava); JSON.KEYS ripiegava su null.
IMPORT JSON

FUNCTION mkjson(s AS STRING) AS JSON
  DIM t AS JSON
  t = JSON.PARSE(s)
  mkjson = t
END FUNCTION

SUB Main()
  DIM q AS STRING
  q = CHR(34)
  PRINT "ex="; JSON.EXTRACT(JSON.PARSE("{" + q + "a" + q + ":42}"), "a")
  PRINT "keys="; JSON.STRINGIFY(JSON.KEYS(JSON.PARSE("{" + q + "a" + q + ":1," + q + "b" + q + ":2}")))
  PRINT "obj="; JSON.STRINGIFY(JSON.PARSE("{" + q + "k" + q + ":1}"))
  PRINT "arr="; JSON.STRINGIFY(JSON.PARSE("[" + q + "x" + q + "]"))
  PRINT "deep="; JSON.EXTRACT(JSON.PARSE("{" + q + "o" + q + ":{" + q + "p" + q + ":7}}"), "o.p")
  PRINT "fnobj="; JSON.STRINGIFY(mkjson("{" + q + "k" + q + ":1}"))
  PRINT "fnex="; JSON.EXTRACT(mkjson("{" + q + "n" + q + ":5}"), "n")
END SUB
