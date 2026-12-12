' MiniTest: CHR(code) codifica il code point in UTF-8 (non un byte grezzo).
' Bug 2026-12-12: su VM/C e C99Native CHR emetteva UN BYTE `(char)code`: per code >127
' (es. CHR(233)='é') usciva un byte isolato 0xE9, UTF-8 non valido → carattere di
' sostituzione; IL/PCode (`((char)value).ToString()`) davano il carattere corretto.
' Ora le gambe C usano gmb_chr del runtime condiviso (codifica il code point come UTF-8).
' EXPECT: a:A|e:é|n:ñ|deg:°|cat:café|len: 1|lenb: 2
SUB Main()
  PRINT "a:"; CHR(65)
  PRINT "e:"; CHR(233)
  PRINT "n:"; CHR(241)
  PRINT "deg:"; CHR(176)
  PRINT "cat:"; "caf" + CHR(233)
  PRINT "len:"; LEN(CHR(233))
  PRINT "lenb:"; LENB(CHR(233))
END SUB