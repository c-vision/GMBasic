' MiniTest STRINGS — REGEX: Match object in una variabile PRE-DICHIARATA `AS REGEXMATCH`
' e `.Count` di un ARRAY dinamico (r.Split → array di stringhe).
' Bug 1 (C99Native): `DIM m AS REGEXMATCH` dichiarava la variabile `gmb_double_t` e
' `m = r.Match(s)` emetteva `m = gmb_val_to_double(<dict>)` → Value vuoto, Index/Length 0,
' Success 0/TYPENAME DOUBLE (IL/PCode/VM-C davano il MatchObject vero).
' Bug 2 (C99Native): `DIM x = r.Split(s)` è un array dinamico (is_array+dyn_len, senza
' gkind): `x.Count` cadeva in una variabile implicita `<x>_2ECount` = 0 → 0 parti su 3.
' EXPECT: pat=[a-z]+|m1=-1|m2= 0|val={xxabcxx}|idx= 0|len= 7|ok=-1|repl={Z}|np= 4|p1={1}|nms= 3|f={1}
IMPORT STRINGS

SUB Main()
    DIM r AS REGEX
    r.Pattern = "[a-z]+"
    PRINT "pat="; r.Pattern
    PRINT "m1="; r.IsMatch("abc")
    PRINT "m2="; r.IsMatch("123")

    DIM m AS REGEXMATCH
    m = r.Match("xxabcxx")
    PRINT "val={"; m.Value; "}"
    PRINT "idx="; m.Index
    PRINT "len="; m.Length
    PRINT "ok="; m.Success

    PRINT "repl={"; r.Replace("xxabcxx", "Z"); "}"

    DIM parts = r.Split("a1b22c")
    PRINT "np="; parts.Count
    PRINT "p1={"; parts(1); "}"

    DIM r2 AS REGEX
    r2.Pattern = "[0-9]+"
    DIM ms = r2.Matches("a1b22c333")
    PRINT "nms="; ms.Count
    DIM mm AS REGEXMATCH
    mm = r2.Match("a1b22c333")
    PRINT "f={"; mm.Value; "}"
END SUB