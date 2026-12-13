' MiniTest: ASC e PADL/PADR/PADC contano CODEPOINT UTF-8, non BYTE (parità IL).
' Bug 2026-12-12 (probe 4 gambe): sulle gambe C
'   - ASC("é") dava 195 (primo BYTE 0xC3) invece di 233 (code point U+00E9);
'   - PADL/PADR/PADC contavano i BYTE: PADL("café",8) dava 3 spazi (5 byte) invece di 4
'     (4 code point), e con un fill multi-byte ("·") ripetevano il primo BYTE → UTF-8 non
'     valido (carattere di sostituzione) invece del carattere intero;
'   - PADL/PADR troncavano se s era più lunga (IL non tronca).
' Ora il runtime condiviso (gmb_string_pad*) conta code point e ripete il primo CARATTERE
' del fill; VM/C delega a gmb_string_pad* (una sola fonte, AGENTS §0bis).
' Nota: il troncamento di PADC su caratteri ASTRALI (fuori BMP) resta un edge noto — IL usa
' le unità UTF-16, il runtime i code point; nessun programma usa emoji in PADC.
' EXPECT: asc_e: 233|asc_A: 65|asc_roundtrip:-1|padl:[    café]|padr:[café    ]|padc:[  café  ]|padl_fill:[····ab]|padr_fill:[ab····]|padc_fill:[··ab··]|padl_long:[abcdef]|padr_long:[abcdef]|padc_long:[abc]
IMPORT STRINGS
SUB Main()
  PRINT "asc_e:"; ASC("é")
  PRINT "asc_A:"; ASC("A")
  PRINT "asc_roundtrip:"; (ASC(CHR(233)) = 233)
  PRINT "padl:["; PADL("café", 8); "]"
  PRINT "padr:["; PADR("café", 8); "]"
  PRINT "padc:["; PADC("café", 8); "]"
  PRINT "padl_fill:["; PADL("ab", 6, "·"); "]"
  PRINT "padr_fill:["; PADR("ab", 6, "·"); "]"
  PRINT "padc_fill:["; PADC("ab", 6, "·"); "]"
  PRINT "padl_long:["; PADL("abcdef", 3); "]"
  PRINT "padr_long:["; PADR("abcdef", 3); "]"
  PRINT "padc_long:["; PADC("abcdef", 3); "]"
END SUB