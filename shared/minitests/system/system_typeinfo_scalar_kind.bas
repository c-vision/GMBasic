' MiniTest — SYSTEM.TYPEINFO di uno SCALARE = nome del KIND con cui il valore VIVE a
' runtime (canone 2026-12-16), non il tipo dichiarato né il box CLR:
'   - ogni NUMERICO (INTEGER/LONG/BYTE/SBYTE/SINGLE/CURRENCY/QUAD/UQUAD, elemento di array
'     tipizzato, ritorno di FUNCTION AS CURRENCY) → "DOUBLE";
'   - DATA/DATETIME/TIME (dichiarata, elemento di array, NOW/TODAY/… ) → "DATETIME";
'   - valore LOGICO (confronto, `IS <tipo>`, variabile BIT, elemento di array BIT) → "BIT";
'   - variabile VARIANTE/ANY → nome del VALORE (un confronto boxato resta BIT);
'   - campo DBF NUDO late-binding: Y → "CURRENCY", N/F → "DOUBLE", L → "BIT".
' Prima divergevano: IL boxava i tipi stretti (BYTE/SBYTE/CURRENCY), PCode conservava il
' decimal del CURRENCY, VM-C/C99 (dove ogni numerico è un double) dicevano DOUBLE anche per
' date e BIT. Riferimenti: system_typeinfo.bas (collezioni/UDT/NIL), typename_declared_numeric.bas.
' EXPECT: int=DOUBLE|long=DOUBLE|byte=DOUBLE|sbyte=DOUBLE|single=DOUBLE|cur=DOUBLE|bit=BIT|date=DATETIME|ebit=BIT|edate=DATETIME|fn=DOUBLE|cmp=BIT|anybit=BIT|anynum=DOUBLE|barecur=CURRENCY|bareqty=DOUBLE|bareflag=BIT
IMPORT DBF

TYPE Sale
    Code   AS STRING * 10
    Amount AS CURRENCY
    Qty    AS INTEGER
    Flag   AS BIT
END TYPE

FUNCTION CurFn() AS CURRENCY
    CurFn = 1.25
END FUNCTION

SUB Main()
    DIM i AS INTEGER
    i = 5
    DIM l AS LONG
    l = 5
    DIM b AS BYTE
    b = 5
    DIM s AS SBYTE
    s = -3
    DIM sg AS SINGLE
    sg = 1.5
    DIM c AS CURRENCY
    c = 1.5
    DIM bo AS BIT
    bo = TRUE
    DIM d AS DATE
    d = DATEVALUE("2020-01-02")
    PRINT "int="; SYSTEM.TYPEINFO(i)
    PRINT "long="; SYSTEM.TYPEINFO(l)
    PRINT "byte="; SYSTEM.TYPEINFO(b)
    PRINT "sbyte="; SYSTEM.TYPEINFO(s)
    PRINT "single="; SYSTEM.TYPEINFO(sg)
    PRINT "cur="; SYSTEM.TYPEINFO(c)
    PRINT "bit="; SYSTEM.TYPEINFO(bo)
    PRINT "date="; SYSTEM.TYPEINFO(d)
    ' Elementi di array tipizzato (in C sono double: il tipo statico viene dall'array)
    DIM ab(2) AS BIT
    ab(0) = TRUE
    DIM ad(2) AS DATE
    ad(0) = DATEVALUE("2020-01-02")
    PRINT "ebit="; SYSTEM.TYPEINFO(ab(0))
    PRINT "edate="; SYSTEM.TYPEINFO(ad(0))
    PRINT "fn="; SYSTEM.TYPEINFO(CurFn())
    ' Confronto diretto e variabile VARIANTE (ANY): il nome è quello del VALORE
    PRINT "cmp="; SYSTEM.TYPEINFO(3 > 2)
    DIM a AS ANY
    a = (3 > 2)
    PRINT "anybit="; SYSTEM.TYPEINFO(a)
    a = 42
    PRINT "anynum="; SYSTEM.TYPEINFO(a)
    ' Campo DBF nudo late-binding: KIND del campo, non del record
    DBF CREATE "/tmp/gmb_mt_typeinfo.dbf" FROM TYPE Sale
    DBF USE "/tmp/gmb_mt_typeinfo.dbf" ALIAS T EXCLUSIVE NEW
    DBF APPEND BLANK
    DBF REPLACE Code WITH "A", Amount WITH 100.00, Qty WITH 7, Flag WITH .T.
    DBF GO TOP
    PRINT "barecur="; SYSTEM.TYPEINFO(Amount)
    PRINT "bareqty="; SYSTEM.TYPEINFO(Qty)
    PRINT "bareflag="; SYSTEM.TYPEINFO(Flag)
    DBF CLOSE DATABASES
END SUB
