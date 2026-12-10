' UDT con campo STRING (char*) + campo ARRAY: parametro e ritorno (S1 + S3b).
' `sz` NON si confronta col numero grezzo: la struct contiene un PUNTATORE e la sua
' dimensione dipende dalla larghezza dei puntatori del target (8 byte su LP64 = 24,
' 4 byte su ILP32/wasm32 = 16). È un fatto della piattaforma, non del layout GMBASIC:
' il test verifica che sia UNA delle due forme legali, così vale su tutte le gambe.
' EXPECT: sz: ok|s= 106|rn=xyz|rv= 3
TYPE NamedVec
    NAME AS STRING
    V(2) AS LONG
END TYPE

DECLARE FUNCTION NvSize LIB "liblayout_ext" ALIAS "nv_size" () AS LONG
DECLARE FUNCTION NvSum  LIB "liblayout_ext" ALIAS "nv_sum" (n AS NamedVec) AS DOUBLE
DECLARE FUNCTION NvMake LIB "liblayout_ext" ALIAS "nv_make" () AS NamedVec

SUB Main()
    sz = NvSize()
    IF sz = 24 OR sz = 16 THEN PRINT "sz: ok" ELSE PRINT "sz: bad ("; sz; ")"
    DIM n AS NamedVec
    n.NAME = "xyz" : n.V(0) = 1 : n.V(1) = 2 : n.V(2) = 3
    PRINT "s="; NvSum(n)

    DIM r AS NamedVec
    r = NvMake()
    PRINT "rn="; r.NAME
    PRINT "rv="; r.V(2)
END SUB
