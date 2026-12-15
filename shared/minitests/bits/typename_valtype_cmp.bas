' EXPECT: cmp=BIT:L|eq=BIT:L|ne=BIT:L|str=BIT:L|is=BIT:L|bit=BIT:L|lit=BIT:L|not=DOUBLE:N|neg=DOUBLE:N|any=BIT:L|done
'
' TYPENAME/VALTYPE di un valore LOGICO (BIT): canone condiviso "BIT"/"L".
' Copre:
'  - un confronto diretto (`>`,`=`,`<>`,`<`) e `IS <tipo>` → BIT/L (il tipo è statico;
'    PCode e C99Native perdevano il tipo e rispondevano DOUBLE/N);
'  - una variabile `AS BIT` assegnata da un confronto → BIT/L;
'  - i letterali TRUE/FALSE → BIT/L (già canon);
'  - un `DIM x AS ANY` che riceve un confronto → BIT/L (ANY boxa secondo il TIPO
'    dell'argomento: un confronto è BIT, non un double);
'  - le forme che restano DOUBLE/N: `NOT 0` e `-TRUE` (negazione/segno → numerico).
SUB Main()
  PRINT "cmp="; TYPENAME(3 > 2); ":"; VALTYPE(3 > 2)
  PRINT "eq="; TYPENAME(1 = 1); ":"; VALTYPE(1 = 1)
  PRINT "ne="; TYPENAME(1 <> 2); ":"; VALTYPE(1 <> 2)
  PRINT "str="; TYPENAME("a" < "b"); ":"; VALTYPE("a" < "b")
  PRINT "is="; TYPENAME(3 IS DOUBLE); ":"; VALTYPE(3 IS DOUBLE)
  DIM b AS BIT
  b = (3 > 2)
  PRINT "bit="; TYPENAME(b); ":"; VALTYPE(b)
  PRINT "lit="; TYPENAME(TRUE); ":"; VALTYPE(TRUE)
  PRINT "not="; TYPENAME(NOT 0); ":"; VALTYPE(NOT 0)
  PRINT "neg="; TYPENAME(-TRUE); ":"; VALTYPE(-TRUE)
  DIM x AS ANY
  x = (3 > 2)
  PRINT "any="; TYPENAME(x); ":"; VALTYPE(x)
  PRINT "done"
END SUB
