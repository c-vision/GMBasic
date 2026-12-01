' TAG: none
' EXPECT: mix-bool-str=false|mix-str-bool=false|mix-bool-1=false|mix-bool-0=true|mix-bool-num=false|mix-str-zero=true|mix-num-str=true|mix-strnum-eq=true|mix-num-str2=false|mix-str-flt=true|mix-kud=true|mix-str-boolnum=false|mix-relnum=true|mix-relnum2=true|mix-lt=true|mix-empty-zero=true|mix-abc-ne=false
SUB Main()
    ' Confronto MISTO stringa/numero: canone PCode / VM-C / C99Native = NUMERICO
    ' (`NumOf`/atof): una stringa si converte in numero (non numerica → 0) e il
    ' confronto è numerico. Il testo non è mai un valore "di tipo stringa" accanto a un
    ' numero. Prima IL mandava il lato stringa a String.Equals/CompareOrdinal con un
    ' double → InvalidProgramException (`(1=1) = "x"`, `s = 5`, `5 = "05"`).
    '
    ' Quando INVECE i due lati sono entrambi stringhe, resta il confronto ORDINALE
    ' (mix-kud / mix-lt lo distinguono dal confronto numerico).

    DIM s AS STRING
    DIM b AS BIT
    b = 1

    ' --- Un BIT (vero = -1) contro testo: -1 <> 0 → falso; 0 = 0 → vero.
    PRINT "mix-bool-str=" + truthword((1 = 1) = "x")
    PRINT "mix-str-bool=" + truthword("x" = (1 = 1))
    PRINT "mix-bool-1=" + truthword((1 = 1) = "1")
    PRINT "mix-bool-0=" + truthword((1 = 2) = "0")
    PRINT "mix-bool-num=" + truthword((1 = 1) = 1)

    ' --- Variabile stringa contro numero (leading zero e testo non numerico).
    s = "5"
    PRINT "mix-str-zero=" + truthword(s = 5)
    PRINT "mix-num-str=" + truthword(5 = "05")
    PRINT "mix-strnum-eq=" + truthword("5.0" = 5)
    s = "x"
    PRINT "mix-num-str2=" + truthword(s = 5)
    PRINT "mix-str-flt=" + truthword("1.5" = 1.5)

    ' --- STR di una condizione è TESTO: "-1" resta confronto ordinale (il positivo di STR
    '     ha lo spazio iniziale: " 0", quindi `= "0"` è falso — canone 4 gambe).
    PRINT "mix-kud=" + truthword(STR(1 = 1) = "-1")
    PRINT "mix-str-boolnum=" + truthword(STR(1 = 2) = "0")

    ' --- Relazionali: con il NUMERO a sinistra tutte le gambe confrontano numericamente
    '     (`10 > "9"` è vero, mentre l'ordinale "10" > "9" sarebbe falso). Il caso con la
    '     STRINGA a sinistra (`"10" > 9`) diverge ancora su VM-C (ordinale) ed è fuori dal
    '     perimetro di questo test.
    PRINT "mix-relnum=" + truthword(10 > "9")
    PRINT "mix-relnum2=" + truthword("9" < 10)
    PRINT "mix-lt=" + truthword("10" < "9")

    ' --- Stringa vuota = 0 (testo vuoto → 0 numerico); non vuoto <> 0 → falso.
    PRINT "mix-empty-zero=" + truthword("" = 0)
    PRINT "mix-abc-ne=" + truthword("abc" <> 0)
END SUB

FUNCTION truthword(v AS DOUBLE) AS STRING
    IF v <> 0 THEN
        RETURN "true"
    END IF
    RETURN "false"
END FUNCTION
