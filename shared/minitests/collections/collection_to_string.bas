' MiniTest: conversione COLLEZIONE -> stringa (CSTR di LIST/DICT, concatenazione
' `"x" + collezione` e `collezione + "x"`) e DATA/ORA annidata in un contenitore.
' Canone (4/4): CSTR(lista) = `[e, ...]`, CSTR(dict) = `[[k, v], ...]`; la concatenazione
' con una collezione usa la STESSA forma display; un DATETIME dentro un contenitore si rende
' `dd/MM/yyyy HH:mm:ss` (come il PRINT top-level).
' Prima: IL esponeva il nome del tipo .NET ("System.Collections.Generic.List`1[...]"), VM/C
' rendeva " 0" (liste/dict) o vuoto (collezioni a handle), C99Native NON compilava
' (`gmb_double_to_string(<gmb_list_t>)`); i DATETIME annidati davano formato US / "0" / vuoto.
' EXPECT: cl=[1, z]|cd=[[n, 42], [when, 14/12/2026 00:00:00]]|cat=[1, z]|lcat=[1, z]!|dient=x[[n, 42], [when, 14/12/2026 00:00:00]]|dl=[[n, 42], [when, 14/12/2026 00:00:00]]|done
SUB Main()
  DIM l AS LIST
  l.Add(1)
  l.Add("z")
  DIM d AS DICT
  d("n") = 42
  d("when") = CTOD("2026-12-14")

  PRINT "cl="; CSTR(l)
  PRINT "cd="; CSTR(d)
  PRINT "cat=" + l
  PRINT "lcat="; l + "!"
  PRINT "dient="; "x" + d
  PRINT "dl="; d
  PRINT "done"
END SUB
